// Questions about two geometries that have a yes or no, or the DE-9IM matrix, for an answer.
#include "geos.h"

uint64_t geos_relate(SHAPE_TYPES, SHAPE_TYPES, uint64_t any, uint64_t all, uint64_t end_rule);
uint64_t geos_areas_intersect(LAYER_TYPES, const Box *, size_t, LAYER_TYPES, const Box *, size_t);
uint64_t geos_areas_cover(LAYER_TYPES, const Box *, size_t, LAYER_TYPES, const Box *, size_t);
uint64_t geos_locate(LAYER_TYPES, const Box *, size_t, double x, double y);
uint64_t geos_part_at(SHAPE_TYPES, double x, double y);

// Cells of the matrix in reading order: interior, boundary and exterior of the first by those of the second.
enum { II, IB, IE, BI, BB, BE, EI, EB, EE };
enum { FAILED = 2 };
/// Never reached: more than any dimension. It ends no search.
#define N 3
/// Nine dimensions, -1 for empty, in one number.
#define CELL(d, i) ((uint64_t)((d) + 1) << (4 * (i)))
#define CELLS(a, b, c, d, e, f, g, h, i) \
    (CELL(a, 0) | CELL(b, 1) | CELL(c, 2) | CELL(d, 3) | CELL(e, 4) | CELL(f, 5) | CELL(g, 6) | CELL(h, 7) | CELL(i, 8))
#define NOWHERE CELLS(N, N, N, N, N, N, N, N, N)

static int cell(uint64_t matrix, int at) { return (int)((matrix >> (4 * at)) & 15) - 1; }
static bool has(uint64_t matrix, int at) { return cell(matrix, at) >= 0; }
static bool only_areas(const Shape *s) { return s->dots.point_count == 0 && s->lines.point_count == 0 && s->areas.point_count != 0; }
static bool box_has(Box box, double x, double y) { return x >= box.min_x && x <= box.max_x && y >= box.min_y && y <= box.max_y; }
static bool box_covers(Box a, Box b) { return a.min_x <= b.min_x && a.max_x >= b.max_x && a.min_y <= b.min_y && a.max_y >= b.max_y; }

/// How much of the matrix is needed: the search ends when a cell reaches its dimension in `any`, or when all
/// reach theirs in `all`.
static uint64_t matrix_by_rule(const Geom *a, const Geom *b, uint64_t any, uint64_t all, int end_rule) {
    const Shape *s = shape_with_dots(a), *t = shape_with_dots(b);
    return geos_relate(SHAPE(s), SHAPE(t), any, all, (uint64_t)end_rule);
}

/// Ends of lines are their boundary where an odd number of lines ends.
enum { ODD_ENDS = 1, ONE_END = 4 };
static uint64_t matrix_of(const Geom *a, const Geom *b, uint64_t any, uint64_t all) { return matrix_by_rule(a, b, any, all, ODD_ENDS); }

static char intersects(H h, const Geom *a, const Geom *b);

/// Add what is known of a geometry with coordinates that are not finite: single points, and lines between them.
static void add_known(const Geom *g, Bag *known) {
    if (is_collection(g)) { for (uint32_t i = 0; i < g->parts; i++) add_known(g->children[i], known); return; }
    if (is_finite(g)) { if (!is_empty(g)) bag_add(known, geom_clone(g)); return; }
    if (g->type == POLYGON) { for (uint32_t i = 0; i < g->parts; i++) add_known(&g->rings[i], known); return; }
    for (uint32_t start = 0, end; start < g->count; start = end + 1) {
        for (end = start; end < g->count && isfinite(g->xy[2 * end]) && isfinite(g->xy[2 * end + 1]);) end++;
        if (end == start) continue;
        Geom *run = leaf_new(end - start == 1 ? POINT : LINE, end - start, false, false);
        memcpy(run->xy, g->xy + 2 * (size_t)start, (size_t)(end - start) * 16);
        bag_add(known, run);
    }
}

