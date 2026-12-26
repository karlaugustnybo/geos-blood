// Polygons from lines.
#include "geos.h"
#include "answer.h"
#include "heights.h"
#include "overlay.h"

uint64_t geos_polygonize(const Point *points, size_t, const uint64_t *lines, size_t, uint32_t rule, uint64_t *uses, size_t, uint64_t to);
Geom *GEOSUnaryUnion_r(H, const Geom *);

enum { ALL, APART, BUILD };
enum { IN_RING, IS_CUT, IS_DANGLE };

/// The lines and rings in geometries, as they are there.
typedef struct {
    const Geom **list;
    uint32_t count, size;
    size_t points;
} Lines;

static void lines_add(Lines *lines, const Geom *g) {
    if (is_collection(g)) { for (uint32_t i = 0; i < g->parts; i++) lines_add(lines, g->children[i]); return; }
    if (g->type == POLYGON) { for (uint32_t r = 0; r < g->parts; r++) lines_add(lines, &g->rings[r]); return; }
    if (g->type == POINT || !g->count) return;
    if (lines->count == lines->size) {
        lines->size = lines->size ? 2 * lines->size : 64;
        lines->list = realloc(lines->list, lines->size * sizeof *lines->list);
        if (!lines->list) abort();
    }
    lines->list[lines->count++] = g;
    lines->points += g->count;
}

static Geom *cuts_of(const Lines *lines, const uint64_t *uses) {
    Bag bag = { 0 };
    for (uint32_t i = 0; i < lines->count; i++) if (uses[i] == IS_CUT) bag_add(&bag, geom_clone(lines->list[i]));
    return bag_close_as(&bag, COLLECTION);
}

/// The lines that lead nowhere, in the order their uses count them.
static Geom *dangles_of(const Lines *lines, const uint64_t *uses) {
    const Geom **ordered = room((lines->count + 1) * sizeof *ordered);
    uint32_t count = 0;
    for (uint32_t i = 0; i < lines->count; i++) {
        if (uses[i] < IS_DANGLE) continue;
        ordered[uses[i] - IS_DANGLE] = lines->list[i];
        count++;
    }
    Bag bag = { 0 };
    for (uint32_t i = 0; i < count; i++) bag_add(&bag, geom_clone(ordered[i]));
    free(ordered);
    return bag_close_as(&bag, COLLECTION);
}

/// Heights from the input for a result, unless there is nothing to give them to.
static Geom *raised(Geom *result, const Geom *const *geoms, unsigned count) {
    return is_empty(result) ? result : with_heights(result, geoms, (int)count, false);
}

typedef struct { Geom **cuts, **dangles, **invalid; } Extras;

static Geom *polygonize(H h, const Geom *const *geoms, unsigned count, uint32_t rule, Extras extras) {
    for (unsigned i = 0; i < count; i++) NO_CURVES(h, geoms[i], NULL);
    Lines lines = { 0 };
    for (unsigned i = 0; i < count; i++) lines_add(&lines, geoms[i]);
    Point *points = room((lines.points + 1) * sizeof *points);
    uint64_t *offsets = room((lines.count + 1) * sizeof *offsets);
    uint64_t *uses = calloc(lines.count + 1, sizeof *uses);
    if (!uses) abort();
    offsets[0] = 0;
    for (uint32_t i = 0; i < lines.count; i++) {
        memcpy(points + offsets[i], lines.list[i]->xy, lines.list[i]->count * sizeof *points);
        offsets[i + 1] = offsets[i] + lines.list[i]->count;
    }
    Answer answer = { 0 };
    uint64_t done = unless_stopped(h, geos_polygonize(points, lines.points, offsets, lines.count + 1, rule, uses, lines.count, TO(&answer)));
    Geom *result = NULL;
    if (done && !trapped(h)) {
        bool is_plain = rule == ALL || !answer.areas.count;
        result = is_plain ? bag_close_as(&answer.areas, COLLECTION) : bag_close(&answer.areas, COLLECTION);
        if (done == 2 && !is_plain) {
            Geom *whole = GEOSUnaryUnion_r(h, result);
            geom_free(result);
            result = whole;
        }
        if (result) result = raised(result, geoms, count);
        if (result && count) set_grid(result, geoms[0]->grid);
    }
    if (result && extras.cuts) *extras.cuts = cuts_of(&lines, uses);
    if (result && extras.dangles) *extras.dangles = dangles_of(&lines, uses);
    if (result && extras.invalid) *extras.invalid = raised(bag_close_as(&answer.lines, COLLECTION), geoms, count);
    else bag_drop(&answer.lines);
    bag_drop(&answer.areas);
    free(points); free(offsets); free(uses); free(lines.list);
    return result;
}

API Geom *GEOSPolygonize_r(H h, const Geom *const geoms[], unsigned count) { return polygonize(h, geoms, count, ALL, (Extras){ 0 }); }
API Geom *GEOSPolygonize_valid_r(H h, const Geom *const geoms[], unsigned count) { return polygonize(h, geoms, count, APART, (Extras){ 0 }); }
API Geom *GEOSPolygonize_full_r(H h, const Geom *g, Geom **cuts, Geom **dangles, Geom **invalid) {
    return polygonize(h, &g, 1, ALL, (Extras){ cuts, dangles, invalid });
}
API Geom *GEOSPolygonizer_getCutEdges_r(H h, const Geom *const geoms[], unsigned count) {
    Geom *cuts = NULL;
    geom_free(polygonize(h, geoms, count, ALL, (Extras){ .cuts = &cuts }));
    return cuts;
}
API Geom *GEOSBuildArea_r(H h, const Geom *g) {
    Geom *result = polygonize(h, &g, 1, BUILD, (Extras){ 0 });
    if (result) result->srid = g->srid;
    return result;
}
