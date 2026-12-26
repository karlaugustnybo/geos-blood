// Whether geometries are valid and simple, and where not.
#include "answer.h"

uint64_t geos_validity(LAYER_TYPES, uint32_t allows_self_touch, double *place, size_t);
uint64_t geos_not_simple(LAYER_TYPES, LAYER_TYPES, uint32_t wants_all, uint64_t to);

enum { TRAPPED, VALID, NOT_FINITE, NOT_CLOSED, TOO_SHORT, SELF_INTERSECTION, RING_SELF_INTERSECTION };
static const char *const reasons[] = {
    NULL, "Valid Geometry", "Invalid Coordinate", "Ring is not closed", "Too few points in geometry component", "Self-intersection",
    "Ring Self-intersection", "Hole lies outside shell", "Holes are nested", "Nested shells", "Interior is disconnected",
};

static uint64_t lines_simple(const Geom *g, bool wants_all, Answer *to) {
    const uint64_t none[1] = { 0 };
    return geos_not_simple(g->xy, g->count, g->span, 2, g->one, 2, NULL, 0, NULL, 0, NULL, 0, none, 1, none, 1, NULL, 0, NULL, 0, wants_all, TO(to));
}

static uint64_t line_fault(const Geom *g, double *place) {
    const Point *points = (const Point *)g->xy;
    if (!g->count) return VALID;
    if (!is_finite(g)) {
        uint32_t i = 0;
        while (i + 1 < g->count && isfinite(points[i].x) && isfinite(points[i].y)) i++;
        memcpy(place, points + i, sizeof *points);
        return NOT_FINITE;
    }
    if (g->type == POINT) return VALID;
    memcpy(place, points, sizeof *points);
    uint32_t steps = 0, steps_min = g->type == RING ? 3 : 1;
    if (g->type == RING && (points[0].x != points[g->count - 1].x || points[0].y != points[g->count - 1].y)) return NOT_CLOSED;
    for (uint32_t i = 1; i < g->count && steps < steps_min; i++) steps += points[i].x != points[i - 1].x || points[i].y != points[i - 1].y;
    if (steps < steps_min) return TOO_SHORT;
    if (g->type != RING) return VALID;
    Answer answer = { 0 };
    uint64_t found = lines_simple(g, false, &answer);
    if (found > 1) memcpy(place, answer.dots.items[0]->xy, sizeof(Point));
    bag_drop(&answer.dots);
    return found > 1 ? RING_SELF_INTERSECTION : found;
}

static uint64_t fault_of(const Geom *g, bool allows_self_touch, double *place) {
    if (is_empty(g)) return VALID;
    if (g->type == POLYGON) {
        return geos_validity(g->xy, g->count, g->offsets, g->parts + 1, g->one, 2, NULL, 0, NULL, 0, allows_self_touch, place, 2);
    }
    if (g->type == MULTIPOLYGON) {
        Layer areas = shape_of(g)->areas;
        return geos_validity(LAYER(areas), allows_self_touch, place, 2);
    }
    if (!is_collection(g)) return line_fault(g, place);
    for (uint32_t i = 0; i < g->parts; i++) {
        uint64_t fault = fault_of(g->children[i], allows_self_touch, place);
        if (fault != VALID) return fault;
    }
    return VALID;
}

bool is_valid(const Geom *g) {
    double place[2];
    return fault_of(g, false, place) == VALID;
}

API char GEOSisValid_r(H h, const Geom *g) {
    NO_CURVES(h, g, 2);
    double place[2];
    uint64_t fault = fault_of(g, false, place);
    if (fault == TRAPPED) { trapped(h); return 2; }
    if (fault != VALID) notice(h, "%s at or near point %.17g %.17g", reasons[fault], place[0], place[1]);
    return fault == VALID;
}

static char *text_copy(const char *text) {
    char *copy = room(strlen(text) + 1);
    return strcpy(copy, text);
}