/// What has coordinates that are not finite meets whatever its known parts meet. It is never known to cover
/// anything, or to be covered.
static char known_parts_meet(H h, const Geom *a, const Geom *b) {
    Bag of_a = { 0 }, of_b = { 0 };
    add_known(a, &of_a); add_known(b, &of_b);
    Geom *known_a = bag_close_as(&of_a, COLLECTION), *known_b = bag_close_as(&of_b, COLLECTION);
    char answer = intersects(h, known_a, known_b);
    geom_free(known_a); geom_free(known_b);
    return answer;
}

static char intersects(H h, const Geom *a, const Geom *b) {
    if (!boxes_meet(box_of(a), box_of(b))) return 0;
    if (!is_finite(a) || !is_finite(b)) return known_parts_meet(h, a, b);
    if (a->type == POINT) { const Geom *other = a; a = b; b = other; }
    if (b->type == POINT && a->type == POINT) return 1;
    const Shape *s = shape_of(a);
    bool answer;
    if (b->type == POINT) {
        if (only_areas(s)) answer = geos_locate(LAYER(s->areas), &s->box, 1, b->xy[0], b->xy[1]) != 2;
        else { s = shape_with_dots(a); answer = geos_part_at(SHAPE(s), b->xy[0], b->xy[1]) != 2; }
    } else {
        const Shape *t = shape_of(b);
        if (only_areas(s) && only_areas(t)) {
            answer = geos_areas_intersect(LAYER(s->areas), &s->box, 1, LAYER(t->areas), &t->box, 1);
        } else {
            uint64_t m = matrix_of(a, b, CELLS(0, 0, N, 0, 0, N, N, N, N), NOWHERE);
            answer = has(m, II) || has(m, IB) || has(m, BI) || has(m, BB);
        }
    }
    return trapped(h) ? FAILED : answer;
}

/// Whether nothing of b is outside of a; if `inside`, their interiors must meet too.
static char covers(H h, const Geom *a, const Geom *b, bool inside) {
    if (!box_covers(box_of(a), box_of(b)) || !is_finite(a) || !is_finite(b) || is_empty(a) || is_empty(b)) return 0;
    const Shape *s = shape_of(a);
    bool answer;
    if (b->type == POINT && only_areas(s)) {
        uint64_t part = geos_locate(LAYER(s->areas), &s->box, 1, b->xy[0], b->xy[1]);
        answer = part == 0 || (part == 1 && !inside);
    } else {
        const Shape *t = shape_of(b);
        if (s->dimension < t->dimension) return 0;
        if (only_areas(s) && only_areas(t)) {
            answer = geos_areas_cover(LAYER(s->areas), &s->box, 1, LAYER(t->areas), &t->box, 1);
        } else {
            uint64_t m = matrix_of(a, b, CELLS(N, N, N, N, N, N, 0, 0, N), NOWHERE);
            answer = !has(m, EI) && !has(m, EB) && (has(m, II) || (!inside && (has(m, IB) || has(m, BI) || has(m, BB))));
        }
    }
    return trapped(h) ? FAILED : answer;
}

static char contains_properly(H h, const Geom *a, const Geom *b) {
    if (!box_covers(box_of(a), box_of(b)) || !is_finite(a) || !is_finite(b) || is_empty(a) || is_empty(b)) return 0;
    uint64_t m = matrix_of(a, b, CELLS(N, N, N, 0, 0, N, 0, 0, N), NOWHERE);
    return trapped(h) ? FAILED : has(m, II) && !has(m, BI) && !has(m, BB) && !has(m, EI) && !has(m, EB);
}

static char touches(H h, const Geom *a, const Geom *b) {
    if (!boxes_meet(box_of(a), box_of(b)) || !is_finite(a) || !is_finite(b)) return 0;
    uint64_t m = matrix_of(a, b, CELLS(0, N, N, N, N, N, N, N, N), NOWHERE);
    return trapped(h) ? FAILED : !has(m, II) && (has(m, IB) || has(m, BI) || has(m, BB));
}

