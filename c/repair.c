// Making geometries valid. See NOTICE.
#include "answer.h"
#include "heights.h"
#include "overlay.h"

typedef struct { int method, keeps_collapsed; } GEOSMakeValidParams;
/// Areas are what an odd number of rings goes around, and all lines are kept; or shells without holes, however
/// often rings go around, and nothing else is.
enum { ALL_LINES, SHELLS_AND_HOLES, METHODS };

API GEOSMakeValidParams *GEOSMakeValidParams_create_r(H);
API void GEOSMakeValidParams_destroy_r(H, GEOSMakeValidParams *);
API int GEOSMakeValidParams_setKeepCollapsed_r(H, GEOSMakeValidParams *, int);
API int GEOSMakeValidParams_setMethod_r(H, GEOSMakeValidParams *, int);
API Geom *GEOSMakeValid_r(H, const Geom *);
API Geom *GEOSMakeValidWithParams_r(H, const Geom *, const GEOSMakeValidParams *);
char GEOSDistanceWithin_r(H, const Geom *, const Geom *, double);
Geom *GEOSBuildArea_r(H, const Geom *);
Geom *GEOSNode_r(H, const Geom *);
Geom *GEOSUnaryUnion_r(H, const Geom *);

uint64_t geos_area_in_ring(const Point *, size_t, uint64_t to);

static bool is_one_point(const double *xy, size_t count) {
    for (size_t i = 1; i < count; i++) if (xy[2 * i] != xy[0] || xy[2 * i + 1] != xy[1]) return false;
    return count > 0;
}
static Geom *point_of(const Geom *g, size_t at) {
    Geom *point = leaf_new(POINT, 1, g->has_z, g->has_m);
    memcpy(point->xy, g->xy + 2 * at, 2 * sizeof(double));
    if (g->has_z) point->z[0] = g->z[at];
    if (g->has_m) point->m[0] = g->m[at];
    return point;
}

// The first method.

/// Steps between two points, whichever way they go.
typedef struct { Point from, to; } Step;
typedef struct { Step *slots; bool *used; size_t mask; } Steps;

static Step step_of(const double *xy) {
    Point a = { xy[0], xy[1] }, b = { xy[2], xy[3] };
    return a.x < b.x || (a.x == b.x && a.y < b.y) ? (Step){ a, b } : (Step){ b, a };
}
static size_t slot_of(const Steps *steps, Step step) {
    double parts[4] = { step.from.x + 0.0, step.from.y + 0.0, step.to.x + 0.0, step.to.y + 0.0 };
    uint64_t mixed = 0;
    for (int i = 0; i < 4; i++) {
        uint64_t bits;
        memcpy(&bits, parts + i, 8);
        mixed = (mixed ^ bits) * 0x9e3779b97f4a7c15u;
        mixed ^= mixed >> 32;
    }
    size_t at = mixed & steps->mask;
    for (; steps->used[at]; at = (at + 1) & steps->mask) {
        Step s = steps->slots[at];
        if (s.from.x == step.from.x && s.from.y == step.from.y && s.to.x == step.to.x && s.to.y == step.to.y) break;
    }
    return at;
}
static void steps_add(Steps *steps, const Geom *g) {
    for (uint32_t i = 0; is_collection(g) && i < g->parts; i++) steps_add(steps, g->children[i]);
    if (g->type != POLYGON) return;
    for (uint32_t ring = 0; ring < g->parts; ring++) {
        for (uint64_t i = g->offsets[ring]; i + 1 < g->offsets[ring + 1]; i++) {
            Step step = step_of(g->xy + 2 * i);
            size_t at = slot_of(steps, step);
            steps->slots[at] = step;
            steps->used[at] = true;
        }
    }
}
/// Leave out the lines on the border of an area. All of a line is, or none.
static Geom *without_border(Geom *lines, const Geom *area) {
    size_t size = 16;
    while (size < 2 * (size_t)point_count(area)) size *= 2;
    Steps steps = { room(size * sizeof(Step)), calloc(size, 1), size - 1 };
    if (!steps.used) abort();
    steps_add(&steps, area);
    Bag rest = { .srid = lines->srid };
    for (uint32_t i = 0; i < lines->parts; i++) {
        const Geom *line = lines->children[i];
        if (!steps.used[slot_of(&steps, step_of(line->xy))]) bag_add(&rest, geom_clone(line));
    }
    free(steps.slots); free(steps.used);
    geom_free(lines);
    return bag_close_as(&rest, MULTILINE);
}

