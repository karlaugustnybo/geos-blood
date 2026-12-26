// Comparing, turning and reordering what a geometry holds. Its points stay as they are, but for GEOSDensify.
#include "geos.h"

#define ILLEGAL "IllegalArgumentException: "

int geos_orientation(double ax, double ay, double bx, double by, double cx, double cy);

static Point point_at(const Geom *g, size_t i) { return (Point){ g->xy[2 * i], g->xy[2 * i + 1] }; }
static bool same_point(Point a, Point b) { return a.x == b.x && a.y == b.y; }
static int turn(Point a, Point b, Point c) { return geos_orientation(a.x, a.y, b.x, b.y, c.x, c.y); }

static void copy_point(Geom *to, size_t at, const Geom *from, size_t i) {
    to->xy[2 * at] = from->xy[2 * i];
    to->xy[2 * at + 1] = from->xy[2 * i + 1];
    if (to->z) to->z[at] = from->z ? from->z[i] : NAN;
    if (to->m) to->m[at] = from->m ? from->m[i] : NAN;
}

/// Do something to every sequence of coordinates: points, lines and rings.
static void each_sequence(Geom *g, void (*act)(Geom *)) {
    if (is_collection(g)) for (uint32_t i = 0; i < g->parts; i++) each_sequence(g->children[i], act);
    else if (g->type == POLYGON) for (uint32_t r = 0; r < g->parts; r++) act(&g->rings[r]);
    else act(g);
}

// Equality.

static bool same_kind(const Geom *a, const Geom *b) {
    return a->type == b->type && (is_collection(a) || a->type == POLYGON ? a->parts == b->parts : a->count == b->count);
}

static bool equals_exact(const Geom *a, const Geom *b, double tolerance) {
    if (a == b && tolerance >= 0 && is_finite(a)) return true;
    if (!same_kind(a, b)) return false;
    if (is_collection(a)) {
        for (uint32_t i = 0; i < a->parts; i++) if (!equals_exact(a->children[i], b->children[i], tolerance)) return false;
        return true;
    }
    if (a->type == POLYGON) for (uint32_t r = 0; r < a->parts; r++) if (a->rings[r].count != b->rings[r].count) return false;
    for (size_t i = 0; i < 2 * (size_t)a->count; i += 2) {
        double dx = a->xy[i] - b->xy[i], dy = a->xy[i + 1] - b->xy[i + 1];
        if (tolerance == 0 ? !(a->xy[i] == b->xy[i] && a->xy[i + 1] == b->xy[i + 1]) : !(sqrt(dx * dx + dy * dy) <= tolerance)) return false;
    }
    return true;
}
API char GEOSEqualsExact_r(H h, const Geom *a, const Geom *b, double tolerance) { (void)h; return equals_exact(a, b, tolerance); }

static bool same_numbers(const double *a, const double *b, size_t count) {
    for (size_t i = 0; i < count; i++) if (!(a[i] == b[i] || (a[i] != a[i] && b[i] != b[i]))) return false;
    return true;
}
static bool equals_identical(const Geom *a, const Geom *b) {
    if (a == b) return true;
    if (!same_kind(a, b) || a->has_z != b->has_z || a->has_m != b->has_m) return false;
    if (is_collection(a)) {
        for (uint32_t i = 0; i < a->parts; i++) if (!equals_identical(a->children[i], b->children[i])) return false;
        return true;
    }
    if (a->type == POLYGON) for (uint32_t r = 0; r < a->parts; r++) if (a->rings[r].count != b->rings[r].count) return false;
    return same_numbers(a->xy, b->xy, 2 * (size_t)a->count) && (!a->z || same_numbers(a->z, b->z, a->count))
        && (!a->m || same_numbers(a->m, b->m, a->count));
}
API char GEOSEqualsIdentical_r(H h, const Geom *a, const Geom *b) { (void)h; return equals_identical(a, b); }

// Order.

static int compare_points(Point a, Point b) { return a.x < b.x ? -1 : a.x > b.x ? 1 : a.y < b.y ? -1 : a.y > b.y ? 1 : 0; }
static int compare_counts(uint32_t a, uint32_t b) { return (a > b) - (a < b); }

static int compare_sequences(const Geom *a, const Geom *b) {
    // As in GEOS, a longer one is larger whatever its points are.
    if (a->count != b->count) return compare_counts(a->count, b->count);
    for (uint32_t i = 0; i < a->count; i++) {
        int order = compare_points(point_at(a, i), point_at(b, i));
        if (order) return order;
    }
    return 0;
}

