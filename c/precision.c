// Rounding to a grid.
#include "geos.h"
#include "heights.h"
#include "overlay.h"

static double half_up(double v) {
    double low = floor(v);
    return v - low >= 0.5 ? low + 1 : low + 0.0;
}
static double round_one(double grid, double v) {
    if (grid > 1) return half_up(v / grid) * grid;
    double scale = 1 / grid;
    return half_up(v * scale) / scale;
}
Point round_to(double grid, Point p) { return (Point){ round_one(grid, p.x), round_one(grid, p.y) }; }

double step_for(double grid, const Geom *g) { return grid > 0 ? grid : grid < 0 ? 1 : g->grid; }

void set_grid(Geom *g, double grid) {
    if (!g || g->grid == grid) return;
    g->grid = grid;
    if (g->type >= MULTIPOINT) for (uint32_t i = 0; i < g->parts; i++) set_grid(g->children[i], grid);
}

static void round_all(Geom *g, double grid) {
    if (g->type >= MULTIPOINT) { for (uint32_t i = 0; i < g->parts; i++) round_all(g->children[i], grid); return; }
    Point *points = (Point *)g->xy;
    for (uint32_t i = 0; i < g->count; i++) if (isfinite(points[i].x) && isfinite(points[i].y)) points[i] = round_to(grid, points[i]);
}

Geom *on_grid_of(const Geom *source, Geom *g) {
    if (!g || !(source->grid > 0)) return g;
    round_all(g, source->grid);
    set_grid(g, source->grid);
    return g;
}

static void add_lines(Bag *bag, const Geom *g) {
    if (g->type >= MULTIPOINT) { for (uint32_t i = 0; i < g->parts; i++) add_lines(bag, g->children[i]); return; }
    if (g->type == POINT || !g->count) return;
    uint32_t rings = g->type == POLYGON ? g->parts : 1;
    for (uint32_t r = 0; r < rings; r++) {
        uint32_t start = g->type == POLYGON ? (uint32_t)g->offsets[r] : 0, end = g->type == POLYGON ? (uint32_t)g->offsets[r + 1] : g->count;
        Geom *line = leaf_new(LINE, end - start, false, false);
        memcpy(line->xy, g->xy + 2 * start, (end - start) * sizeof(Point));
        bag_add(bag, line);
    }
}
Geom *as_lines(const Geom *g) {
    Bag bag = { 0 };
    add_lines(&bag, g);
    return bag_close_as(&bag, MULTILINE);
}

enum { NO_TOPOLOGY = 1, KEEP_COLLAPSED = 2 };

/// A line without the repeats that rounding made. An empty one if it is all one point, or that point twice if kept.
static Geom *reduce_line(const Geom *g, double grid, bool keeps) {
    Geom *line = geom_clone(g);
    round_all(line, grid);
    Point *points = (Point *)line->xy;
    uint32_t kept = 0;
    for (uint32_t i = 0; i < line->count; i++) {
        if (kept && points[i].x == points[kept - 1].x && points[i].y == points[kept - 1].y) continue;
        points[kept] = points[i];
        if (line->has_z) line->z[kept] = line->z[i];
        if (line->has_m) line->m[kept] = line->m[i];
        kept++;
    }
    uint32_t least = g->type == RING ? 4 : 2;
    if (kept >= least) {
        line->count = kept;
        line->span[1] = kept;
        return line;
    }
    if (keeps) {
        Point p = points[0];
        geom_free(line);
        line = leaf_new(LINE, g->type == RING ? 3 : 2, false, false);
        for (uint32_t i = 0; i < line->count; i++) ((Point *)line->xy)[i] = p;
    } else {
        geom_free(line);
        line = empty_new(g->type);
        line->has_z = g->type == RING;
    }
    line->srid = g->srid;
    return line;
}

static Geom *reduce(H h, const Geom *g, double grid, bool keeps) {
    if (is_empty(g)) return geom_clone(g);
    if (g->type == POLYGON || g->type == MULTIPOLYGON) {
        Geom *own = geom_clone(g);
        set_grid(own, 0);
        Geom *areas = overlay(h, own, NULL, UNION, grid);
        geom_free(own);
        if (!areas || g->type == POLYGON || areas->type == MULTIPOLYGON) return areas;
        Bag bag = { .srid = g->srid };
        if (!is_empty(areas)) bag_add(&bag, areas); else geom_free(areas);
        return bag_close_as(&bag, MULTIPOLYGON);
    }
    if (g->type == LINE || g->type == RING) return reduce_line(g, grid, keeps);
    Geom *copy;
    if (g->type < MULTIPOINT) {
        copy = geom_clone(g);
        round_all(copy, grid);
        return copy;
    }
    Bag bag = { .srid = g->srid };
    for (uint32_t i = 0; i < g->parts; i++) {
        Geom *part = reduce(h, g->children[i], grid, keeps);
        if (!part) { bag_drop(&bag); return NULL; }
        if (is_empty(part)) geom_free(part); else bag_add(&bag, part);
    }
    return bag_close_as(&bag, g->type);
}

API Geom *GEOSGeom_setPrecision_r(H h, const Geom *g, double grid, int flags) {
    NO_CURVES(h, g, NULL);
    Geom *result;
    if (grid != 0 && !isnan(grid)) {
        if (grid < 0) grid = 1;
        if (flags & NO_TOPOLOGY) {
            result = geom_clone(g);
            round_all(result, grid);
        } else {
            result = reduce(h, g, grid, flags & KEEP_COLLAPSED);
        }
        if (!result) return NULL;
        set_grid(result, grid);
    } else {
        result = geom_clone(g);
        set_grid(result, 0);
    }
    result->srid = g->srid;
    return result;
}
