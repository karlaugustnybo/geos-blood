// The spatial index over what a caller puts in it.
#include "geos.h"
#include <pthread.h>

uint64_t geos_tree_size(uint64_t count);
void geos_tree_build(const Box *, size_t, Box *, size_t, uint64_t *, size_t);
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

enum { FANOUT = 8, LEVELS_MAX = 12 };

/// One bit for each of `count` boxes that meets the query, without branches since these are hard to predict.
static inline unsigned that_meet(const Box *boxes, size_t count, Box query) {
    unsigned found = 0;
    for (size_t i = 0; i < count; i++) {
        found |= (unsigned)((boxes[i].min_x <= query.max_x) & (boxes[i].max_x >= query.min_x)
            & (boxes[i].min_y <= query.max_y) & (boxes[i].max_y >= query.min_y)) << i;
    }
    return found;
}

/// Walks the tree that `box_tree_build` in box_tree.blood made: each level after the one below it, eight to a node.
API void GEOSSTRtree_query_r(H h, GEOSSTRtree *tree, const Geom *g, GEOSQueryCallback callback, void *data) {
    if (!tree->count || is_empty(g) || !build(h, tree)) return;
    Box query = box_of(g);
    size_t starts[LEVELS_MAX + 1] = { 0 }, node = 0;
    int level = 0;
    for (size_t width = tree->count; width > 1; width = (width + FANOUT - 1) / FANOUT, level++) starts[level + 1] = starts[level] + width;
    // The last box is around all of them.
    if (!boxes_meet(query, tree->boxes[starts[level]])) return;
    unsigned pending[LEVELS_MAX + 1];
    int top = level;
    pending[top] = 1;
    while (true) {
        if (!pending[level]) {
            if (level == top) return;
            level++;
            node /= FANOUT;
            continue;
        }
        size_t child = node * FANOUT + (size_t)__builtin_ctz(pending[level]);
        pending[level] &= pending[level] - 1;
        if (level == 0) { callback(tree->values[tree->items[child]], data); continue; }
        level--;
        node = child;
        size_t first = starts[level] + node * FANOUT, left = starts[level + 1] - first;
        pending[level] = left >= FANOUT ? that_meet(tree->boxes + first, FANOUT, query) : that_meet(tree->boxes + first, left, query);
    }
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
