// Fewer points in lines and rings.
#include "geos.h"
#include <fenv.h>

uint64_t geos_simplify(const Point *points, size_t, const uint64_t *lines, size_t, const uint8_t *kinds, size_t, double tolerance, uint32_t is_together,
                       uint8_t *stays, size_t);
char GEOSisValid_r(H h, const Geom *g);
Geom *GEOSBuffer_r(H h, const Geom *g, double width, int quadsegs);

enum { IS_OPEN, IS_CLOSED, IS_RING };

typedef struct {
    H h;
    Point *points;
    uint64_t *lines;
    uint8_t *kinds, *stays;
    uint64_t count, room;
    /// The line whose turn it is.
    uint64_t at;
    bool is_together, failed;
} Work;

static void count_all(const Geom *g, uint64_t *lines, uint64_t *points) {
    if (is_collection(g)) { for (uint32_t i = 0; i < g->parts; i++) count_all(g->children[i], lines, points); return; }
    if (g->type == POINT) return;
    *lines += g->type == POLYGON ? g->parts : 1;
    *points += g->count;
}

static void add_line(Work *work, const double *xy, uint32_t count, bool is_ring) {
    uint64_t start = work->lines[work->count];
    const Point *points = (const Point *)xy;
    if (count) memcpy(work->points + start, xy, count * sizeof(Point));
    bool is_closed = count && points[0].x == points[count - 1].x && points[0].y == points[count - 1].y;
    work->kinds[work->count++] = is_ring ? IS_RING : is_closed ? IS_CLOSED : IS_OPEN;
    work->lines[work->count] = start + count;
}

static void add_all(Work *work, const Geom *g) {
    if (is_collection(g)) { for (uint32_t i = 0; i < g->parts; i++) add_all(work, g->children[i]); return; }
    if (g->type == POINT) return;
    if (g->type != POLYGON) { add_line(work, g->xy, g->count, g->type == RING); return; }
    for (uint32_t r = 0; r < g->parts; r++) add_line(work, g->xy + 2 * g->offsets[r], (uint32_t)(g->offsets[r + 1] - g->offsets[r]), true);
}

/// Points of the next line that stay, with the one that closes it.
static uint32_t left_of(const Work *work, uint64_t line) {
    uint32_t left = 0;
    uint64_t start = work->lines[line], end = work->lines[line + 1];
    for (uint64_t i = start; i < end; i++) left += work->stays[i];
    return left + (left && !work->stays[start]);
}

/// Copy the points of a line that stay to `into[at...]`.
static void copy_left(const Work *work, uint64_t line, const Geom *g, uint32_t from, Geom *into, uint32_t at) {
    uint64_t start = work->lines[line], count = work->lines[line + 1] - start;
    #define COPY(i) do { \
        ((Point *)into->xy)[at] = ((const Point *)g->xy)[from + (i)]; \
        if (into->has_z) into->z[at] = g->z[from + (i)]; \
        at++; \
    } while (0)
    bool lost_start = count && !work->stays[start];
    uint64_t first = 0, last = count;
    if (lost_start) {
        while (first < count && !work->stays[start + first]) first++;
        while (last > first && !work->stays[start + last - 1]) last--;
        if (first == last) return;
        if (work->is_together) COPY(last - 1);
    }
    for (uint64_t i = first; i < last; i++) if (work->stays[start + i]) COPY(i);
    if (lost_start && !work->is_together) COPY(first);
    #undef COPY
}

static Geom *shorter_polygon(Work *work, const Geom *g) {
    uint64_t line = work->at;
    work->at += g->parts;
    uint32_t *counts = room((g->parts + 1) * sizeof *counts), kept = 0;
    for (uint32_t r = 0; r < g->parts; r++) {
        uint32_t left = left_of(work, line + r);
        if (left < 4) left = 0;
        if (!r && !left) { free(counts); return empty_new(POLYGON); }
        if (left) counts[kept++] = left;
    }
    Geom *result = polygon_new(kept, counts, g->has_z, false);
    free(counts);
    for (uint32_t r = 0, to = 0; r < g->parts; r++) {
        if (left_of(work, line + r) < 4) continue;
        copy_left(work, line + r, g, (uint32_t)g->offsets[r], result, (uint32_t)result->offsets[to++]);
    }

    return result;
}