/// Rings that are one point where no line has one.
static void add_lost_points(Bag *dots, const Geom *g, const Geom *lines) {
    Seen seen = seen_new(point_count(g) + point_count(lines));
    for (uint32_t i = 0; i < lines->parts; i++) {
        const Geom *line = lines->children[i];
        for (uint32_t j = 0; j < line->count; j++) seen_add(&seen, (Point){ line->xy[2 * j], line->xy[2 * j + 1] });
    }
    uint32_t count = g->type == MULTIPOLYGON ? g->parts : 1;
    for (uint32_t i = 0; i < count; i++) {
        const Geom *polygon = g->type == MULTIPOLYGON ? g->children[i] : g;
        for (uint32_t ring = 0; ring < polygon->parts; ring++) {
            size_t start = polygon->offsets[ring], length = polygon->offsets[ring + 1] - start;
            if (!is_one_point(polygon->xy + 2 * start, length)) continue;
            if (seen_add(&seen, *(const Point *)(polygon->xy + 2 * start))) bag_add(dots, point_of(polygon, start));
        }
    }
    seen_drop(&seen);
}

/// One geometry of all that there is of some kinds, each kind as one.
static Geom *joined(Geom *parts[3], int type_if_empty, int srid) {
    Bag bag = { .srid = srid };
    for (int i = 0; i < 3; i++) {
        if (parts[i] && !is_empty(parts[i])) bag_add(&bag, parts[i]);
        else geom_free(parts[i]);
    }
    if (bag.count == 1) {
        Geom *only = bag.items[0];
        bag.count = 0;
        bag_drop(&bag);
        only->srid = srid;
        return only;
    }
    return bag.count ? bag_close_as(&bag, COLLECTION) : bag_close(&bag, type_if_empty);
}

/// Lines, or the only one.
static Geom *unpacked(Geom *lines) {
    Bag bag = { 0 };
    for (uint32_t i = 0; i < lines->parts; i++) bag_add(&bag, geom_clone(lines->children[i]));
    geom_free(lines);
    return bag_close(&bag, MULTILINE);
}

static Geom *polygons_from_lines(H h, const Geom *g) {
    if (!is_finite(g)) return joined((Geom *[]){ unpacked(as_lines(g)), NULL, NULL }, g->type, g->srid);
    Geom *lines = GEOSNode_r(h, g), *area = NULL;
    if (!lines) return NULL;
    Bag dots = { 0 };
    add_lost_points(&dots, g, lines);
    while (lines->parts) {
        Geom *more = GEOSBuildArea_r(h, lines);
        if (!more) goto failed;
        if (is_empty(more)) { geom_free(more); break; }
        // An area takes at least three lines away, so this ends.
        uint32_t before = lines->parts;
        lines = without_border(lines, more);
        Geom *both = area ? overlay(h, area, more, EITHER, 0) : geom_clone(more);
        geom_free(area); geom_free(more);
        area = both;
        if (!area) goto failed;
        if (lines->parts == before) break;
    }
    return joined((Geom *[]){ area, unpacked(lines), bag_close(&dots, MULTIPOINT) }, g->type, g->srid);
failed:
    bag_drop(&dots);
    geom_free(lines); geom_free(area);
    return NULL;
}

static Geom *lines_and_points(const Geom *g) {
    if (!is_collection(g)) {
        if (is_one_point(g->xy, g->count)) return point_of(g, 0);
        // A ring that crosses itself is a line that does.
        Geom *line = geom_clone(g);
        line->type = LINE;
        return line;
    }
    Bag dots = { 0 }, lines = { 0 };
    for (uint32_t i = 0; i < g->parts; i++) {
        const Geom *line = g->children[i];
        if (is_one_point(line->xy, line->count)) bag_add(&dots, point_of(line, 0));
        else bag_add(&lines, geom_clone(line));
    }
    return joined((Geom *[]){ bag_close(&dots, MULTIPOINT), bag_close(&lines, MULTILINE), NULL }, g->type, g->srid);
}