static int compare(const Geom *a, const Geom *b) {
    //                       POINT LINE RING POLYGON MULTIPOINT MULTILINE MULTIPOLYGON COLLECTION
    static const int rank[] = { 0, 2, 3, 5, 1, 4, 6, 7 };
    if (a->type != b->type) return rank[a->type] < rank[b->type] ? -1 : 1;
    bool a_empty = is_empty(a), b_empty = is_empty(b);
    if (a_empty || b_empty) return b_empty - a_empty > 0 ? 1 : a_empty && b_empty ? 0 : -1;
    if (a->type < POLYGON) return compare_sequences(a, b);
    uint32_t common = a->parts < b->parts ? a->parts : b->parts;
    if (a->type == POLYGON) {
        int order = compare_sequences(&a->rings[0], &b->rings[0]);
        if (order) return order;
        if (a->parts != b->parts) return compare_counts(a->parts, b->parts);
        for (uint32_t r = 1; r < a->parts; r++) if ((order = compare_sequences(&a->rings[r], &b->rings[r]))) return order;
        return 0;
    }
    for (uint32_t i = 0; i < common; i++) { int order = compare(a->children[i], b->children[i]); if (order) return order; }
    return compare_counts(a->parts, b->parts);
}
static int last_first(const void *a, const void *b) { return -compare(*(Geom *const *)a, *(Geom *const *)b); }

// Direction.

/// Of a closed ring, by its highest point. A flat ring is not counterclockwise.
static bool is_ccw(const Geom *ring) {
    if (ring->count < 4) return false;
    size_t count = ring->count - 1;
    size_t high = 0;
    Point top = point_at(ring, 0), below = top;
    double y_before = top.y;
    for (size_t i = 1; i <= count; i++) {
        Point p = point_at(ring, i);
        if (p.y > y_before && p.y >= top.y) { top = p; high = i; below = point_at(ring, i - 1); }
        y_before = p.y;
    }
    if (high == 0) return false;
    size_t after = high;
    do after = (after + 1) % count; while (after != high && point_at(ring, after).y == top.y);
    Point down = point_at(ring, after), last = point_at(ring, after ? after - 1 : count - 1);
    if (!same_point(top, last)) return last.x < top.x;
    if (same_point(below, top) || same_point(down, top) || same_point(below, down)) return false;
    return turn(below, top, down) > 0;
}
API int GEOSCoordSeq_isCCW_r(H h, const Geom *s, char *answer) {
    if (s->count < 4) { fail(h, ILLEGAL "Ring has fewer than 4 points, so orientation cannot be determined"); return 0; }
    *answer = is_ccw(s);
    return 1;
}

static void reverse_numbers(double *values, size_t count) {
    for (size_t i = 0, k = count; i + 1 < k--; i++) { double kept = values[i]; values[i] = values[k]; values[k] = kept; }
}
static void reverse(Geom *s) {
    for (size_t i = 0, k = s->count; i + 1 < k--; i++) {
        Point *points = (Point *)s->xy, kept = points[i];
        points[i] = points[k];
        points[k] = kept;
    }
    if (s->z) reverse_numbers(s->z, s->count);
    if (s->m) reverse_numbers(s->m, s->count);
}
static void reverse_sections(Geom *g) {
    if (!is_collection(g)) return;
    for (uint32_t i = 0; i < g->parts; i++) reverse_sections(g->children[i]);
    if (g->type != COMPOUND) return;
    for (uint32_t i = 0, k = g->parts; i + 1 < k--; i++) { Geom *kept = g->children[i]; g->children[i] = g->children[k]; g->children[k] = kept; }
}
static void reverse_line(Geom *s) { if (s->type != POINT) reverse(s); }
API Geom *GEOSReverse_r(H h, const Geom *g) {
    (void)h;
    Geom *copy = geom_clone(g);
    each_sequence(copy, reverse_line);
    if (copy->curved) reverse_sections(copy);
    return copy;
}

static void orient(Geom *g, bool shells_clockwise) {
    if (is_collection(g)) for (uint32_t i = 0; i < g->parts; i++) orient(g->children[i], shells_clockwise);
    if (g->type != POLYGON) return;
    for (uint32_t r = 0; r < g->parts; r++) {
        bool wants_ccw = shells_clockwise == (r > 0);
        if (g->rings[r].count >= 4 && is_ccw(&g->rings[r]) != wants_ccw) reverse(&g->rings[r]);
    }
}
API int GEOSOrientPolygons_r(H h, Geom *g, int shells_clockwise) {
    (void)h;
    orient(g, shells_clockwise != 0);
    geom_changed(g);
    return 0;
}

