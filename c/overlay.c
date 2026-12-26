// Union, intersection and difference.
#include "geos.h"
#include "answer.h"

uint64_t geos_overlay(LAYER_TYPES, LAYER_TYPES, LAYER_TYPES, LAYER_TYPES, uint64_t operation, uint64_t to);
uint64_t geos_part_at(SHAPE_TYPES, double x, double y);

enum { INTERSECTION, UNION, DIFFERENCE, EITHER };
enum { EXTERIOR = 2 };

void geos_give(
    uint64_t to, const Point *dots, size_t dot_count, const Point *line_points, size_t line_point_count,
    const uint64_t *lines, size_t line_offsets, const Point *points, size_t point_count,
    const uint64_t *rings, size_t ring_offsets, const uint64_t *polygons, size_t polygon_offsets
);
void geos_give(
    uint64_t to, const Point *dots, size_t dot_count, const Point *line_points, size_t line_point_count,
    const uint64_t *lines, size_t line_offsets, const Point *points, size_t point_count,
    const uint64_t *rings, size_t ring_offsets, const uint64_t *polygons, size_t polygon_offsets
) {
    (void)line_point_count; (void)point_count;
    Answer *answer = (Answer *)(uintptr_t)to;
    uint32_t *counts = room(ring_offsets * sizeof *counts);
    for (size_t r = 1; r < ring_offsets; r++) counts[r - 1] = (uint32_t)(rings[r] - rings[r - 1]);
    for (size_t p = 1; p < polygon_offsets; p++) {
        uint64_t first = polygons[p - 1], end = polygons[p];
        Geom *g = polygon_new((uint32_t)(end - first), counts + first, false, false);
        memcpy(g->xy, points + rings[first], (rings[end] - rings[first]) * sizeof(Point));
        bag_add(&answer->areas, g);
    }
    free(counts);
    for (size_t l = 1; l < line_offsets; l++) {
        Geom *g = leaf_new(LINE, (uint32_t)(lines[l] - lines[l - 1]), false, false);
        memcpy(g->xy, line_points + lines[l - 1], (lines[l] - lines[l - 1]) * sizeof(Point));
        bag_add(&answer->lines, g);
    }
    for (size_t d = 0; d < dot_count; d++) {
        Geom *g = leaf_new(POINT, 1, false, false);
        memcpy(g->xy, dots + d, sizeof(Point));
        bag_add(&answer->dots, g);
    }
}

static bool has_more_than_dots(const Shape *s) { return s->lines.point_count || s->areas.point_count; }
static bool box_has(Box box, Point p) { return p.x >= box.min_x && p.x <= box.max_x && p.y >= box.min_y && p.y <= box.max_y; }
static bool is_in(const Shape *s, Point p) { return box_has(s->box, p) && geos_part_at(SHAPE(s), p.x, p.y) != EXTERIOR; }

/// Add the points of `own` that the operation keeps, given whether they are in the other one.
static void take_dots(const Shape *own, const Shape *other, int operation, Seen *seen, Bag *dots) {
    Shape thick = *own;
    thick.dots = (Layer){ 0 };
    thick.dots.rings = own->dots.rings; thick.dots.polygons = own->dots.polygons;
    Shape other_thick = *other;
    other_thick.dots = (Layer){ 0 };
    const Point *points = (const Point *)own->dots.points;
    for (size_t i = 0; i < own->dots.point_count; i++) {
        Point p = points[i];
        bool covered = has_more_than_dots(own) && is_in(&thick, p);
        bool in_other = operation == UNION ? has_more_than_dots(other) && is_in(&other_thick, p) : is_in(other, p);
        bool kept = operation == INTERSECTION ? in_other && !(covered && has_more_than_dots(other) && is_in(&other_thick, p)) : !in_other && !covered;
        if (!kept || !seen_add(seen, p)) continue;
        Geom *g = leaf_new(POINT, 1, false, false);
        memcpy(g->xy, &p, sizeof p);
        bag_add(dots, g);
    }
}

