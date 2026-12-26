// Distances between geometries, and places along lines.
#include "geos.h"

double geos_distance(SHAPE_TYPES, SHAPE_TYPES, double, double *, size_t);
double geos_hausdorff(SHAPE_TYPES, SHAPE_TYPES, uint64_t);
double geos_frechet(const double *, size_t, const double *, size_t);
double geos_project(LAYER_TYPES, double, double);
uint64_t geos_interpolate(LAYER_TYPES, double, double *, size_t);

double geos_distance_to_point(LAYER_TYPES, const Box *, size_t, uint32_t, double, double, double, double *, size_t);

enum { DOTS_FEW = 32, FEW_CORNERS = 64 };

static void take_nearer(double distance, const double ends[4], double *nearest, double out[4]) {
    if (distance < *nearest) { *nearest = distance; memcpy(out, ends, 32); }
}

/// From a geometry to a point. Only its layers that have something are looked at, which are seldom more than one.
static double to_point(const Shape *a, const double *p, double enough, double out[4]) {
    double nearest = INFINITY, ends[4] = { 0, 0, p[0], p[1] };
    for (size_t i = 0; i < a->dots.point_count; i++) {
        memcpy(ends, a->dots.points + 2 * i, 16);
        double dx = ends[0] - p[0], dy = ends[1] - p[1];
        take_nearer(sqrt(dx * dx + dy * dy), ends, &nearest, out);
    }
    if (a->areas.point_count && !(nearest <= enough)) {
        double distance;
        QUIETLY(distance = geos_distance_to_point(LAYER(a->areas), &a->box, 1, 1, p[0], p[1], enough, ends, 4));
        take_nearer(distance, ends, &nearest, out);
    }
    if (a->lines.point_count && !(nearest <= enough)) {
        double distance;
        QUIETLY(distance = geos_distance_to_point(LAYER(a->lines), &a->box, 1, 0, p[0], p[1], enough, ends, 4));
        take_nearer(distance, ends, &nearest, out);
    }
    return nearest;
}

static void swap_ends(double ends[4]) {
    double first[2];
    memcpy(first, ends, 16);
    memcpy(ends, ends + 2, 16);
    memcpy(ends + 2, first, 16);
}

/// The distance, or the first one found that is no more than `enough`. Neither may be empty.
static double apart(const Geom *a, const Geom *b, double enough, double ends[4]) {
    if (a->type == POINT && b->type == POINT) {
        memcpy(ends, a->xy, 16);
        memcpy(ends + 2, b->xy, 16);
        double dx = a->xy[0] - b->xy[0], dy = a->xy[1] - b->xy[1];
        return sqrt(dx * dx + dy * dy);
    }
    if (b->type == POINT && shape_of(a)->dots.point_count <= DOTS_FEW) return to_point(shape_of(a), b->xy, enough, ends);
    if (a->type == POINT && shape_of(b)->dots.point_count <= DOTS_FEW) {
        double distance = to_point(shape_of(b), a->xy, enough, ends);
        swap_ends(ends);
        return distance;
    }
    double distance;
    QUIETLY(distance = geos_distance(SHAPE(shape_with_dots(a)), SHAPE(shape_with_dots(b)), enough, ends, 4));
    return distance;
}

API int GEOSDistance_r(H h, const Geom *a, const Geom *b, double *answer) {
    NO_CURVES(h, a, 0); NO_CURVES(h, b, 0);
    double ends[4];
    *answer = is_empty(a) || is_empty(b) ? 0 : apart(a, b, 0, ends);
    return !trapped(h);
}
API int GEOSDistanceIndexed_r(H h, const Geom *a, const Geom *b, double *answer) { NO_CURVES(h, a, 0); NO_CURVES(h, b, 0); return GEOSDistance_r(h, a, b, answer); }
API int GEOSPreparedDistance_r(H h, const GEOSPreparedGeometry *a, const Geom *b, double *answer) {
    NO_CURVES(h, b, 0);
    return GEOSDistance_r(h, a->geometry, b, answer);
}

/// Whether boxes alone tell that a distance is over `limit`. An empty geometry's box is infinitely far from all.
static inline bool boxes_are_beyond(const Geom *a, const Geom *b, double limit) {
    if (!is_finite(a) || !is_finite(b)) return false;
    const Box *p = &a->box, *q = &b->box;
    return p->min_x - q->max_x > limit || q->min_x - p->max_x > limit || p->min_y - q->max_y > limit || q->min_y - p->max_y > limit;
}

/// Whether two of the corners are that near, which is quicker to find than the distance.
static bool corners_are_within(const Geom *a, const Geom *b, double limit) {
    if (a->type > POLYGON || b->type > POLYGON || a->count > FEW_CORNERS || b->count > FEW_CORNERS) return false;
    for (uint32_t i = 0; i < a->count; i++) {
        bool any = false;
        for (uint32_t j = 0; j < b->count; j++) {
            double dx = a->xy[2 * i] - b->xy[2 * j], dy = a->xy[2 * i + 1] - b->xy[2 * j + 1];
            any |= sqrt(dx * dx + dy * dy) <= limit;
        }
        if (any) return true;
    }
    return false;
}