// The normal form.

static void rotate_numbers(double *values, size_t width, size_t count, size_t first) {
    double few[128], *kept = first * width <= 128 ? few : room(first * width * 8);
    memcpy(kept, values, first * width * 8);
    memmove(values, values + first * width, (count - first) * width * 8);
    memcpy(values + (count - first) * width, kept, first * width * 8);
    if (kept != few) free(kept);
}
/// Start a closed ring at its smallest point.
static void rotate(Geom *s) {
    size_t count = s->count - 1, first = 0;
    for (size_t i = 1; i < count; i++) if (compare_points(point_at(s, i), point_at(s, first)) < 0) first = i;
    rotate_numbers(s->xy, 2, count, first);
    if (s->z) rotate_numbers(s->z, 1, count, first);
    if (s->m) rotate_numbers(s->m, 1, count, first);
    copy_point(s, count, s, 0);
}
static bool is_closed(const Geom *s) { return s->count && same_point(point_at(s, 0), point_at(s, s->count - 1)); }

static void normalize_line(Geom *s) {
    if (s->count < 2) return;
    if (is_closed(s)) {
        rotate(s);
        if (is_ccw(s)) reverse(s);
        return;
    }
    for (size_t i = 0, k = s->count - 1; i < k; i++, k--) {
        int order = compare_points(point_at(s, i), point_at(s, k));
        if (order > 0) reverse(s);
        if (order) return;
    }
}
static int rings_last_first(const void *a, const void *b) { return -compare_sequences(a, b); }

static void normalize_polygon(Geom *g) {
    for (uint32_t r = 0; r < g->parts; r++) {
        Geom *ring = &g->rings[r];
        if (ring->count < 2) continue;
        rotate(ring);
        if (ring->count >= 4 && is_ccw(ring) != (r > 0)) reverse(ring);
    }
    bool in_order = true;
    for (uint32_t r = 2; r < g->parts; r++) in_order &= rings_last_first(&g->rings[r - 1], &g->rings[r]) <= 0;
    if (in_order) return;
    // The rings are views into one block, so sort copies of the views and then lay the points out anew.
    Geom *old = geom_clone(g);
    qsort(old->rings + 1, old->parts - 1, sizeof(Geom), rings_last_first);
    uint32_t at = g->rings[0].count;
    for (uint32_t r = 1; r < g->parts; r++) {
        Geom *ring = &g->rings[r];
        const Geom *from = &old->rings[r];
        ring->count = from->count;
        ring->span[1] = from->count;
        ring->srid = from->srid;
        ring->user = from->user;
        ring->xy = g->xy + 2 * (size_t)at;
        if (g->z) ring->z = g->z + at;
        if (g->m) ring->m = g->m + at;
        g->offsets[r] = at;
        for (uint32_t i = 0; i < from->count; i++) copy_point(ring, i, from, i);
        at += from->count;
    }
    geom_free(old);
}

static void normalize(Geom *g) {
    if (g->type == POLYGON) { normalize_polygon(g); return; }
    if (!is_collection(g)) { if (g->type != POINT) normalize_line(g); return; }
    for (uint32_t i = 0; i < g->parts; i++) normalize(g->children[i]);
    qsort(g->children, g->parts, sizeof(Geom *), last_first);
}
API int GEOSNormalize_r(H h, Geom *g) {
    NO_CURVES(h, g, -1);
    normalize(g);
    geom_changed(g);
    return 0;
}

// Boundary.

static int by_place(const void *a, const void *b) { return compare_points(*(const Point *)a, *(const Point *)b); }

typedef struct { Point at; const Geom *line; uint32_t index, order; } End;
static int by_end(const void *a, const void *b) {
    int order = by_place(a, b);
    return order ? order : compare_counts(((const End *)a)->order, ((const End *)b)->order);
}

/// Points where a number of lines end that counts by rule: 1 odd, 2 any, 3 more than one, 4 exactly one.
static Geom *ends_of(const Geom *g, int rule) {
    uint32_t lines = is_collection(g) ? g->parts : 1, count = 0;
    End few[8], *ends = lines <= 4 ? few : room(2 * lines * sizeof *ends);
    for (uint32_t i = 0; i < lines; i++) {
        const Geom *line = is_collection(g) ? g->children[i] : g;
        if (!line->count) continue;
        ends[count] = (End){ point_at(line, 0), line, 0, count }; count++;
        ends[count] = (End){ point_at(line, line->count - 1), line, line->count - 1, count }; count++;
    }
    // The ends of one line come in its own order.
    if (is_collection(g) || (count && same_point(ends[0].at, ends[1].at))) qsort(ends, count, sizeof *ends, by_end);
    Bag bag = { 0 };
    for (uint32_t i = 0, next; i < count; i = next) {
        next = i + 1;
        while (next < count && same_point(ends[i].at, ends[next].at)) next++;
        uint32_t met = next - i;
        if (rule == 1 ? met % 2 == 0 : rule == 3 ? met < 2 : rule == 4 ? met != 1 : false) continue;
        Geom *point = leaf_new(POINT, 1, g->has_z, g->has_m);
        copy_point(point, 0, ends[i].line, ends[i].index);
        bag_add(&bag, point);
    }
    if (ends != few) free(ends);
    return bag_close_as(&bag, MULTIPOINT);
}