// The second method.

/// Part of a line without repeats and places that are nowhere, closed if it is a ring. NULL if nothing is left.
static Geom *clean_line(const Geom *g, size_t start, size_t end, bool is_ring) {
    Geom *line = leaf_new(LINE, (uint32_t)(end - start + 1), g->has_z, g->has_m);
    uint32_t kept = 0;
    for (size_t i = start; i <= end; i++) {
        size_t from = i;
        if (i == end) {
            if (!is_ring || !kept) break;
            from = start;
            while (!isfinite(g->xy[2 * from]) || !isfinite(g->xy[2 * from + 1])) from++;
        }
        const double *p = g->xy + 2 * from;
        if (!isfinite(p[0]) || !isfinite(p[1])) continue;
        if (kept && p[0] == line->xy[2 * kept - 2] && p[1] == line->xy[2 * kept - 1]) continue;
        memcpy(line->xy + 2 * kept, p, 2 * sizeof(double));
        if (g->has_z) line->z[kept] = g->z[from];
        if (g->has_m) line->m[kept] = g->m[from];
        kept++;
    }
    if (!kept) { geom_free(line); return NULL; }
    line->count = kept;
    return line;
}

/// What a line comes to: a line, the point it all is if that is kept, or nothing.
static Geom *kept_line(Geom *line, bool keeps, int empty) {
    if (line && line->count >= 2) return line;
    Geom *result = line && keeps ? point_of(line, 0) : empty_new(empty);
    geom_free(line);
    return result;
}

static Geom *area_of(H h, const Geom *ring) {
    Answer answer = { 0 };
    uint64_t done = geos_area_in_ring((const Point *)ring->xy, ring->count, TO(&answer));
    if (done == 1) return with_heights(bag_close(&answer.areas, POLYGON), &ring, 1, true);
    bag_drop(&answer.areas);
    if (!done) trapped(h);
    else fail(h, "TopologyException: The sides of an area could not be found");
    return NULL;
}

/// All of a bag as one. Takes the bag.
static Geom *merged(H h, Bag *bag, int type_if_empty) {
    if (bag->count < 2) return bag_close(bag, type_if_empty);
    Geom *all = bag_close_as(bag, COLLECTION), *result = GEOSUnaryUnion_r(h, all);
    geom_free(all);
    return result;
}

static Geom *shell_without_holes(H h, const Geom *g, bool keeps) {
    if (is_valid(g)) return geom_clone(g);
    Geom *ring = clean_line(g, g->offsets[0], g->offsets[1], true);
    Geom *shell = ring && ring->count >= 4 ? area_of(h, ring) : empty_new(POLYGON);
    if (!shell || is_empty(shell)) {
        if (!shell || !keeps) { geom_free(ring); return shell; }
        geom_free(shell);
        return kept_line(ring, true, LINE);
    }
    geom_free(ring);
    Bag shells = { 0 }, holes = { 0 };
    // Where a ring crosses itself is rounded, which may part a hole from the shell it touches.
    const Box *box = &shape_of(shell)->box;
    double rounding = 4 * DBL_EPSILON * fmax(fmax(fabs(box->min_x), fabs(box->max_x)), fmax(fabs(box->min_y), fabs(box->max_y)));
    for (uint32_t i = 1; i < g->parts; i++) {
        ring = clean_line(g, g->offsets[i], g->offsets[i + 1], true);
        if (!ring) continue;
        Geom *hole = ring->count >= 4 ? area_of(h, ring) : empty_new(POLYGON);
        geom_free(ring);
        char meets = hole && !is_empty(hole) ? GEOSDistanceWithin_r(h, shell, hole, rounding) : 0;
        if (!hole || meets == 2) {
            geom_free(hole); geom_free(shell);
            bag_drop(&shells); bag_drop(&holes);
            return NULL;
        }
        // Holes far from the shell are shells themselves.
        if (is_empty(hole)) geom_free(hole);
        else bag_add(meets ? &holes : &shells, hole);
    }
    if (holes.count) {
        Geom *away = merged(h, &holes, POLYGON), *left = away ? overlay(h, shell, away, DIFFERENCE, 0) : NULL;
        geom_free(away); geom_free(shell);
        if (!left) { bag_drop(&shells); return NULL; }
        shell = left;
    }
    if (!shells.count) return shell;
    bag_add(&shells, shell);
    return merged(h, &shells, POLYGON);
}