static char crosses(H h, const Geom *a, const Geom *b) {
    if (!boxes_meet(box_of(a), box_of(b))) return 0;
    if (!is_finite(a) || !is_finite(b)) return dimension(a) == dimension(b) ? 0 : known_parts_meet(h, a, b);
    int first = shape_of(a)->dimension, second = shape_of(b)->dimension;
    if (first == second && first != 1) return 0;
    uint64_t m;
    bool answer;
    if (first == second) {
        m = matrix_of(a, b, CELLS(1, N, N, N, N, N, N, N, N), NOWHERE);
        answer = cell(m, II) == 0;
    } else {
        int out = first < second ? IE : EI;
        m = matrix_of(a, b, NOWHERE, first < second ? CELLS(0, -1, 0, -1, -1, -1, -1, -1, -1) : CELLS(0, -1, -1, -1, -1, -1, 0, -1, -1));
        answer = has(m, II) && has(m, out);
    }
    return trapped(h) ? FAILED : answer;
}

static char overlaps(H h, const Geom *a, const Geom *b) {
    if (!boxes_meet(box_of(a), box_of(b)) || !is_finite(a) || !is_finite(b)) return 0;
    int first = shape_of(a)->dimension;
    if (first != shape_of(b)->dimension) return 0;
    int least = first == 1 ? 1 : 0;
    uint64_t m = matrix_of(a, b, NOWHERE, CELLS(least, -1, 0, -1, -1, -1, 0, -1, -1));
    return trapped(h) ? FAILED : cell(m, II) >= least && has(m, IE) && has(m, EI);
}

static bool same_box(Box a, Box b) { return a.min_x == b.min_x && a.min_y == b.min_y && a.max_x == b.max_x && a.max_y == b.max_y; }

static char equals(H h, const Geom *a, const Geom *b) {
    bool nothing = is_empty(a);
    if (nothing || is_empty(b)) return nothing && is_empty(b);
    if (!same_box(box_of(a), box_of(b)) || !is_finite(a) || !is_finite(b)) return 0;
    if (shape_of(a)->dimension != shape_of(b)->dimension) return 0;
    if (a->count == b->count && a->type == b->type && !is_collection(a) && (a->type != POLYGON || a->parts == 1) && b->parts <= 1
        && memcmp(a->xy, b->xy, (size_t)a->count * 16) == 0) return 1;
    uint64_t m = matrix_of(a, b, CELLS(N, N, 0, N, N, 0, 0, 0, N), NOWHERE);
    return trapped(h) ? FAILED : has(m, II) && !has(m, IE) && !has(m, BE) && !has(m, EI) && !has(m, EB);
}

static char *relate(H h, const Geom *a, const Geom *b, int end_rule) {
    if (!is_finite(a) || !is_finite(b)) { fail(h, "IllegalArgumentException: relate needs finite coordinates"); return NULL; }
    uint64_t m = matrix_by_rule(a, b, NOWHERE, NOWHERE, end_rule);
    if (trapped(h)) return NULL;
    char *text = room(10);
    for (int i = 0; i < 9; i++) text[i] = has(m, i) ? (char)('0' + cell(m, i)) : 'F';
    text[9] = 0;
    return text;
}

static bool cell_matches(char have, char want) {
    switch (want) {
        case '*': return true;
        case 'T': case 't': return have != 'F';
        case 'F': case 'f': return have == 'F';
        default: return have == want;
    }
}

static char matches(H h, const char *matrix, const char *pattern) {
    if (strlen(matrix) != 9 || strlen(pattern) != 9) {
        fail(h, "IllegalArgumentException: Should be length 9, is [%s] instead", strlen(matrix) != 9 ? matrix : pattern);
        return FAILED;
    }
    for (int i = 0; i < 9; i++) if (!cell_matches(matrix[i], pattern[i])) return 0;
    return 1;
}