static Geom *line_of_ring(const Geom *ring) {
    Geom *line = leaf_new(LINE, ring->count, ring->has_z, ring->has_m);
    for (uint32_t i = 0; i < ring->count; i++) copy_point(line, i, ring, i);
    return line;
}
static void add_rings(Bag *bag, const Geom *polygon) {
    if (polygon->count) for (uint32_t r = 0; r < polygon->parts; r++) if (polygon->rings[r].count) bag_add(bag, line_of_ring(&polygon->rings[r]));
}
API Geom *GEOSBoundary_r(H h, const Geom *g) {
    NO_CURVES(h, g, NULL);
    Geom *made = NULL;
    Bag bag = { 0 };
    switch (g->type) {
        case POINT: case MULTIPOINT: made = empty_new(COLLECTION); break;
        case LINE: case RING: case MULTILINE: made = ends_of(g, 1); break;
        case POLYGON: add_rings(&bag, g); made = bag_close(&bag, MULTILINE); break;
        case MULTIPOLYGON:
            for (uint32_t i = 0; i < g->parts; i++) add_rings(&bag, g->children[i]);
            made = bag_close_as(&bag, MULTILINE);
            break;
        default: fail(h, ILLEGAL "Operation not supported by GeometryCollection"); return NULL;
    }
    made->srid = g->srid;
    return made;
}

// Fewer or more points.

typedef struct { Point *slots; size_t mask; bool *used; Bag bag; } Seen;

static size_t hash_of(Point p) {
    // Adding 0 makes one zero of the two.
    double values[2] = { p.x + 0.0, p.y + 0.0 };
    uint64_t bits[2];
    memcpy(bits, values, 16);
    uint64_t mixed = (bits[0] ^ (bits[1] * 0x9e3779b97f4a7c15u)) * 0xbf58476d1ce4e5b9u;
    return (size_t)(mixed ^ mixed >> 32);
}
static void see(Seen *seen, const Geom *g) {
    if (is_collection(g)) { for (uint32_t i = 0; i < g->parts; i++) see(seen, g->children[i]); return; }
    for (uint32_t i = 0; i < g->count; i++) {
        Point p = point_at(g, i);
        size_t at = hash_of(p) & seen->mask;
        while (seen->used[at] && !same_point(seen->slots[at], p)) at = (at + 1) & seen->mask;
        if (seen->used[at]) continue;
        seen->used[at] = true;
        seen->slots[at] = p;
        Geom *point = leaf_new(POINT, 1, g->has_z, false);
        copy_point(point, 0, g, i);
        bag_add(&seen->bag, point);
    }
}
static size_t points_in(const Geom *g) {
    if (!is_collection(g)) return g->count;
    size_t count = 0;
    for (uint32_t i = 0; i < g->parts; i++) count += points_in(g->children[i]);
    return count;
}
API Geom *GEOSGeom_extractUniquePoints_r(H h, const Geom *g) {
    (void)h;
    size_t size = 16, count = points_in(g);
    while (size < 2 * count) size *= 2;
    Seen seen = { .slots = room(size * sizeof(Point)), .mask = size - 1, .used = room(size) };
    memset(seen.used, 0, size);
    see(&seen, g);
    free(seen.slots);
    free(seen.used);
    seen.bag.srid = g->srid;
    return bag_close_as(&seen.bag, MULTIPOINT);
}