API char GEOSDistanceWithin_r(H h, const Geom *a, const Geom *b, double limit) {
    if (boxes_are_beyond(a, b, limit)) return 0;
    NO_CURVES(h, a, 2); NO_CURVES(h, b, 2);
    if (is_empty(a) || is_empty(b)) return 0;
    if (corners_are_within(a, b, limit)) return 1;
    double ends[4], distance = apart(a, b, limit, ends);
    return trapped(h) ? 2 : distance <= limit;
}
API char GEOSPreparedDistanceWithin_r(H h, const GEOSPreparedGeometry *a, const Geom *b, double limit) {
    NO_CURVES(h, b, 2);
    return GEOSDistanceWithin_r(h, a->geometry, b, limit);
}

API Geom *GEOSNearestPoints_r(H h, const Geom *a, const Geom *b) {
    NO_CURVES(h, a, NULL); NO_CURVES(h, b, NULL);
    if (is_empty(a) || is_empty(b)) return NULL;
    Geom *sequence = sequence_new(2, false, false);
    apart(a, b, 0, sequence->xy);
    if (trapped(h)) { geom_free(sequence); return NULL; }
    return sequence;
}
API Geom *GEOSPreparedNearestPoints_r(H h, const GEOSPreparedGeometry *a, const Geom *b) {
    NO_CURVES(h, b, NULL);
    return GEOSNearestPoints_r(h, a->geometry, b);
}

/// In how many pieces a fraction cuts every edge, 0 if it is not one.
static uint64_t pieces_of(H h, double fraction) {
    if (fraction > 0 && fraction <= 1) return (uint64_t)fmin(rint(1 / fraction), 1e9);
    fail(h, "IllegalArgumentException: Fraction is not in range (0.0 - 1.0]");
    return 0;
}

static int hausdorff(H h, const Geom *a, const Geom *b, uint64_t pieces, double *answer) {
    if (!pieces) return 0;
    *answer = 0;
    if (!is_empty(a) && !is_empty(b)) QUIETLY(*answer = geos_hausdorff(SHAPE(shape_with_dots(a)), SHAPE(shape_with_dots(b)), pieces));
    return !trapped(h);
}
API int GEOSHausdorffDistance_r(H h, const Geom *a, const Geom *b, double *answer) { NO_CURVES(h, a, 0); NO_CURVES(h, b, 0); return hausdorff(h, a, b, 1, answer); }
API int GEOSHausdorffDistanceDensify_r(H h, const Geom *a, const Geom *b, double fraction, double *answer) {
    NO_CURVES(h, a, 0); NO_CURVES(h, b, 0);
    return hausdorff(h, a, b, pieces_of(h, fraction), answer);
}

/// Every point in its own order, with each edge cut in pieces. Counts only, if `out` is NULL.
static size_t walk(const Geom *g, uint64_t pieces, double *out) {
    size_t count = 0;
    if (is_collection(g)) {
        for (uint32_t i = 0; i < g->parts; i++) count += walk(g->children[i], pieces, out ? out + 2 * count : NULL);
        return count;
    }
    uint32_t sequences = g->type == POLYGON ? g->parts : 1;
    for (uint32_t s = 0; s < sequences; s++) {
        uint64_t start = g->type == POLYGON ? g->offsets[s] : 0, end = g->type == POLYGON ? g->offsets[s + 1] : g->count;
        if (start == end) continue;
        if (!out) { count += (end - start - 1) * pieces + 1; continue; }
        for (uint64_t i = start; i < end; i++) {
            const double *p = g->xy + 2 * i;
            memcpy(out + 2 * count++, p, 16);
            if (i + 1 == end) break;
            double dx = (p[2] - p[0]) / (double)pieces, dy = (p[3] - p[1]) / (double)pieces;
            for (uint64_t k = 1; k < pieces; k++, count++) {
                out[2 * count] = p[0] + (double)k * dx;
                out[2 * count + 1] = p[1] + (double)k * dy;
            }
        }
    }
    return count;
}

static int frechet(H h, const Geom *a, const Geom *b, uint64_t pieces, double *answer) {
    if (!pieces) return 0;
    if (is_empty(a) || is_empty(b)) { *answer = 0; return 1; }
    size_t n = walk(a, pieces, NULL), m = walk(b, pieces, NULL);
    double *points = room((n + m) * 16);
    walk(a, pieces, points);
    walk(b, pieces, points + 2 * n);
    *answer = geos_frechet(points, n, points + 2 * n, m);
    free(points);
    return !trapped(h);
}
API int GEOSFrechetDistance_r(H h, const Geom *a, const Geom *b, double *answer) { NO_CURVES(h, a, 0); NO_CURVES(h, b, 0); return frechet(h, a, b, 1, answer); }
API int GEOSFrechetDistanceDensify_r(H h, const Geom *a, const Geom *b, double fraction, double *answer) {
    NO_CURVES(h, a, 0); NO_CURVES(h, b, 0);
    return frechet(h, a, b, pieces_of(h, fraction), answer);
}

