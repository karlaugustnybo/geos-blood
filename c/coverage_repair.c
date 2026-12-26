// Coverages: collections of polygons that share whole sides and do not overlap.
#include "geos.h"
#include "answer.h"

uint64_t geos_coverage_simplify(
    const double *points, size_t, const uint64_t *rings, size_t, double tolerance, uint64_t keeps_border, double *kept, size_t, uint64_t *ends, size_t
);
uint64_t geos_coverage_check(
    const double *points, size_t, const uint64_t *rings, size_t, const uint64_t *polygons, size_t, const uint64_t *elements, size_t,
    double gap, uint64_t *line_counts, size_t, uint64_t to
);
uint64_t geos_coverage_clean(
    const double *points, size_t, const uint64_t *rings, size_t, const uint64_t *polygons, size_t, const uint64_t *elements, size_t,
    double snap, double gap, uint64_t rule, uint64_t *polygon_counts, size_t, uint64_t to
);

static uint32_t rings_of(const Geom *g) {
    if (!is_collection(g)) return g->parts;
    uint32_t count = 0;
    for (uint32_t i = 0; i < g->parts; i++) count += rings_of(g->children[i]);
    return count;
}

/// Append where the rings end. The first one starts at `*end`.
static uint64_t *pour_rings(const Geom *g, uint64_t *to, uint64_t *end) {
    if (is_collection(g)) {
        for (uint32_t i = 0; i < g->parts; i++) to = pour_rings(g->children[i], to, end);
        return to;
    }
    for (uint32_t r = 0; r < g->parts; r++) *to++ = *end + g->offsets[r + 1];
    *end += g->count;
    return to;
}

typedef struct { const double *points; const uint64_t *ends; uint64_t start; } Rebuilt;

/// The same polygons, with the next rings of `from`.
static Geom *rebuild(const Geom *g, Rebuilt *from) {
    if (is_collection(g)) {
        Geom **children = room((g->parts + 1) * sizeof *children);
        for (uint32_t i = 0; i < g->parts; i++) children[i] = rebuild(g->children[i], from);
        Geom *result = collection_new(g->type, children, g->parts);
        result->srid = g->srid;
        free(children);
        return result;
    }
    if (!g->parts) return geom_clone(g);
    uint32_t *counts = room(g->parts * sizeof *counts);
    uint64_t start = from->start;
    for (uint32_t r = 0; r < g->parts; r++) {
        counts[r] = (uint32_t)(from->ends[r] - start);
        start = from->ends[r];
    }
    Geom *result = polygon_new(g->parts, counts, false, false);
    memcpy(result->xy, from->points + 2 * from->start, (start - from->start) * 16);
    result->srid = g->srid;
    free(counts);
    from->ends += g->parts;
    from->start = start;
    return result;
}

static bool is_polygonal(H h, const Geom *g) {
    for (uint32_t i = 0; is_collection(g) && i < g->parts; i++) {
        int type = g->children[i]->type;
        if (type != POLYGON && type != MULTIPOLYGON) { fail(h, "IllegalArgumentException: Coverage must be polygonal"); return false; }
    }
    if (is_collection(g) || g->type == POLYGON) return true;
    fail(h, "IllegalArgumentException: Coverage must be polygonal");
    return false;
}

API Geom *GEOSCoverageSimplifyVW_r(H h, const Geom *g, double tolerance, int keeps_border) {
    NO_CURVES(h, g, NULL);
    if (!is_polygonal(h, g)) return NULL;
    if (!(tolerance >= 0)) { fail(h, "IllegalArgumentException: Tolerance must be non-negative"); return NULL; }
    size_t count = point_count(g);
    uint32_t rings = rings_of(g);
    double *points = room((count + 1) * 16), *kept = room((count + 1) * 16);
    uint64_t *offsets = room((rings + 1) * sizeof *offsets), *ends = room((rings + 1) * sizeof *ends), end = 0;
    pour_points(g, points);
    offsets[0] = 0;
    pour_rings(g, offsets + 1, &end);
    Geom *result = NULL;
    if (geos_coverage_simplify(points, count, offsets, rings + 1, tolerance, keeps_border != 0, kept, count, ends, rings)) {
        result = rebuild(g, &(Rebuilt){ kept, ends, 0 });
    } else trapped(h);
    free(points); free(kept); free(offsets); free(ends);
    return result;
}

/// The polygons at any depth of a list of geometries, which may hold others that do not count.
typedef struct {
    double *points; uint64_t *rings, *polygons, *elements;
    size_t point_count, ring_count, polygon_count, element_count;
} Cover;

static void pour_polygons(const Geom *g, Cover *to) {
    if (is_collection(g)) {
        for (uint32_t i = 0; i < g->parts; i++) pour_polygons(g->children[i], to);
        return;
    }
    if (g->type != POLYGON || is_empty(g)) return;
    memcpy(to->points + 2 * to->point_count, g->xy, (size_t)g->count * 16);
    for (uint32_t r = 0; r < g->parts; r++) to->rings[++to->ring_count] = to->point_count + g->offsets[r + 1];
    to->point_count += g->count;
    to->polygons[++to->polygon_count] = to->ring_count;
}

static void polygon_sizes(const Geom *g, size_t *points, size_t *rings, size_t *polygons) {
    if (is_collection(g)) {
        for (uint32_t i = 0; i < g->parts; i++) polygon_sizes(g->children[i], points, rings, polygons);
    } else if (g->type == POLYGON) { *points += g->count; *rings += g->parts; ++*polygons; }
}

