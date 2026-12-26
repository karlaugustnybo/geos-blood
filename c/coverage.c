// Unions of what overlaps nowhere, or only in groups.
#include "geos.h"
#include "answer.h"
#include "cluster.h"
#include "heights.h"
#include "overlay.h"

uint64_t geos_coverage_union(LAYER_TYPES, LAYER_TYPES, uint64_t to);
Geom *GEOSUnaryUnion_r(H, const Geom *);

/// The dimension of every part, or MIXED. Of an empty collection it is -1.
enum { MIXED = 9, UNKNOWN = 8 };
static int dimension_of_all(const Geom *g, int so_far) {
    if (is_collection(g) && g->parts) {
        for (uint32_t i = 0; i < g->parts; i++) so_far = dimension_of_all(g->children[i], so_far);
        return so_far;
    }
    int own = dimension(g);
    return so_far == UNKNOWN || so_far == own ? own : MIXED;
}

API Geom *GEOSCoverageUnion_r(H h, const Geom *g) {
    NO_CURVES(h, g, NULL);
    const Shape *s = shape_with_dots(g);
    if (!is_empty(g) && dimension_of_all(g, UNKNOWN) == MIXED) { fail(h, "IllegalArgumentException: Overlay input is mixed-dimension"); return NULL; }
    int d = s->areas.point_count ? 2 : s->lines.point_count ? 1 : dimension(g);
    int type = d < 0 ? COLLECTION : d == 0 ? POINT : d == 1 ? LINE : POLYGON;
    Answer answer = { 0 };
    if (s->areas.point_count || s->lines.point_count) {
        uint64_t done = s->finite ? geos_coverage_union(LAYER(s->lines), LAYER(s->areas), TO(&answer)) : 3;
        if (done != 1) {
            if (!trapped(h)) fail(h, "TopologyException: CoverageUnion cannot process overlapping inputs.");
            bag_drop(&answer.areas); bag_drop(&answer.lines);
            return NULL;
        }
    }
    Bag *bag = answer.areas.count ? &answer.areas : &answer.lines;
    bag->srid = g->srid;
    Geom *result = with_heights(bag_close(bag, type), &g, 1, false);
    set_grid(result, g->grid);
    return result;
}

static void pour_parts(Bag *bag, Geom *g) {
    if (!is_collection(g)) { bag_add(bag, g); return; }
    for (uint32_t i = 0; i < g->parts; i++) { bag_add(bag, g->children[i]); }
    g->parts = 0;
    geom_free(g);
}

/// The parts that hold something, at any depth. They stay those of `g`.
static void list_filled(const Geom *g, Geom ***list, uint32_t *count, uint32_t *size) {
    if (is_collection(g)) {
        for (uint32_t i = 0; i < g->parts; i++) list_filled(g->children[i], list, count, size);
        return;
    }
    if (is_empty(g)) return;
    if (*count == *size) {
        *size = *size ? 2 * *size : 16;
        *list = realloc(*list, *size * sizeof **list);
        if (!*list) abort();
    }
    (*list)[(*count)++] = (Geom *)g;
}

/// Look at parts of others as a collection, until it is given back with `unborrow`.
static Geom *borrow(Geom **parts, uint32_t count) { return collection_new(COLLECTION, parts, count); }
static void unborrow(Geom *group) { group->parts = 0; geom_free(group); }

/// What touches nothing else stays as it is, and the union of every other group is on its own.
API Geom *GEOSDisjointSubsetUnion_r(H h, const Geom *g) {
    NO_CURVES(h, g, NULL);
    if (!is_collection(g) || is_empty(g)) return GEOSUnaryUnion_r(h, g);
    Geom **list = NULL;
    uint32_t count = 0, size = 0;
    list_filled(g, &list, &count, &size);
    Geom *all = borrow(list, count);
    GEOSClusterInfo *groups = cluster_touching(h, all);
    Bag bag = { .srid = g->srid };
    bool is_done = groups != NULL;
    for (size_t c = 0; is_done && c < groups->count; c++) {
        const size_t *inputs = groups->inputs + groups->starts[c];
        uint32_t members = (uint32_t)(groups->starts[c + 1] - groups->starts[c]);
        for (uint32_t i = 0; i < members; i++) list[i] = all->children[inputs[i]];
        Geom *group = borrow(list, members);
        Geom *merged = members == 1 && group->children[0]->type != LINE ? geom_clone(list[0]) : GEOSUnaryUnion_r(h, group);
        unborrow(group);
        if (merged) pour_parts(&bag, merged); else is_done = false;
    }
    cluster_free(groups);
    unborrow(all);
    free(list);
    if (!is_done) { bag_drop(&bag); return NULL; }
    Geom *result = bag_close(&bag, COLLECTION);
    set_grid(result, g->grid);
    return result;
}
