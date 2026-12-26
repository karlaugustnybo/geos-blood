// Union, intersection and difference.
#include "geos.h"
#include "answer.h"
#include "heights.h"
#include "overlay.h"

uint64_t geos_overlay(LAYER_TYPES, LAYER_TYPES, LAYER_TYPES, LAYER_TYPES, uint64_t operation, double grid, uint32_t keeps_collapsed, uint64_t to);
uint64_t geos_part_at(SHAPE_TYPES, double x, double y);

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
static Box widened(Box box, double by) { return (Box){ box.min_x - by, box.min_y - by, box.max_x + by, box.max_y + by }; }
static bool is_in(const Shape *s, Point p) { return box_has(s->box, p) && geos_part_at(SHAPE(s), p.x, p.y) != EXTERIOR; }

/// Add the points of `own` that the operation keeps, given whether they are in the other one.
static void take_dots(const Shape *own, const Shape *other, int operation, double grid, Seen *seen, Bag *dots) {
    Shape thick = *own;
    thick.dots = (Layer){ 0 };
    thick.dots.rings = own->dots.rings; thick.dots.polygons = own->dots.polygons;
    Shape other_thick = *other;
    other_thick.dots = (Layer){ 0 };
    const Point *points = (const Point *)own->dots.points;
    for (size_t i = 0; i < own->dots.point_count; i++) {
        Point p = points[i];
        if (grid > 0) p = round_to(grid, p);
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

static int greater_of(int a, int b) { return a > b ? a : b; }

/// The dimension of what is in a geometry, or of its empty parts if nothing is.
static int filled_dimension(const Geom *g, const Shape *s) {
    return s->areas.point_count ? 2 : s->lines.point_count ? 1 : s->dots.point_count ? 0 : dimension(g);
}

static int empty_type(int d, int e, int operation) {
    return type_of_dimension(operation == INTERSECTION ? (d < e ? d : e) : operation == DIFFERENCE ? d : greater_of(d, e));
}

static void bag_pour(Bag *into, Bag *from) {
    for (uint32_t i = 0; i < from->count; i++) bag_add(into, from->items[i]);
    into->failed |= from->failed;
    free(from->items);
    *from = (Bag){ 0 };
}

static const Shape nothing = { .box = { INFINITY, INFINITY, -INFINITY, -INFINITY }, .finite = true, .dimension = -1 };

static bool is_mixed(const Shape *s) { return (s->areas.point_count > 0) + (s->lines.point_count > 0) + (s->dots.point_count > 0) > 1; }
static bool has_only_dots(const Shape *s) { return s->dots.point_count && !has_more_than_dots(s); }

static void add_copies(Bag *bag, const Geom *g) {
    if (g->type < MULTIPOINT) { if (!is_empty(g)) bag_add(bag, geom_clone(g)); return; }
    for (uint32_t i = 0; i < g->parts; i++) add_copies(bag, g->children[i]);
}

static Geom *refuse(H h, Answer *answer, uint64_t done) {
    if (!trapped(h)) {
        if (done == 3 && answer->dots.count) {
            const Point *p = (const Point *)answer->dots.items[0]->xy;
            fail(h, "TopologyException: side location conflict at %.17g %.17g. This can occur if the input geometry is invalid.", p->x, p->y);
        } else {
            fail(h, "TopologyException: found non-noded intersection");
        }
    }
    bag_drop(&answer->areas); bag_drop(&answer->lines); bag_drop(&answer->dots);
    return NULL;
}

static Geom *rounded_copy(const Geom *g, double grid) {
    Geom *copy = geom_clone(g);
    set_grid(copy, grid);
    return on_grid_of(copy, copy);
}

Geom *overlay(H h, const Geom *a, const Geom *b, int operation, double grid) {
    const Shape *s = shape_with_dots(a), *t = b ? shape_with_dots(b) : &nothing;
    if (b && grid > 0 && s->finite && t->finite && has_only_dots(s) && has_only_dots(t)) {
        Geom *own = rounded_copy(a, grid), *other = rounded_copy(b, grid);
        Geom *result = overlay(h, own, other, operation, 0);
        geom_free(own); geom_free(other);
        set_grid(result, a->grid);
        return result;
    }
    if (!s->finite || !t->finite) { fail(h, "IllegalArgumentException: Overlay input has coordinates that are not finite"); return NULL; }
    int d = filled_dimension(a, s), e = b ? filled_dimension(b, t) : d;
    bool apart = !boxes_meet(widened(s->box, grid), t->box);
    bool has_more = has_more_than_dots(s) && has_more_than_dots(t);
    const Geom *sources[2] = { a, b };
    Answer answer = { 0 };
    if (b && operation == INTERSECTION && apart) {
        Geom *none = empty_new(empty_type(d, e, operation));
        none->srid = a->srid; none->grid = a->grid;
        none->has_z = any_z(a) && any_z(b);
        return none;
    }
    if (b && (operation == UNION || operation == EITHER) && grid <= 0 && apart && !is_empty(a) && !is_empty(b) && !is_mixed(s) && !is_mixed(t)) {
        add_copies(&answer.areas, a);
        add_copies(&answer.areas, b);
        answer.areas.srid = a->srid;
        return bag_close(&answer.areas, COLLECTION);
    }
    // Rounded lines and areas may take in points that they did not before.
    size_t dots = s->dots.point_count + t->dots.point_count;
    Geom *rounded = NULL;
    if (operation == INTERSECTION ? has_more : has_more_than_dots(s) || has_more_than_dots(t)) {
        uint64_t done = unless_stopped(h, geos_overlay(LAYER(s->lines), LAYER(s->areas), LAYER(t->lines), LAYER(t->areas), operation, grid, b && grid > 0, TO(&answer)));
        if (done != 1) return refuse(h, &answer, done);
        if (grid > 0 && dots && (operation == UNION || operation == EITHER)) {
            bag_pour(&answer.areas, &answer.lines);
            rounded = bag_close(&answer.areas, COLLECTION);
            add_copies(&answer.areas, rounded);
        }
    }
    if (dots) {
        Seen seen = seen_new(dots + answer.dots.count);
        for (uint32_t i = 0; i < answer.dots.count; i++) seen_add(&seen, *(Point *)answer.dots.items[i]->xy);
        const Shape *around = rounded ? shape_with_dots(rounded) : NULL;
        Shape own = *s, other = *t;
        if (rounded) { own.areas = own.lines = other.areas = other.lines = (Layer){ 0 }; }
        take_dots(rounded ? &own : s, has_only_dots(s) && rounded ? around : t, operation, grid, &seen, &answer.dots);
        if (operation != DIFFERENCE) take_dots(rounded ? &other : t, has_only_dots(t) && rounded ? around : s, operation, grid, &seen, &answer.dots);
        seen_drop(&seen);
    }
    bag_pour(&answer.areas, &answer.lines);
    bag_pour(&answer.areas, &answer.dots);
    answer.areas.srid = a->srid;
    Geom *result = bag_close(&answer.areas, empty_type(d, e, operation));
    geom_free(rounded);
    result = with_heights_on(grid, result, sources, b ? 2 : 1);
    set_grid(result, a->grid);
    return result;
}

/// What GEOS refuses when a grid is given: parts of different kinds in one geometry.
static Geom *overlay_on(H h, const Geom *a, const Geom *b, int operation, double grid) {
    const Shape *s = shape_with_dots(a), *t = shape_with_dots(b);
    if (is_mixed(s) || is_mixed(t)) {
        bool is_apart = operation == INTERSECTION && !boxes_meet(s->box, t->box);
        bool takes_dots = operation == INTERSECTION ? has_only_dots(s) || has_only_dots(t) : operation == DIFFERENCE && has_only_dots(s);
        if (!is_apart && !takes_dots) { fail(h, "IllegalArgumentException: Overlay input is mixed-dimension"); return NULL; }
    }
    return overlay(h, a, b, operation, step_for(grid, a));
}

API Geom *GEOSIntersection_r(H h, const Geom *a, const Geom *b) { NO_CURVES(h, a, NULL); NO_CURVES(h, b, NULL); return overlay(h, a, b, INTERSECTION, a->grid); }
API Geom *GEOSUnion_r(H h, const Geom *a, const Geom *b) { NO_CURVES(h, a, NULL); NO_CURVES(h, b, NULL); return overlay(h, a, b, UNION, a->grid); }
API Geom *GEOSDifference_r(H h, const Geom *a, const Geom *b) { NO_CURVES(h, a, NULL); NO_CURVES(h, b, NULL); return overlay(h, a, b, DIFFERENCE, a->grid); }
API Geom *GEOSSymDifference_r(H h, const Geom *a, const Geom *b) { NO_CURVES(h, a, NULL); NO_CURVES(h, b, NULL); return overlay(h, a, b, EITHER, a->grid); }
API Geom *GEOSIntersectionPrec_r(H h, const Geom *a, const Geom *b, double grid) { NO_CURVES(h, a, NULL); NO_CURVES(h, b, NULL); return overlay_on(h, a, b, INTERSECTION, grid); }
API Geom *GEOSUnionPrec_r(H h, const Geom *a, const Geom *b, double grid) { NO_CURVES(h, a, NULL); NO_CURVES(h, b, NULL); return overlay_on(h, a, b, UNION, grid); }
API Geom *GEOSDifferencePrec_r(H h, const Geom *a, const Geom *b, double grid) { NO_CURVES(h, a, NULL); NO_CURVES(h, b, NULL); return overlay_on(h, a, b, DIFFERENCE, grid); }
API Geom *GEOSSymDifferencePrec_r(H h, const Geom *a, const Geom *b, double grid) { NO_CURVES(h, a, NULL); NO_CURVES(h, b, NULL); return overlay_on(h, a, b, EITHER, grid); }

API Geom *GEOSUnaryUnionPrec_r(H h, const Geom *g, double grid) {
    NO_CURVES(h, g, NULL);
    const Geom *first = g;
    while (is_collection(first) && first->parts) first = first->children[0];
    double own_grid = first->grid;
    Geom *result;
    // GEOS answers a lone polygon as it is, and this type for polygons that are empty.
    if (is_empty(g) && dimension(g) == 2) {
        result = empty_new(COLLECTION);
    } else if (g->type == POLYGON || (g->parts == 1 && first == g->children[0] && first->type == POLYGON)) {
        result = geom_clone(first);
    } else {
        result = overlay(h, g, NULL, UNION, step_for(grid, first));
    }
    if (!result) return NULL;
    result->srid = g->srid;
    set_grid(result, own_grid);
    return result;
}
API Geom *GEOSUnaryUnion_r(H h, const Geom *g) { NO_CURVES(h, g, NULL); return GEOSUnaryUnionPrec_r(h, g, 0); }
API Geom *GEOSUnionCascaded_r(H h, const Geom *g) { NO_CURVES(h, g, NULL); return GEOSUnaryUnion_r(h, g); }

/// Every place on a line that something else meets becomes an end.
API Geom *GEOSNode_r(H h, const Geom *g) {
    NO_CURVES(h, g, NULL);
    if (is_empty(g)) return geom_clone(g);
    Geom *edges = as_lines(g);
    Answer answer = { 0 };
    const Shape *s = shape_of(edges);
    uint64_t done = !s->finite ? 0 : geos_overlay(LAYER(s->lines), LAYER(nothing.areas), LAYER(nothing.lines), LAYER(nothing.areas), UNION, g->grid, false, TO(&answer));
    if (done != 1) {
        geom_free(edges);
        return refuse(h, &answer, done);
    }
    answer.lines.srid = g->srid;
    Geom *result = with_heights_on(g->grid, bag_close_as(&answer.lines, MULTILINE), &g, 1);
    geom_free(edges);
    set_grid(result, g->grid);
    return result;
}