static Cover cover_of(const Geom *g) {
    size_t points = 0, rings = 0, polygons = 0, elements = is_collection(g) ? g->parts : 1;
    polygon_sizes(g, &points, &rings, &polygons);
    Cover cover = {
        .points = room((points + 1) * 16), .rings = room((rings + 1) * 8),
        .polygons = room((polygons + 1) * 8), .elements = room((elements + 1) * 8)
    };
    cover.rings[0] = cover.polygons[0] = cover.elements[0] = 0;
    for (size_t i = 0; i < elements; i++) {
        pour_polygons(is_collection(g) ? g->children[i] : g, &cover);
        cover.elements[++cover.element_count] = cover.polygon_count;
    }
    return cover;
}
static void cover_free(Cover *c) { free(c->points); free(c->rings); free(c->polygons); free(c->elements); }
#define COVER(c) (c).points, (c).point_count, (c).rings, (c).ring_count + 1, (c).polygons, (c).polygon_count + 1, (c).elements, (c).element_count + 1

/// 1 if valid, 0 if not, and 2 for an error.
API int GEOSCoverageIsValid_r(H h, const Geom *g, double gap, Geom **wrong) {
    NO_CURVES(h, g, 2);
    if (wrong) *wrong = NULL;
    if (!is_finite(g)) { fail(h, "IllegalArgumentException: Coordinates must be finite"); return 2; }
    Cover cover = cover_of(g);
    uint64_t *line_counts = calloc(cover.element_count + 1, 8);
    if (!line_counts) abort();
    Answer answer = { 0 };
    uint64_t done = unless_stopped(h, geos_coverage_check(COVER(cover), gap > 0 ? gap : 0, line_counts, cover.element_count, TO(&answer)));
    if (!done) trapped(h);
    else if (wrong) {
        Geom **children = room((cover.element_count + 1) * sizeof *children);
        uint32_t at = 0;
        for (size_t i = 0; i < cover.element_count; i++) {
            uint32_t count = (uint32_t)line_counts[i];
            children[i] = !count ? empty_new(LINE) : count == 1 ? answer.lines.items[at] : collection_new(MULTILINE, answer.lines.items + at, count);
            at += count;
        }
        answer.lines.count = 0;
        *wrong = collection_new(COLLECTION, children, (uint32_t)cover.element_count);
        free(children);
    }
    bag_drop(&answer.lines);
    free(line_counts);
    cover_free(&cover);
    return !done ? 2 : done == 1;
}

typedef struct { double snap, gap; int rule; } GEOSCoverageCleanParams;
enum { RULES = 4 };

API GEOSCoverageCleanParams *GEOSCoverageCleanParams_create_r(H h) {
    (void)h;
    GEOSCoverageCleanParams *params = room(sizeof *params);
    *params = (GEOSCoverageCleanParams){ .snap = -1 };
    return params;
}
API void GEOSCoverageCleanParams_destroy_r(H h, GEOSCoverageCleanParams *params) { (void)h; free(params); }
API int GEOSCoverageCleanParams_setSnappingDistance_r(H h, GEOSCoverageCleanParams *params, double distance) {
    (void)h;
    params->snap = distance;
    return 1;
}
API int GEOSCoverageCleanParams_setGapMaximumWidth_r(H h, GEOSCoverageCleanParams *params, double width) {
    (void)h;
    params->gap = width;
    return 1;
}
API int GEOSCoverageCleanParams_setOverlapMergeStrategy_r(H h, GEOSCoverageCleanParams *params, int rule) {
    if (rule < 0 || rule >= RULES) { fail(h, "IllegalArgumentException: Invalid overlap merge strategy"); return 0; }
    params->rule = rule;
    return 1;
}

/// By default points become one that are nearer than this share of the whole.
#define SNAP_SHARE 1e-8

API Geom *GEOSCoverageCleanWithParams_r(H h, const Geom *g, const GEOSCoverageCleanParams *params) {
    NO_CURVES(h, g, NULL);
    if (!is_polygonal(h, g)) return NULL;
    if (!is_finite(g)) { fail(h, "IllegalArgumentException: Coordinates must be finite"); return NULL; }
    Cover cover = cover_of(g);
    double snap = params->snap;
    if (!(snap >= 0)) {
        Box box = box_of(g);
        snap = cover.point_count ? hypot(box.max_x - box.min_x, box.max_y - box.min_y) * SNAP_SHARE : 0;
    }
    uint64_t *polygon_counts = calloc(cover.element_count + 1, 8);
    if (!polygon_counts) abort();
    Answer answer = { 0 };
    Geom *result = NULL;
    uint64_t done;
    QUIETLY(done = geos_coverage_clean(COVER(cover), snap, params->gap, (uint64_t)params->rule, polygon_counts, cover.element_count, TO(&answer)));
    if (done) {
        Geom **children = room((cover.element_count + 1) * sizeof *children);
        uint32_t at = 0;
        for (size_t i = 0; i < cover.element_count; i++) {
            uint32_t count = (uint32_t)polygon_counts[i];
            children[i] = !count ? empty_new(POLYGON) : count == 1 ? answer.areas.items[at] : collection_new(MULTIPOLYGON, answer.areas.items + at, count);
            at += count;
        }
        answer.areas.count = 0;
        result = collection_new(COLLECTION, children, (uint32_t)cover.element_count);
        result->srid = g->srid;
        free(children);
    } else trapped(h);
    bag_drop(&answer.areas);
    free(polygon_counts);
    cover_free(&cover);
    return result;
}
API Geom *GEOSCoverageClean_r(H h, const Geom *g) {
    NO_CURVES(h, g, NULL);
    return GEOSCoverageCleanWithParams_r(h, g, &(GEOSCoverageCleanParams){ .snap = -1 });
}