/// What a polygon or several cover, if shortening their rings made them invalid.
static Geom *made_valid(Work *work, Geom *g) {
    if (work->is_together || !g || is_empty(g)) return g;
    char valid = GEOSisValid_r(work->h, g);
    if (valid == 1) return g;
    Geom *area = valid == 0 ? GEOSBuffer_r(work->h, g, 0, 8) : NULL;
    geom_free(g);
    if (!area) work->failed = true;
    return area;
}

static Geom *shorter(Work *work, const Geom *g, bool is_in_multi) {
    if (g->type == POINT) return geom_clone(g);
    if (g->type == POLYGON) {
        if (!g->count) { work->at += g->parts; return empty_new(POLYGON); }
        Geom *polygon = shorter_polygon(work, g);
        return is_in_multi ? polygon : made_valid(work, polygon);
    }
    if (g->type == LINE || g->type == RING) {
        uint64_t line = work->at++;
        uint32_t left = left_of(work, line);
        int type = g->type == RING && left && left < 4 ? LINE : g->type;
        Geom *result = leaf_new(type, left, g->has_z, false);
        copy_left(work, line, g, 0, result, 0);
        return result;
    }
    Bag bag = { 0 };
    for (uint32_t i = 0; i < g->parts && !work->failed; i++) {
        Geom *part = shorter(work, g->children[i], g->type == MULTIPOLYGON);
        if (!part) break;
        if (is_empty(part) && !(work->is_together && is_collection(part))) geom_free(part); else bag_add(&bag, part);
    }
    if (work->failed) { bag_drop(&bag); return NULL; }
    if (g->type == COLLECTION) return bag_close_as(&bag, COLLECTION);
    Geom *result = bag_close(&bag, g->type);
    return g->type == MULTIPOLYGON ? made_valid(work, result) : result;
}

static void set_srid(Geom *g, int srid) {
    g->srid = srid;
    if (is_collection(g)) for (uint32_t i = 0; i < g->parts; i++) set_srid(g->children[i], srid);
}

static Geom *simplify(H h, const Geom *g, double tolerance, bool is_together) {
    if (!(tolerance >= 0)) {
        fail(h, "IllegalArgumentException: Tolerance must be non-negative");
        return NULL;
    }
    if (is_together && is_empty(g)) return geom_clone(g);
    if (is_together && !is_finite(g)) {
        fail(h, "IllegalArgumentException: Non-finite envelope bounds passed to index insert");
        return NULL;
    }
    uint64_t lines = 0, points = 0;
    count_all(g, &lines, &points);
    Work work = { .h = h, .is_together = is_together };
    work.points = room((points + 1) * sizeof(Point));
    work.lines = room((lines + 1) * sizeof(uint64_t));
    work.kinds = room(lines + 1);
    work.stays = calloc(points + 1, 1);
    if (!work.stays) abort();
    work.lines[0] = 0;
    add_all(&work, g);
    Geom *result = NULL;
    // The compiler may divide ahead of the check that there is something to divide by. NumPy warns of that flag.
    bool was_invalid = fetestexcept(FE_INVALID);
    if (geos_simplify(work.points, points, work.lines, lines + 1, work.kinds, lines, tolerance, is_together, work.stays, points) && !trapped(h))
        result = shorter(&work, g, false);
    if (!was_invalid) feclearexcept(FE_INVALID);
    if (result) set_srid(result, g->srid);
    free(work.points); free(work.lines); free(work.kinds); free(work.stays);
    return result;
}

API Geom *GEOSSimplify_r(H h, const Geom *g, double tolerance) { NO_CURVES(h, g, NULL); return simplify(h, g, tolerance, false); }
API Geom *GEOSTopologyPreserveSimplify_r(H h, const Geom *g, double tolerance) { NO_CURVES(h, g, NULL); return simplify(h, g, tolerance, true); }