static char relate_pattern(H h, const Geom *a, const Geom *b, const char *pattern) {
    if (strlen(pattern) != 9 || strspn(pattern, "*TtFf012") != 9) {
        fail(h, strlen(pattern) != 9 ? "IllegalArgumentException: Should be length 9, is [%s] instead"
                                     : "IllegalArgumentException: Unknown dimension symbol: %s", pattern);
        return FAILED;
    }
    if (!is_finite(a) || !is_finite(b)) { fail(h, "IllegalArgumentException: relate needs finite coordinates"); return FAILED; }
    uint64_t any = 0, all = 0;
    for (int i = 0; i < 9; i++) {
        char want = pattern[i];
        any |= CELL(want == 'F' || want == 'f' ? 0 : want == '0' ? 1 : want == '1' ? 2 : N, i);
        all |= CELL(want == '*' ? -1 : want == 'T' || want == 't' ? 0 : want == '2' ? 2 : N, i);
    }
    uint64_t m = matrix_of(a, b, any, all);
    if (trapped(h)) return FAILED;
    for (int i = 0; i < 9; i++) if (!cell_matches(has(m, i) ? (char)('0' + cell(m, i)) : 'F', pattern[i])) return 0;
    return 1;
}

API char GEOSDisjoint_r(H h, const Geom *a, const Geom *b) { NO_CURVES(h, a, 2); NO_CURVES(h, b, 2); char met = intersects(h, a, b); return met == FAILED ? FAILED : !met; }
API char GEOSIntersects_r(H h, const Geom *a, const Geom *b) { NO_CURVES(h, a, 2); NO_CURVES(h, b, 2); return intersects(h, a, b); }
API char GEOSTouches_r(H h, const Geom *a, const Geom *b) { NO_CURVES(h, a, 2); NO_CURVES(h, b, 2); return touches(h, a, b); }
API char GEOSCrosses_r(H h, const Geom *a, const Geom *b) { NO_CURVES(h, a, 2); NO_CURVES(h, b, 2); return crosses(h, a, b); }
API char GEOSOverlaps_r(H h, const Geom *a, const Geom *b) { NO_CURVES(h, a, 2); NO_CURVES(h, b, 2); return overlaps(h, a, b); }
API char GEOSContains_r(H h, const Geom *a, const Geom *b) { NO_CURVES(h, a, 2); NO_CURVES(h, b, 2); return covers(h, a, b, true); }
API char GEOSWithin_r(H h, const Geom *a, const Geom *b) { NO_CURVES(h, a, 2); NO_CURVES(h, b, 2); return covers(h, b, a, true); }
API char GEOSCovers_r(H h, const Geom *a, const Geom *b) { NO_CURVES(h, a, 2); NO_CURVES(h, b, 2); return covers(h, a, b, false); }
API char GEOSCoveredBy_r(H h, const Geom *a, const Geom *b) { NO_CURVES(h, a, 2); NO_CURVES(h, b, 2); return covers(h, b, a, false); }
API char GEOSEquals_r(H h, const Geom *a, const Geom *b) { NO_CURVES(h, a, 2); NO_CURVES(h, b, 2); return equals(h, a, b); }
API char *GEOSRelate_r(H h, const Geom *a, const Geom *b) { NO_CURVES(h, a, NULL); NO_CURVES(h, b, NULL); return relate(h, a, b, ODD_ENDS); }
API char *GEOSRelateBoundaryNodeRule_r(H h, const Geom *a, const Geom *b, int rule) {
    NO_CURVES(h, a, NULL); NO_CURVES(h, b, NULL);
    if (rule < ODD_ENDS || rule > ONE_END) { fail(h, "Invalid boundary node rule"); return NULL; }
    return relate(h, a, b, rule);
}
API char GEOSRelatePattern_r(H h, const Geom *a, const Geom *b, const char *pattern) { NO_CURVES(h, a, 2); NO_CURVES(h, b, 2); return relate_pattern(h, a, b, pattern); }
API char GEOSRelatePatternMatch_r(H h, const char *matrix, const char *pattern) { return matches(h, matrix, pattern); }

