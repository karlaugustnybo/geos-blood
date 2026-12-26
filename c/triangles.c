// Triangles between points, and the cells of points.
#include "geos.h"
#include "answer.h"
#include "heights.h"
#include "overlay.h"

uint64_t geos_triangulate(const double *points, size_t count, double tolerance, uint64_t only_edges, uint64_t to);
uint64_t geos_voronoi(const double *points, size_t count, double tolerance, uint64_t shape, const Box *within, size_t one, uint64_t to);

uint64_t geos_fill(const double *points, size_t, const uint64_t *rings, size_t, const uint64_t *polygons, size_t, uint64_t to);

/// All points of a geometry, or NULL if one is not finite.
static double *points_of(H h, const Geom *g, size_t *count) {
    if (!is_finite(g)) { fail(h, "IllegalArgumentException: Coordinates must be finite"); return NULL; }
    double *points = room((point_count(g) + 1) * 16);
    *count = point_count(g);
    pour_points(g, points);
    return points;
}

API Geom *GEOSDelaunayTriangulation_r(H h, const Geom *g, double tolerance, int only_edges) {
    NO_CURVES(h, g, NULL);
    size_t count = 0;
    double *points = points_of(h, g, &count);
    if (!points) return NULL;
    Answer answer = { 0 };
    uint64_t done = unless_stopped(h, geos_triangulate(points, count, tolerance, only_edges != 0, TO(&answer)));
    free(points);
    if (!done) { trapped(h); bag_drop(&answer.areas); bag_drop(&answer.lines); return NULL; }
    Bag *bag = only_edges ? &answer.lines : &answer.areas;
    bag->srid = g->srid;
    return with_heights(bag_close_as(bag, only_edges ? MULTILINE : COLLECTION), &g, 1, true);
}

API Geom *GEOSVoronoiDiagram_r(H h, const Geom *g, const Geom *within, double tolerance, int flags) {
    NO_CURVES(h, g, NULL); NO_CURVES(h, within, NULL);
    size_t count = 0;
    double *points = points_of(h, g, &count);
    if (!points) return NULL;
    Box box = box_of(g);
    if (count) {
        double wider = fmax(box.max_x - box.min_x, box.max_y - box.min_y);
        box = (Box){ box.min_x - wider, box.min_y - wider, box.max_x + wider, box.max_y + wider };
        if (within && !is_empty(within)) {
            Box other = box_of(within);
            box = (Box){ fmin(box.min_x, other.min_x), fmin(box.min_y, other.min_y), fmax(box.max_x, other.max_x), fmax(box.max_y, other.max_y) };
        }
    }
    bool only_edges = flags & 1;
    Answer answer = { 0 };
    uint64_t done = unless_stopped(h, geos_voronoi(points, count, tolerance, only_edges ? 1 : flags & 2, &box, 1, TO(&answer)));
    Geom *result = NULL;
    if (done > 1) {
        const double *p = points + 2 * ((done - 2) / 2);
        fail(h, done % 2 ? "No cell found for input coordinate %g %g" : "Multiple input coordinates in cell at %g %g", p[0], p[1]);
    } else if (!done) { trapped(h); bag_drop(&answer.areas); bag_drop(&answer.lines); }
    else {
        Bag *bag = only_edges ? &answer.lines : &answer.areas;
        bag->srid = g->srid;
        result = bag_close_as(bag, only_edges ? MULTILINE : COLLECTION);
    }
    free(points);
    return result;
}

API Geom *GEOSConstrainedDelaunayTriangulation_r(H h, const Geom *g) {
    NO_CURVES(h, g, NULL);
    const Shape *s = shape_of(g);
    Answer answer = { 0 };
    if (s->areas.point_count) {
        uint64_t done = s->finite ? geos_fill(s->areas.points, s->areas.point_count, s->areas.rings, s->areas.ring_offsets, s->areas.polygons, s->areas.polygon_offsets, TO(&answer)) : 2;
        if (done != 1) {
            if (!trapped(h)) fail(h, "IllegalArgumentException: Cannot triangulate an invalid polygon");
            bag_drop(&answer.areas);
            return NULL;
        }
    }
    answer.areas.srid = g->srid;
    return with_heights(bag_close_as(&answer.areas, COLLECTION), &g, 1, false);
}