/// Whether a geometry is only lines, so that places along it have a meaning.
static bool only_lines(H h, const Geom *g) {
    if (g->type == LINE || g->type == RING || g->type == MULTILINE) return true;
    if (g->type == COLLECTION) {
        for (uint32_t i = 0; i < g->parts; i++) if (!only_lines(h, g->children[i])) return false;
        return true;
    }
    fail(h, "IllegalArgumentException: LinearIterator only supports lineal geometry components");
    return false;
}

/// Write where each line that is not empty ends.
static void end_tracks(const Geom *g, uint64_t **end) {
    if (is_collection(g)) { for (uint32_t i = 0; i < g->parts; i++) end_tracks(g->children[i], end); return; }
    if (g->count) { uint64_t start = **end; *++*end = start + g->count; }
}

/// The lines as one layer. A shape has those of no length among its points, but here they are lines too.
/// `made` is to be freed.
static Layer tracks_of(const Geom *g, void **made) {
    *made = NULL;
    if (!is_collection(g)) return (Layer){ g->xy, g->count, g->span, 2, g->one, 2, NULL, 0, NULL, 0 };
    const Shape *shape = shape_of(g);
    if (!shape->dots.point_count) return shape->lines;
    size_t points = walk(g, 1, NULL), lines = shape->dots.point_count + shape->lines.ring_offsets - 1;
    double *xy = *made = room(points * 16 + (lines + 1) * 8);
    uint64_t *offsets = (uint64_t *)(xy + 2 * points), *end = offsets;
    *end = 0;
    walk(g, 1, xy);
    end_tracks(g, &end);
    return (Layer){ xy, points, offsets, lines + 1, g->one, 2, NULL, 0, NULL, 0 };
}

API double GEOSProject_r(H h, const Geom *g, const Geom *p) {
    NO_CURVES(h, g, -1); NO_CURVES(h, p, -1);
    if (p->type != POINT) { fail(h, "third argument of GEOSProject_r must be Point"); return -1; }
    if (!only_lines(h, g)) return -1;
    if (is_empty(g) || !p->count) return 0;
    void *made;
    Layer tracks = tracks_of(g, &made);
    double along;
    QUIETLY(along = geos_project(LAYER(tracks), p->xy[0], p->xy[1]));
    free(made);
    return trapped(h) ? -1 : along;
}
static double track_length(const Geom *g) {
    double length = 0;
    GEOSLength_r(NULL, g, &length);
    return length;
}
API double GEOSProjectNormalized_r(H h, const Geom *g, const Geom *p) {
    NO_CURVES(h, g, -1); NO_CURVES(h, p, -1);
    double along = GEOSProject_r(h, g, p);
    if (along == -1) return -1;
    double length = is_empty(g) ? 0 : track_length(g);
    return trapped(h) ? -1 : length == 0 ? 0 : along / length;
}

/// Finds the Z from point i of a geometry on. Whether i is in it; if not, i is made to count from its end.
static bool height_at(const Geom *g, uint64_t *i, const double **z) {
    if (is_collection(g)) {
        for (uint32_t k = 0; k < g->parts; k++) if (height_at(g->children[k], i, z)) return true;
        return false;
    }
    if (*i >= g->count) { *i -= g->count; return false; }
    *z = g->has_z ? g->z + *i : NULL;
    return true;
}

API Geom *GEOSInterpolate_r(H h, const Geom *g, double along) {
    NO_CURVES(h, g, NULL);
    if (!only_lines(h, g)) return NULL;
    if (is_empty(g)) { Geom *none = empty_new(POINT); none->srid = g->srid; return none; }
    void *made;
    Layer tracks = tracks_of(g, &made);
    double fraction = 0;
    uint64_t at = geos_interpolate(LAYER(tracks), along, &fraction, 1);
    if (trapped(h)) { free(made); return NULL; }
    bool has_z = any_z(g);
    Geom *point = leaf_new(POINT, 1, has_z, false);
    point->srid = g->srid;
    const double *p = tracks.points + 2 * at;
    for (int k = 0; k < 2; k++) point->xy[k] = fraction == 0 ? p[k] : p[k] + (p[k + 2] - p[k]) * fraction;
    free(made);
    if (has_z) {
        uint64_t left = at;
        const double *z = NULL;
        height_at(g, &left, &z);
        point->z[0] = !z ? NAN : fraction == 0 ? z[0] : z[0] + (z[1] - z[0]) * fraction;
    }
    return point;
}
API Geom *GEOSInterpolateNormalized_r(H h, const Geom *g, double fraction) {
    NO_CURVES(h, g, NULL);
    if (!only_lines(h, g)) return NULL;
    double length = is_empty(g) ? 0 : track_length(g);
    if (trapped(h)) return NULL;
    return GEOSInterpolate_r(h, g, fraction * length);
}
