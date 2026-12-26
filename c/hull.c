// Hulls, rectangles and circles around a geometry or within it, its clearance, and a point on it.
#include <math.h>
#include "geos.h"
#include "heights.h"
#include "overlay.h"

uint64_t geos_hull(const double *, size_t, Point *, size_t);
void geos_least_rectangle(const Point *, size_t, Point *, size_t);
void geos_least_width(const Point *, size_t, Point *, size_t);
double geos_least_circle(const Point *, size_t, Point *, size_t);
void geos_circle_ring(double x, double y, double radius, uint64_t quarter, double *, size_t);
uint64_t geos_clearance(SHAPE_TYPES, Point *, size_t);
void geos_point_inside(SHAPE_TYPES, double *, size_t);
void geos_widest_circle(LAYER_TYPES, const Box *, size_t, double tolerance, double *, size_t);
void geos_emptiest_circle(SHAPE_TYPES, LAYER_TYPES, const Box *, size_t, double tolerance, double *, size_t);

typedef struct { Point *points; size_t count; } Corners;

size_t point_count(const Geom *g) {
    if (!is_collection(g)) return g->count;
    size_t count = 0;
    for (uint32_t i = 0; i < g->parts; i++) count += point_count(g->children[i]);
    return count;
}
double *pour_points(const Geom *g, double *to) {
    if (is_collection(g)) {
        for (uint32_t i = 0; i < g->parts; i++) to = pour_points(g->children[i], to);
        return to;
    }
    size_t count = point_count(g);
    if (count) memcpy(to, g->xy, count * sizeof(Point));
    return to + 2 * count;
}

/// The corners of the hull, clockwise and not closed, to be freed. NULL if Blood stopped on an error. Holes are
/// left out for one polygon, which only matters if they are outside it, but then answers are as those of GEOS.
static Corners corners_of(H h, const Geom *g, bool with_holes) {
    size_t count = g->type == POLYGON && g->count && !with_holes ? g->offsets[1] : point_count(g);
    Point *corners = room((count + 1) * sizeof *corners);
    double *points = g->xy;
    if (is_collection(g)) { points = room((count + 1) * sizeof(Point)); pour_points(g, points); }
    uint64_t found = geos_hull(points, count, corners, count);
    if (points != g->xy) free(points);
    if (!found) { trapped(h); free(corners); return (Corners){ NULL, 0 }; }
    return (Corners){ corners, found - 1 };
}

/// A polygon with these corners, or a line or point if there are fewer than three.
static Geom *outline(const Point *corners, size_t count) {
    if (!count) return empty_new(COLLECTION);
    uint32_t closed = (uint32_t)count + 1;
    Geom *g = count < 3 ? leaf_new(count == 1 ? POINT : LINE, (uint32_t)count, false, false) : polygon_new(1, &closed, false, false);
    memcpy(g->xy, corners, count * sizeof *corners);
    if (count > 2) memcpy(g->xy + 2 * count, corners, sizeof *corners);
    return g;
}

static Geom *line_between(const Point ends[2]) {
    Geom *g = leaf_new(LINE, 2, false, false);
    memcpy(g->xy, ends, 2 * sizeof *ends);
    return g;
}
static Geom *point_at(Point p) {
    Geom *g = leaf_new(POINT, 1, false, false);
    memcpy(g->xy, &p, sizeof p);
    return g;
}
/// `made` as the answer for `g`, unless Blood stopped on an error.
static Geom *answer(H h, const Geom *g, Geom *made) {
    if (trapped(h)) { geom_free(made); return NULL; }
    made->srid = g->srid;
    return made;
}

API Geom *GEOSConvexHull_r(H h, const Geom *g) {
    NO_CURVES(h, g, NULL);
    Corners c = corners_of(h, g, false);
    if (!c.points) return NULL;
    Geom *hull = answer(h, g, outline(c.points, c.count));
    free(c.points);
    return on_grid_of(g, with_heights(hull, &g, 1, false));
}