// Prepared geometries. Every geometry keeps its index, so there is nothing to prepare but that.

API GEOSPreparedGeometry *GEOSPrepare_r(H h, const Geom *g) {
    NO_CURVES(h, g, NULL);
    if (!g) return NULL;
    shape_with_dots(g);
    if (trapped(h)) return NULL;
    GEOSPreparedGeometry *prepared = room(sizeof *prepared);
    prepared->geometry = g;
    return prepared;
}
API void GEOSPreparedGeom_destroy_r(H h, const GEOSPreparedGeometry *p) { (void)h; free((void *)p); }
API char GEOSPreparedDisjoint_r(H h, const GEOSPreparedGeometry *p, const Geom *g) { NO_CURVES(h, g, 2); return GEOSDisjoint_r(h, p->geometry, g); }
API char GEOSPreparedIntersects_r(H h, const GEOSPreparedGeometry *p, const Geom *g) { NO_CURVES(h, g, 2); return intersects(h, p->geometry, g); }
API char GEOSPreparedTouches_r(H h, const GEOSPreparedGeometry *p, const Geom *g) { NO_CURVES(h, g, 2); return touches(h, p->geometry, g); }
API char GEOSPreparedCrosses_r(H h, const GEOSPreparedGeometry *p, const Geom *g) { NO_CURVES(h, g, 2); return crosses(h, p->geometry, g); }
API char GEOSPreparedOverlaps_r(H h, const GEOSPreparedGeometry *p, const Geom *g) { NO_CURVES(h, g, 2); return overlaps(h, p->geometry, g); }
API char GEOSPreparedContains_r(H h, const GEOSPreparedGeometry *p, const Geom *g) { NO_CURVES(h, g, 2); return covers(h, p->geometry, g, true); }
API char GEOSPreparedWithin_r(H h, const GEOSPreparedGeometry *p, const Geom *g) { NO_CURVES(h, g, 2); return covers(h, g, p->geometry, true); }
API char GEOSPreparedCovers_r(H h, const GEOSPreparedGeometry *p, const Geom *g) { NO_CURVES(h, g, 2); return covers(h, p->geometry, g, false); }
API char GEOSPreparedCoveredBy_r(H h, const GEOSPreparedGeometry *p, const Geom *g) { NO_CURVES(h, g, 2); return covers(h, g, p->geometry, false); }
API char GEOSPreparedContainsProperly_r(H h, const GEOSPreparedGeometry *p, const Geom *g) { NO_CURVES(h, g, 2); return contains_properly(h, p->geometry, g); }
API char *GEOSPreparedRelate_r(H h, const GEOSPreparedGeometry *p, const Geom *g) { NO_CURVES(h, g, NULL); return relate(h, p->geometry, g, ODD_ENDS); }
API char GEOSPreparedRelatePattern_r(H h, const GEOSPreparedGeometry *p, const Geom *g, const char *pattern) {
    NO_CURVES(h, g, 2);
    return relate_pattern(h, p->geometry, g, pattern);
}

/// The part of a geometry that a point is in: 0 interior, 1 boundary, 2 outside.
static uint64_t part_at(const Geom *g, double x, double y) {
    // This is false for NaN too.
    if (!box_has(box_of(g), x, y) || !is_finite(g)) return 2;
    const Shape *s = shape_with_dots(g);
    if (only_areas(s)) return geos_locate(LAYER(s->areas), &s->box, 1, x, y);
    return geos_part_at(SHAPE(s), x, y);
}
API char GEOSPreparedContainsXY_r(H h, const GEOSPreparedGeometry *p, double x, double y) {
    uint64_t part = part_at(p->geometry, x, y);
    return trapped(h) ? FAILED : part == 0;
}
API char GEOSPreparedIntersectsXY_r(H h, const GEOSPreparedGeometry *p, double x, double y) {
    uint64_t part = part_at(p->geometry, x, y);
    return trapped(h) ? FAILED : part != 2;
}