static int type_of_dimension(int dimension) {
    return dimension < 0 ? COLLECTION : dimension == 0 ? POINT : dimension == 1 ? LINE : POLYGON;
}

static int empty_type(const Geom *a, const Geom *b, int operation) {
    int d = dimension(a), e = b ? dimension(b) : d;
    return type_of_dimension(operation == INTERSECTION ? (d < e ? d : e) : operation == DIFFERENCE ? d : d > e ? d : e);
}

static void bag_pour(Bag *into, Bag *from) {
    for (uint32_t i = 0; i < from->count; i++) bag_add(into, from->items[i]);
    into->failed |= from->failed;
    free(from->items);
    *from = (Bag){ 0 };
}

static const Shape nothing = { .box = { INFINITY, INFINITY, -INFINITY, -INFINITY }, .finite = true, .dimension = -1 };

static Geom *overlay(H h, const Geom *a, const Geom *b, int operation) {
    const Shape *s = shape_with_dots(a), *t = b ? shape_with_dots(b) : &nothing;
    if (!s->finite || !t->finite) { fail(h, "IllegalArgumentException: Overlay input has coordinates that are not finite"); return NULL; }
    Answer answer = { 0 };
    bool in_area = has_more_than_dots(s) || has_more_than_dots(t);
    if (operation == INTERSECTION && !(has_more_than_dots(s) && has_more_than_dots(t) && boxes_meet(s->box, t->box))) in_area = false;
    if (in_area) {
        uint64_t done = geos_overlay(LAYER(s->lines), LAYER(s->areas), LAYER(t->lines), LAYER(t->areas), operation, (uintptr_t)&answer);
        if (done != 1) {
            if (!trapped(h)) fail(h, done == 3
                ? "TopologyException: side location conflict. This can occur if the input geometry is invalid."
                : "TopologyException: found non-noded intersection");
            bag_drop(&answer.areas); bag_drop(&answer.lines); bag_drop(&answer.dots);
            return NULL;
        }
    }
    size_t dots = s->dots.point_count + t->dots.point_count;
    if (dots) {
        Seen seen = seen_new(dots + answer.dots.count);
        for (uint32_t i = 0; i < answer.dots.count; i++) seen_add(&seen, *(Point *)answer.dots.items[i]->xy);
        take_dots(s, t, operation, &seen, &answer.dots);
        if (operation != DIFFERENCE) take_dots(t, s, operation, &seen, &answer.dots);
        seen_drop(&seen);
    }
    bag_pour(&answer.areas, &answer.lines);
    bag_pour(&answer.areas, &answer.dots);
    answer.areas.srid = a->srid;
    return bag_close(&answer.areas, empty_type(a, b, operation));
}

API Geom *GEOSIntersection_r(H h, const Geom *a, const Geom *b) { return overlay(h, a, b, INTERSECTION); }
API Geom *GEOSUnion_r(H h, const Geom *a, const Geom *b) { return overlay(h, a, b, UNION); }
API Geom *GEOSDifference_r(H h, const Geom *a, const Geom *b) { return overlay(h, a, b, DIFFERENCE); }
API Geom *GEOSSymDifference_r(H h, const Geom *a, const Geom *b) { return overlay(h, a, b, EITHER); }

API Geom *GEOSUnaryUnion_r(H h, const Geom *g) {
    // GEOS answers a lone polygon as it is, and this type for polygons that are empty.
    if (is_empty(g) && dimension(g) == 2) { Geom *none = empty_new(COLLECTION); none->srid = g->srid; return none; }
    if (g->type == POLYGON) return geom_clone(g);
    return overlay(h, g, NULL, UNION);
}
API Geom *GEOSUnionCascaded_r(H h, const Geom *g) { return GEOSUnaryUnion_r(h, g); }