static Geom *repaired(H h, const Geom *g, const GEOSMakeValidParams *params);

static Geom *from_shells(H h, const Geom *g, bool keeps) {
    switch (g->type) {
        case POINT: return is_finite(g) ? geom_clone(g) : empty_new(POINT);
        case LINE: return kept_line(clean_line(g, 0, g->count, false), keeps, LINE);
        case RING: return kept_line(clean_line(g, 0, g->count, true), keeps, LINE);
        case POLYGON: return shell_without_holes(h, g, keeps);
        default: break;
    }
    Bag bag = { .srid = g->srid };
    for (uint32_t i = 0; i < g->parts; i++) {
        Geom *part = g->type == COLLECTION ? repaired(h, g->children[i], &(GEOSMakeValidParams){ SHELLS_AND_HOLES, 0 }) : from_shells(h, g->children[i], keeps);
        if (!part) { bag_drop(&bag); return NULL; }
        if (g->type != COLLECTION && is_empty(part)) geom_free(part);
        else bag_add(&bag, part);
    }
    if (g->type == COLLECTION) return bag_close_as(&bag, COLLECTION);
    return g->type == MULTIPOLYGON ? merged(h, &bag, MULTIPOLYGON) : bag.count ? bag_close(&bag, g->type) : empty_new(g->type);
}

static Geom *repaired(H h, const Geom *g, const GEOSMakeValidParams *params) {
    if (is_empty(g) || is_valid(g)) return geom_clone(g);
    if (params->method == SHELLS_AND_HOLES) return from_shells(h, g, params->keeps_collapsed);
    switch (g->type) {
        case LINE: case RING: case MULTILINE: return lines_and_points(g);
        case POLYGON: case MULTIPOLYGON: return polygons_from_lines(h, g);
        case COLLECTION: break;
        default: fail(h, "UnsupportedOperationException: Points that are nowhere cannot be repaired"); return NULL;
    }
    Bag bag = { .srid = g->srid };
    for (uint32_t i = 0; i < g->parts; i++) {
        Geom *part = repaired(h, g->children[i], params);
        if (!part) { bag_drop(&bag); return NULL; }
        bag_add(&bag, part);
    }
    return bag_close_as(&bag, COLLECTION);
}

API GEOSMakeValidParams *GEOSMakeValidParams_create_r(H h) {
    (void)h;
    GEOSMakeValidParams *params = room(sizeof *params);
    *params = (GEOSMakeValidParams){ ALL_LINES, 0 };
    return params;
}
API void GEOSMakeValidParams_destroy_r(H h, GEOSMakeValidParams *params) { (void)h; free(params); }
API int GEOSMakeValidParams_setKeepCollapsed_r(H h, GEOSMakeValidParams *params, int keeps) {
    (void)h;
    params->keeps_collapsed = keeps;
    return 1;
}
API int GEOSMakeValidParams_setMethod_r(H h, GEOSMakeValidParams *params, int method) {
    if (method < 0 || method >= METHODS) { fail(h, "IllegalArgumentException: Invalid method for making geometries valid"); return 0; }
    params->method = method;
    return 1;
}
API Geom *GEOSMakeValidWithParams_r(H h, const Geom *g, const GEOSMakeValidParams *params) {
    NO_CURVES(h, g, NULL);
    Geom *result = repaired(h, g, params);
    if (result) result->srid = g->srid;
    return result;
}
API Geom *GEOSMakeValid_r(H h, const Geom *g) { NO_CURVES(h, g, NULL); return GEOSMakeValidWithParams_r(h, g, &(GEOSMakeValidParams){ ALL_LINES, 0 }); }