API Geom *GEOSMinimumRotatedRectangle_r(H h, const Geom *g) {
    NO_CURVES(h, g, NULL);
    if (is_empty(g)) return answer(h, g, empty_new(POLYGON));
    Corners c = corners_of(h, g, true);
    if (!c.points) return NULL;
    Point rectangle[4];
    if (c.count > 2) geos_least_rectangle(c.points, c.count, rectangle, 4);
    Geom *made = answer(h, g, c.count > 2 ? outline(rectangle, 4) : outline(c.points, c.count));
    free(c.points);
    return made;
}

API Geom *GEOSMinimumWidth_r(H h, const Geom *g) {
    NO_CURVES(h, g, NULL);
    if (is_empty(g)) return answer(h, g, empty_new(LINE));
    Corners c = corners_of(h, g, false);
    if (!c.points) return NULL;
    Point ends[2] = { c.points[0], c.points[0] };
    if (c.count > 2) QUIETLY(geos_least_width(c.points, c.count, ends, 2));
    free(c.points);
    return answer(h, g, line_between(ends));
}

enum { CIRCLE_QUARTER = 8 };

API Geom *GEOSMinimumBoundingCircle_r(H h, const Geom *g, double *radius, Geom **center) {
    NO_CURVES(h, g, NULL);
    if (radius) *radius = 0;
    if (center) *center = NULL;
    if (is_empty(g)) {
        if (center) *center = answer(h, g, empty_new(POINT));
        return answer(h, g, empty_new(POLYGON));
    }
    Corners c = corners_of(h, g, false);
    if (!c.points) return NULL;
    Point middle = c.points[0];
    double reach = c.count > 1 ? geos_least_circle(c.points, c.count, &middle, 1) : 0;
    bool is_dot = c.count == 1;
    free(c.points);
    Geom *circle;
    if (is_dot) circle = point_count(g) == 1 ? point_at(middle) : empty_new(POLYGON);
    else {
        uint32_t count = 4 * CIRCLE_QUARTER + 1;
        circle = polygon_new(1, &count, false, false);
        geos_circle_ring(middle.x, middle.y, reach, CIRCLE_QUARTER, circle->xy, count);
    }
    circle = answer(h, g, circle);
    if (!circle) return NULL;
    if (radius) *radius = reach;
    if (center) *center = answer(h, g, point_at(middle));
    return circle;
}

API int GEOSMinimumClearance_r(H h, const Geom *g, double *distance) {
    NO_CURVES(h, g, 0);
    Point ends[2];
    uint64_t found = is_empty(g) ? 2 : geos_clearance(SHAPE(shape_with_dots(g)), ends, 2);
    if (!found) { trapped(h); return 2; }
    double dx = ends[1].x - ends[0].x, dy = ends[1].y - ends[0].y;
    *distance = found == 2 ? INFINITY : sqrt(dx * dx + dy * dy);
    return 0;
}
API Geom *GEOSMinimumClearanceLine_r(H h, const Geom *g) {
    NO_CURVES(h, g, NULL);
    Point ends[2];
    uint64_t found = is_empty(g) ? 2 : geos_clearance(SHAPE(shape_with_dots(g)), ends, 2);
    if (!found) { trapped(h); return NULL; }
    return answer(h, g, found == 2 ? empty_new(LINE) : line_between(ends));
}