/// Make a geometry anew with each sequence changed by a function, which may fail. Empty parts are left out.
typedef Geom *(*Remake)(H h, const Geom *sequence, double value);
static Geom *remake(H h, const Geom *g, Remake f, double value) {
    Geom *made = NULL;
    if (is_collection(g)) {
        Bag bag = { 0 };
        for (uint32_t i = 0; i < g->parts && !bag.failed; i++) if (!is_empty(g->children[i])) bag_add(&bag, remake(h, g->children[i], f, value));
        if (bag.failed) { bag_drop(&bag); return NULL; }
        made = bag_close_as(&bag, g->type);
    } else if (g->type == POLYGON) {
        Geom *few[8], **rings = g->parts <= 8 ? few : room(g->parts * sizeof *rings);
        uint32_t few_counts[8], *counts = g->parts <= 8 ? few_counts : room(g->parts * sizeof *counts), done = 0;
        for (; done < g->parts; done++) {
            if (!(rings[done] = f(h, &g->rings[done], value))) break;
            counts[done] = rings[done]->count;
        }
        if (done == g->parts) {
            made = polygon_new(g->parts, counts, g->has_z, g->has_m);
            for (uint32_t r = 0; r < g->parts; r++) for (uint32_t i = 0; i < counts[r]; i++) copy_point(&made->rings[r], i, rings[r], i);
        }
        while (done--) geom_free(rings[done]);
        if (rings != few) { free(rings); free(counts); }
    } else {
        made = g->type == POINT || !g->count ? geom_clone(g) : f(h, g, value);
    }
    if (made) made->srid = g->srid;
    return made;
}

static double distance_between(Point a, Point b) { double dx = a.x - b.x, dy = a.y - b.y; return sqrt(dx * dx + dy * dy); }

static Geom *without_repeats(H h, const Geom *s, double tolerance) {
    Geom *few = leaf_new(s->type, s->count, s->has_z, s->has_m);
    uint32_t kept = 0, last = s->count - 1;
    if (!s->count) return few;
    copy_point(few, kept++, s, 0);
    for (uint32_t i = 1; i <= last; i++) {
        Point p = point_at(s, i), before = point_at(few, kept - 1);
        if (tolerance > 0 ? distance_between(p, before) <= tolerance : same_point(p, before)) continue;
        copy_point(few, kept++, s, i);
    }
    // The line still ends where it did.
    if (kept == 1) copy_point(few, kept++, s, last);
    if (!same_point(point_at(few, kept - 1), point_at(s, last))) copy_point(few, kept - 1, s, last);
    few->count = kept;
    few->span[1] = kept;
    if (s->type == RING && kept < 3) {
        fail(h, ILLEGAL "Invalid number of points in LinearRing found %u - must be 0 or >= 3", kept);
        geom_free(few);
        return NULL;
    }
    return few;
}
API Geom *GEOSRemoveRepeatedPoints_r(H h, const Geom *g, double tolerance) { NO_CURVES(h, g, NULL); return remake(h, g, without_repeats, tolerance); }

enum { PARTS_MAX = 1 << 30 };
static Geom *densified(H h, const Geom *s, double step) {
    double total = s->count > 0;
    for (uint32_t i = 1; i < s->count; i++) {
        Point a = point_at(s, i - 1), b = point_at(s, i);
        if (!same_point(a, b)) total += fmax(ceil(distance_between(a, b) / step), 1);
    }
    if (total == 1) { fail(h, ILLEGAL "point array must contain 0 or >1 elements\n"); return NULL; }
    if (!(total < PARTS_MAX)) { fail(h, ILLEGAL "Tolerance is too small for the length of the geometry"); return NULL; }
    Geom *more = leaf_new(s->type, (uint32_t)total, s->has_z, s->has_m);
    if (!s->count) return more;
    uint32_t at = 0;
    copy_point(more, at++, s, 0);
    for (uint32_t i = 1; i < s->count; i++) {
        Point a = point_at(s, i - 1), b = point_at(s, i);
        if (same_point(a, b)) continue;
        double length = distance_between(a, b), parts = fmax(ceil(length / step), 1), part = length / parts;
        for (uint32_t k = 1; k < parts; k++, at++) {
            double along = k * part / length;
            more->xy[2 * (size_t)at] = a.x + along * (b.x - a.x);
            more->xy[2 * (size_t)at + 1] = a.y + along * (b.y - a.y);
            if (s->z) more->z[at] = s->z[i - 1] + along * (s->z[i] - s->z[i - 1]);
            if (s->m) more->m[at] = s->m[i - 1] + along * (s->m[i] - s->m[i - 1]);
        }
        copy_point(more, at++, s, i);
    }
    return more;
}
API Geom *GEOSDensify_r(H h, const Geom *g, double step) {
    NO_CURVES(h, g, NULL);
    if (!(step > 0)) { fail(h, ILLEGAL "Tolerance must be positive"); return NULL; }
    if (!is_finite(g)) { fail(h, ILLEGAL "Coordinates must be finite"); return NULL; }
    return remake(h, g, densified, step);
}
