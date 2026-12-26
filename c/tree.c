// The spatial index over what a caller puts in it.
#include "geos.h"
#include <pthread.h>

uint64_t geos_tree_size(uint64_t count);
void geos_tree_build(const Box *, size_t, Box *, size_t, uint64_t *, size_t);
uint64_t geos_tree_find(const Box *, size_t, const uint64_t *, size_t, const Box *, size_t, uint64_t *, size_t);
uint64_t geos_tree_nearest(const Box *, size_t, const uint64_t *, size_t, const Box *, size_t, uint64_t to);
int GEOSDistance_r(H, const Geom *, const Geom *, double *);

typedef void (*GEOSQueryCallback)(void *item, void *userdata);
typedef int (*GEOSDistanceCallback)(const void *item1, const void *item2, double *distance, void *userdata);

typedef struct GEOSSTRtree_t {
    Box *leaves;
    void **values;
    size_t count, room;
    // Made from the leaves by the first search, and again after a change.
    Box *boxes;
    uint64_t *items;
    size_t box_count;
    _Atomic bool built;
    pthread_mutex_t building;
} GEOSSTRtree;

API GEOSSTRtree *GEOSSTRtree_create_r(H h, size_t node_capacity) {
    // How many children a node has is not the caller's choice here, but a choice that GEOS refuses is still an error.
    if (node_capacity < 2) { fail(h, "IllegalArgumentException: Node capacity must be greater than 1"); return NULL; }
    GEOSSTRtree *tree = room(sizeof *tree);
    memset(tree, 0, sizeof *tree);
    pthread_mutex_init(&tree->building, NULL);
    return tree;
}

static void forget(GEOSSTRtree *tree) {
    free(tree->boxes); free(tree->items);
    tree->boxes = NULL; tree->items = NULL;
    tree->built = false;
}

API void GEOSSTRtree_destroy_r(H h, GEOSSTRtree *tree) {
    (void)h;
    if (!tree) return;
    forget(tree);
    free(tree->leaves); free(tree->values);
    pthread_mutex_destroy(&tree->building);
    free(tree);
}

API void GEOSSTRtree_insert_r(H h, GEOSSTRtree *tree, const Geom *g, void *item) {
    (void)h;
    if (is_empty(g)) return;
    if (tree->count == tree->room) {
        tree->room = tree->room ? 2 * tree->room : 64;
        tree->leaves = realloc(tree->leaves, tree->room * sizeof *tree->leaves);
        tree->values = realloc(tree->values, tree->room * sizeof *tree->values);
        if (!tree->leaves || !tree->values) abort();
    }
    tree->leaves[tree->count] = box_of(g);
    tree->values[tree->count++] = item;
    if (tree->built) forget(tree);
}

static bool build(H h, GEOSSTRtree *tree) {
    if (atomic_load_explicit(&tree->built, memory_order_acquire)) return true;
    pthread_mutex_lock(&tree->building);
    bool done = tree->built;
    if (!done) {
        tree->box_count = geos_tree_size(tree->count);
        tree->boxes = room((tree->box_count + 1) * sizeof *tree->boxes);
        tree->items = room((tree->count + 1) * sizeof *tree->items);
        geos_tree_build(tree->leaves, tree->count, tree->boxes, tree->box_count, tree->items, tree->count);
        done = !trapped(h);
        if (done) atomic_store_explicit(&tree->built, true, memory_order_release);
        else forget(tree);
    }
    pthread_mutex_unlock(&tree->building);
    return done;
}
API int GEOSSTRtree_build_r(H h, GEOSSTRtree *tree) { return build(h, tree); }

enum { FOUND_FEW = 512 };

API void GEOSSTRtree_query_r(H h, GEOSSTRtree *tree, const Geom *g, GEOSQueryCallback callback, void *data) {
    if (!tree->count || is_empty(g) || !build(h, tree)) return;
    Box query = box_of(g);
    uint64_t few[FOUND_FEW], *found = few;
    uint64_t count = geos_tree_find(tree->boxes, tree->box_count, tree->items, tree->count, &query, 1, found, FOUND_FEW);
    if (count > FOUND_FEW + 1) {
        found = room(count * sizeof *found);
        count = geos_tree_find(tree->boxes, tree->box_count, tree->items, tree->count, &query, 1, found, count);
    }
    if (!count) trapped(h);
    for (uint64_t i = 1; i < count; i++) callback(tree->values[found[i - 1]], data);
    if (found != few) free(found);
}

API void GEOSSTRtree_iterate_r(H h, GEOSSTRtree *tree, GEOSQueryCallback callback, void *data) {
    (void)h;
    for (size_t i = 0; i < tree->count; i++) callback(tree->values[i], data);
}

API char GEOSSTRtree_remove_r(H h, GEOSSTRtree *tree, const Geom *g, void *item) {
    (void)h;
    if (is_empty(g)) return 0;
    Box box = box_of(g);
    for (size_t i = 0; i < tree->count; i++) {
        if (tree->values[i] != item || !boxes_meet(tree->leaves[i], box)) continue;
        tree->count--;
        tree->leaves[i] = tree->leaves[tree->count];
        tree->values[i] = tree->values[tree->count];
        forget(tree);
        return 1;
    }
    return 0;
}

typedef struct { const GEOSSTRtree *tree; const void *item; GEOSDistanceCallback distance; void *data; } Question;

double geos_ask(uint64_t to, uint64_t item);
double geos_ask(uint64_t to, uint64_t item) {
    const Question *q = (const Question *)(uintptr_t)to;
    double distance = -1;
    if (!q->distance(q->tree->values[item], q->item, &distance, q->data)) return -1;
    return distance;
}

API const void *GEOSSTRtree_nearest_generic_r(
    H h, GEOSSTRtree *tree, const void *item, const Geom *around, GEOSDistanceCallback distance, void *data
) {
    if (!tree->count || is_empty(around) || !build(h, tree)) return NULL;
    Box query = box_of(around);
    Question q = { tree, item, distance, data };
    uint64_t found = geos_tree_nearest(tree->boxes, tree->box_count, tree->items, tree->count, &query, 1, (uintptr_t)&q);
    if (!found) { trapped(h); return NULL; }
    return tree->values[found - 1];
}

static int distance_of(const void *a, const void *b, double *distance, void *h) { return GEOSDistance_r(h, a, b, distance); }
API const Geom *GEOSSTRtree_nearest_r(H h, GEOSSTRtree *tree, const Geom *g) {
    return GEOSSTRtree_nearest_generic_r(h, tree, g, g, distance_of, h);
}