API char *GEOSisValidReason_r(H h, const Geom *g) {
    NO_CURVES(h, g, NULL);
    double place[2];
    uint64_t fault = fault_of(g, false, place);
    if (fault == TRAPPED) { trapped(h); return NULL; }
    if (fault == VALID) return text_copy(reasons[VALID]);
    char text[128];
    snprintf(text, sizeof text, "%s[%.15g %.15g]", reasons[fault], place[0], place[1]);
    return text_copy(text);
}

enum { ALLOWS_SELF_TOUCH = 1 };
API char GEOSisValidDetail_r(H h, const Geom *g, int flags, char **reason, Geom **location) {
    NO_CURVES(h, g, 2);
    double place[2];
    uint64_t fault = fault_of(g, flags & ALLOWS_SELF_TOUCH, place);
    if (reason) *reason = NULL;
    if (location) *location = NULL;
    if (fault == TRAPPED) { trapped(h); return 2; }
    if (fault == VALID) return 1;
    if (reason) *reason = text_copy(reasons[fault]);
    if (location) {
        *location = leaf_new(POINT, 1, false, false);
        memcpy((*location)->xy, place, sizeof place);
    }
    return 0;
}

/// How many places are not simple and one more, or 0 for a trap. `to` may be NULL.
static uint64_t count_not_simple(const Geom *g, bool wants_all, Answer *to) {
    if (is_empty(g) || g->type == POINT) return 1;
    if (g->type == LINE || g->type == RING) return lines_simple(g, wants_all, to);
    if (g->type == MULTIPOINT) {
        uint64_t found = 1;
        Seen seen = seen_new(g->parts);
        for (uint32_t i = 0; i < g->parts && (wants_all || found == 1); i++) {
            const Geom *dot = g->children[i];
            if (!dot->count || seen_add(&seen, *(const Point *)dot->xy)) continue;
            found++;
            if (to) bag_add(&to->dots, geom_clone(dot));
        }
        seen_drop(&seen);
        return found;
    }
    if (g->type == COLLECTION) {
        uint64_t found = 1;
        for (uint32_t i = 0; i < g->parts && (wants_all || found == 1); i++) {
            uint64_t more = count_not_simple(g->children[i], wants_all, to);
            if (!more) return 0;
            found += more - 1;
        }
        return found;
    }
    const Shape *shape = shape_of(g);
    return geos_not_simple(LAYER(shape->lines), LAYER(shape->areas), wants_all, TO(to));
}

API char GEOSisSimple_r(H h, const Geom *g) {
    NO_CURVES(h, g, 2);
    uint64_t found = count_not_simple(g, false, NULL);
    if (!found) { trapped(h); return 2; }
    return found == 1;
}

API char GEOSisClosed_r(H h, const Geom *g);
API char GEOSisRing_r(H h, const Geom *g) {
    if (g->type == COMPOUND || g->type == ARCS) return GEOSisClosed_r(h, g) && !is_empty(g) ? GEOSisSimple_r(h, g) : 0;
    if ((g->type != LINE && g->type != RING) || !g->count) return 0;
    const Point *points = (const Point *)g->xy;
    if (points[0].x != points[g->count - 1].x || points[0].y != points[g->count - 1].y) return 0;
    return GEOSisSimple_r(h, g);
}

API char GEOSisSimpleDetail_r(H h, const Geom *g, int find_all, Geom **location) {
    NO_CURVES(h, g, 2);
    Answer answer = { 0 };
    uint64_t found = count_not_simple(g, find_all, &answer);
    if (location) *location = NULL;
    if (!found) { bag_drop(&answer.dots); trapped(h); return 2; }
    if (location && found > 1) {
        // Each place once, though several edges may meet there.
        Seen seen = seen_new(answer.dots.count);
        Bag places = { 0 };
        for (uint32_t i = 0; i < answer.dots.count; i++) {
            Geom *dot = answer.dots.items[i];
            if (seen_add(&seen, *(const Point *)dot->xy)) bag_add(&places, dot); else geom_free(dot);
        }
        free(answer.dots.items);
        seen_drop(&seen);
        *location = bag_close_as(&places, MULTIPOINT);
    } else {
        bag_drop(&answer.dots);
    }
    return found == 1;
}
