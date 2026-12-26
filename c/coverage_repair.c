// Coverages: collections of polygons that share whole sides and do not overlap.
#include "geos.h"

uint64_t geos_coverage_simplify(
    const double *points, size_t, const uint64_t *rings, size_t, double tolerance, uint64_t keeps_border, double *kept, size_t, uint64_t *ends, size_t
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