/// What `area_point_inside` of inside.blood answers, for one short ring that crosses its middle height twice, as most
/// do. False if it is anything else.
static bool point_inside_few(const Geom *g, Point *place) {
    // Rounded as there.
#pragma STDC FP_CONTRACT OFF
    enum { FEW = 24 };
    if (g->type != POLYGON || g->parts != 1 || g->count > FEW || !is_finite(g)) return false;
    const Point *points = (const Point *)g->xy;
    Box box = box_of(g);
    double middle = box.min_y + (box.max_y - box.min_y) / 2, low = box.min_y, high = box.max_y;
    for (uint32_t i = 0; i < g->count; i++) {
        double y = points[i].y, below = y <= middle ? y : low, above = y <= middle ? high : y;
        low = below > low ? below : low;
        high = above < high ? above : high;
    }
    double y = low + (high - low) / 2, x[2];
    uint32_t count = 0;
    for (uint32_t i = 1; i < g->count; i++) {
        Point a = points[i - 1], b = points[i];
        if ((a.y > y) == (b.y > y)) continue;
        if (count == 2) return false;
        x[count++] = a.x + (y - a.y) / (b.y - a.y) * (b.x - a.x);
    }
    if (count != 2 || x[0] == x[1]) return false;
    double width = fabs(x[1] - x[0]);
    *place = (Point){ (x[0] < x[1] ? x[0] : x[1]) + width / 2, y };
    return true;
}

API Geom *GEOSPointOnSurface_r(H h, const Geom *g) {
    NO_CURVES(h, g, NULL);
    if (is_empty(g)) return answer(h, g, empty_new(POINT));
    if (g->type == POINT) return geom_clone(g);
    Geom *point = leaf_new(POINT, 1, false, false);
    if (point_inside_few(g, (Point *)point->xy)) return answer(h, g, point);
    const Shape *shape = shape_with_dots(g);
    geos_point_inside(SHAPE(shape), point->xy, 1);
    point = answer(h, g, point);
    return shape->dimension < 2 ? with_heights(point, &g, 1, false) : point;
}

API Geom *GEOSMaximumInscribedCircle_r(H h, const Geom *g, double tolerance) {
    NO_CURVES(h, g, NULL);
    if (g->type != POLYGON && g->type != MULTIPOLYGON) {
        fail(h, g->type == COLLECTION ? "IllegalArgumentException: Operation not supported by GeometryCollection\n"
            : "IllegalArgumentException: Input must be a Polygon or MultiPolygon");
        return NULL;
    }
    if (is_empty(g)) { fail(h, "IllegalArgumentException: Empty input is not supported"); return NULL; }
    const Shape *shape = shape_of(g);
    if (!shape->finite) { fail(h, "IllegalArgumentException: Input has coordinates that are not finite"); return NULL; }
    Geom *line = leaf_new(LINE, 2, false, false);
    geos_widest_circle(LAYER(shape->areas), &shape->box, 1, tolerance, line->xy, 2);
    return answer(h, g, line);
}

API Geom *GEOSLargestEmptyCircle_r(H h, const Geom *g, const Geom *boundary, double tolerance) {
    NO_CURVES(h, g, NULL); NO_CURVES(h, boundary, NULL);
    if (is_empty(g)) { fail(h, "IllegalArgumentException: Empty obstacles geometry is not supported"); return NULL; }
    const Shape *shape = shape_with_dots(g);
    if (!shape->finite) { fail(h, "IllegalArgumentException: Input has coordinates that are not finite"); return NULL; }
    if (boundary && !is_empty(boundary) && dimension(boundary) < 2) {
        fail(h, "IllegalArgumentException: Boundary must be polygonal");
        return NULL;
    }
    Geom *hull = !boundary || is_empty(boundary) ? GEOSConvexHull_r(h, g) : NULL;
    const Geom *within = hull ? hull : boundary;
    if (!within) return NULL;
    Geom *line;
    if (dimension(within) < 2) {
        Point ends[2];
        memcpy(ends, within->xy, sizeof *ends);
        ends[1] = ends[0];
        line = line_between(ends);
    } else {
        const Shape *area = shape_of(within);
        line = leaf_new(LINE, 2, false, false);
        geos_emptiest_circle(SHAPE(shape), LAYER(area->areas), &area->box, 1, tolerance, line->xy, 2);
    }
    if (hull) geom_free(hull);
    return answer(h, g, line);
}
