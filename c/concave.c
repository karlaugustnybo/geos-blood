// Hulls that follow a geometry more closely than the convex one.
#include "geos.h"
#include "answer.h"
#include "heights.h"

uint64_t geos_concave_hull(const double *points, size_t, double limit, uint64_t is_length, uint64_t allows_holes, uint64_t to);
uint64_t geos_fill_between(
    const double *points, size_t, const uint64_t *rings, size_t, const uint64_t *polygons, size_t,
    double limit, uint64_t is_length, uint64_t is_tight, uint64_t allows_holes, uint64_t to
);
uint64_t geos_simplify_hulls(
    const double *points, size_t, const uint64_t *rings, size_t, const uint64_t *polygons, size_t,
    uint64_t mode, double value, uint64_t is_outer, uint64_t to
);
Geom *GEOSConvexHull_r(H h, const Geom *g);
Geom *GEOSCoverageUnion_r(H h, const Geom *g);

static Geom *concave(H h, const Geom *g, double limit, bool is_length, unsigned allows_holes) {
    if (is_empty(g)) return empty_new(POLYGON);
    if (!is_finite(g)) { fail(h, "IllegalArgumentException: Coordinates must be finite"); return NULL; }
    size_t count = point_count(g);
    double *points = room(count * 16);
    pour_points(g, points);
    Answer answer = { 0 };
    uint64_t done = unless_stopped(h, geos_concave_hull(points, count, limit, is_length, allows_holes, TO(&answer)));
    free(points);
    if (!done) { trapped(h); bag_drop(&answer.areas); return NULL; }
    if (done == 2) return GEOSConvexHull_r(h, g);
    answer.areas.srid = g->srid;
    return with_heights(bag_close(&answer.areas, POLYGON), &g, 1, false);
}

static bool is_share(H h, double ratio) {
    if (ratio >= 0 && ratio <= 1) return true;
    fail(h, "IllegalArgumentException: Edge length ratio must be in range [0,1]");
    return false;
}

API Geom *GEOSConcaveHull_r(H h, const Geom *g, double ratio, unsigned allows_holes) {
    NO_CURVES(h, g, NULL);
    return is_share(h, ratio) ? concave(h, g, ratio, false, allows_holes) : NULL;
}
API Geom *GEOSConcaveHullByLength_r(H h, const Geom *g, double length, unsigned allows_holes) {
    NO_CURVES(h, g, NULL);
    if (!(length >= 0)) { fail(h, "IllegalArgumentException: Edge length must be non-negative"); return NULL; }
    return concave(h, g, length, true, allows_holes);
}

API Geom *GEOSConcaveHullOfPolygons_r(H h, const Geom *g, double ratio, unsigned is_tight, unsigned allows_holes) {
    NO_CURVES(h, g, NULL);
    if (!is_share(h, ratio)) return NULL;
    if (g->type != POLYGON && g->type != MULTIPOLYGON) { fail(h, "IllegalArgumentException: Input must be polygonal"); return NULL; }
    if (is_empty(g)) return empty_new(POLYGON);
    const Shape *s = shape_of(g);
    Answer answer = { 0 };
    uint64_t done = s->finite ? geos_fill_between(
        s->areas.points, s->areas.point_count, s->areas.rings, s->areas.ring_offsets, s->areas.polygons, s->areas.polygon_offsets,
        ratio, false, is_tight, allows_holes, TO(&answer)
    ) : 2;
    if (done != 1) {
        if (!trapped(h)) fail(h, "IllegalArgumentException: Polygons must be valid and not overlap");
        bag_drop(&answer.areas);
        return NULL;
    }
    if (g->type == POLYGON) bag_add(&answer.areas, geom_clone(g));
    else for (uint32_t i = 0; i < g->parts; i++) if (!is_empty(g->children[i])) bag_add(&answer.areas, geom_clone(g->children[i]));
    answer.areas.srid = g->srid;
    Geom *all = bag_close_as(&answer.areas, MULTIPOLYGON);
    Geom *result = GEOSCoverageUnion_r(h, all);
    geom_free(all);
    return result;
}

enum { BY_COUNT = 1, BY_AREA = 2 };

API Geom *GEOSPolygonHullSimplifyMode_r(H h, const Geom *g, unsigned is_outer, unsigned mode, double value) {
    NO_CURVES(h, g, NULL);
    if (g->type != POLYGON && g->type != MULTIPOLYGON) { fail(h, "IllegalArgumentException: Input geometry must be polygonal"); return NULL; }
    if (mode != BY_COUNT && mode != BY_AREA) { fail(h, "IllegalArgumentException: GEOSPolygonHullSimplifyMode_r: Unknown parameterMode"); return NULL; }
    bool is_below = value < 0;
    value = value > 0 ? value : 0;
    if (mode == BY_COUNT && (value >= 1 || is_below)) return geom_clone(g);
    if (is_empty(g)) return geom_clone(g);
    if (!is_finite(g)) { fail(h, "IllegalArgumentException: Coordinates must be finite"); return NULL; }
    const Shape *s = shape_of(g);
    Answer answer = { 0 };
    if (!geos_simplify_hulls(
        s->areas.points, s->areas.point_count, s->areas.rings, s->areas.ring_offsets, s->areas.polygons, s->areas.polygon_offsets,
        mode, value, is_outer, TO(&answer)
    )) { trapped(h); bag_drop(&answer.areas); return NULL; }
    answer.areas.srid = g->srid;
    Geom *result = g->type == POLYGON ? bag_close(&answer.areas, POLYGON) : bag_close_as(&answer.areas, MULTIPOLYGON);
    return with_heights(result, &g, 1, false);
}
API Geom *GEOSPolygonHullSimplify_r(H h, const Geom *g, unsigned is_outer, double share) {
    NO_CURVES(h, g, NULL);
    return GEOSPolygonHullSimplifyMode_r(h, g, is_outer, BY_COUNT, share);
}
