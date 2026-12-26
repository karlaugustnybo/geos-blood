// Heights for what an algorithm made in the plane, taken from the geometries it was made of. See NOTICE.
#include "geos.h"
#include "heights.h"
#include "overlay.h"

uint64_t geos_edges_at(LAYER_TYPES, const Box *, size_t, double x, double y, double reach, uint64_t *, size_t);

typedef struct { Point *places; double *heights; bool *used; size_t mask; double grid; } Table;

static size_t slot_of(const Table *table, Point p) {
    if (table->grid > 0) p = round_to(table->grid, p);
    uint64_t x, y;
    double px = p.x + 0.0, py = p.y + 0.0;
    memcpy(&x, &px, 8); memcpy(&y, &py, 8);
    uint64_t mixed = x * 0x9e3779b97f4a7c15u ^ y * 0xc2b2ae3d27d4eb4fu;
    size_t at = ((mixed ^ mixed >> 29) * 0xbf58476d1ce4e5b9u >> 32) & table->mask;
    while (table->used[at] && (table->places[at].x != p.x || table->places[at].y != p.y)) at = (at + 1) & table->mask;
    return at;
}

static void each_leaf(const Geom *g, void (*act)(const Geom *, void *), void *data) {
    if (!is_collection(g)) { act(g, data); return; }
    for (uint32_t i = 0; i < g->parts; i++) each_leaf(g->children[i], act, data);
}

static void count_points(const Geom *g, void *data) { *(size_t *)data += g->count; }

static void note_heights(const Geom *g, void *data) {
    Table *table = data;
    if (!g->has_z) return;
    for (uint32_t i = 0; i < g->count; i++) {
        if (isnan(g->z[i])) continue;
        Point p = { g->xy[2 * i], g->xy[2 * i + 1] };
        size_t at = slot_of(table, p);
        if (table->used[at]) continue;
        table->used[at] = true;
        table->places[at] = table->grid > 0 ? round_to(table->grid, p) : p;
        table->heights[at] = g->z[i];
    }
}

/// Mean heights in nine parts of the plane, for places that no source has a height at.
typedef struct { Box box; double sums[9], mean; size_t counts[9]; } Terrain;

static size_t part_of(double at, double min, double max) {
    double step = (max - min) / 3;
    return step > 0 ? (size_t)fmin(2, fmax(0, floor((at - min) / step))) : 0;
}
static size_t cell_of(const Terrain *t, double x, double y) {
    return part_of(x, t->box.min_x, t->box.max_x) + 3 * part_of(y, t->box.min_y, t->box.max_y);
}
static void add_terrain(const Geom *g, void *data) {
    Terrain *t = data;
    if (!g->has_z) return;
    for (uint32_t i = 0; i < g->count; i++) {
        if (isnan(g->z[i])) continue;
        size_t cell = cell_of(t, g->xy[2 * i], g->xy[2 * i + 1]);
        t->sums[cell] += g->z[i];
        t->counts[cell]++;
    }
}
static Terrain terrain_of(const Geom *const *sources, int count) {
    Terrain t = { .box = { INFINITY, INFINITY, -INFINITY, -INFINITY }, .mean = NAN };
    for (int i = 0; i < count; i++) {
        if (is_empty(sources[i])) continue;
        Box b = box_of(sources[i]);
        t.box = (Box){ fmin(t.box.min_x, b.min_x), fmin(t.box.min_y, b.min_y), fmax(t.box.max_x, b.max_x), fmax(t.box.max_y, b.max_y) };
    }
    for (int i = 0; i < count; i++) each_leaf(sources[i], add_terrain, &t);
    double sum = 0;
    int known = 0;
    for (int c = 0; c < 9; c++) if (t.counts[c]) { sum += t.sums[c] / (double)t.counts[c]; known++; }
    if (known) t.mean = sum / known;
    return t;
}

typedef struct {
    const Geom *const *sources;
    int count;
    Table table;
    Terrain terrain;
    double reach;
    bool interpolates;
} Heights;

static double table_height(const Heights *h, Point p) {
    size_t at = slot_of(&h->table, p);
    return h->table.used[at] ? h->table.heights[at] : NAN;
}

/// The mean of the heights that edges have where they pass the point.
static double edge_height(const Heights *h, Point p) {
    double sum = 0;
    int known = 0;
    for (int s = 0; s < h->count; s++) {
        if (!h->sources[s]->has_z) continue;
        const Shape *shape = shape_of(h->sources[s]);
        const Layer *layers[2] = { &shape->lines, &shape->areas };
        for (int l = 0; l < 2; l++) {
            if (!layers[l]->point_count) continue;
            uint64_t edges[16];
            uint64_t found = geos_edges_at(LAYER(*layers[l]), &shape->box, 1, p.x, p.y, h->reach, edges, 16);
            for (uint64_t e = 0; e + 1 < found; e++) {
                Point a = ((const Point *)layers[l]->points)[edges[e]], b = ((const Point *)layers[l]->points)[edges[e] + 1];
                double az = table_height(h, a), bz = table_height(h, b);
                if (isnan(az)) az = bz;
                if (isnan(bz)) bz = az;
                double dx = b.x - a.x, dy = b.y - a.y, square = dx * dx + dy * dy;
                if (isnan(az) || !(square > 0)) continue;
                sum += az + (bz - az) * fmin(1, hypot(p.x - a.x, p.y - a.y) / sqrt(square));
                known++;
            }
        }
    }
    return known ? sum / known : NAN;
}

static double height_at(const Heights *h, Point p) {
    double z = table_height(h, p);
    if (!isnan(z) || !h->interpolates) return z;
    z = edge_height(h, p);
    if (!isnan(z)) return z;
    size_t cell = cell_of(&h->terrain, p.x, p.y);
    return h->terrain.counts[cell] ? h->terrain.sums[cell] / (double)h->terrain.counts[cell] : h->terrain.mean;
}

static void raise(const Heights *h, Geom **place) {
    Geom *g = *place;
    if (is_collection(g)) {
        for (uint32_t i = 0; i < g->parts; i++) raise(h, &g->children[i]);
        g->has_z = true;
        return;
    }
    Geom *raised;
    if (g->type == POLYGON) {
        uint32_t *counts = room((g->parts + 1) * sizeof *counts);
        for (uint32_t r = 0; r < g->parts; r++) counts[r] = (uint32_t)(g->offsets[r + 1] - g->offsets[r]);
        raised = polygon_new(g->parts, counts, true, false);
        free(counts);
    } else raised = leaf_new(g->type, g->count, true, false);
    memcpy(raised->xy, g->xy, g->count * sizeof(Point));
    for (uint32_t i = 0; i < g->count; i++) raised->z[i] = height_at(h, (Point){ g->xy[2 * i], g->xy[2 * i + 1] });
    raised->srid = g->srid;
    geom_free(g);
    *place = raised;
}

static Geom *give_heights(double grid, Geom *result, const Geom *const *sources, int count, bool interpolates) {
    if (!result) return NULL;
    bool any = false;
    size_t points = 0;
    for (int i = 0; i < count; i++) {
        any |= sources[i]->has_z;
        each_leaf(sources[i], count_points, &points);
    }
    if (!any || result->has_z) return result;
    size_t size = 16;
    while (size < 2 * points) size *= 2;
    Heights h = { sources, count, { room(size * sizeof(Point)), room(size * 8), calloc(size, 1), size - 1, grid }, { .mean = NAN }, 0, interpolates };
    if (!h.table.used) abort();
    for (int i = 0; i < count; i++) each_leaf(sources[i], note_heights, &h.table);
    if (interpolates) {
        h.terrain = terrain_of(sources, count);
        Box b = h.terrain.box;
        // Where edges cross is known to within rounding, or to within the distance that places were moved.
        h.reach = 1e-12 * fmax(fmax(fabs(b.min_x), fabs(b.max_x)), fmax(fabs(b.min_y), fabs(b.max_y)));
        if (grid > 0) h.reach += 0.75 * grid;
    }
    raise(&h, &result);
    free(h.table.places); free(h.table.heights); free(h.table.used);
    return result;
}

Geom *with_heights(Geom *result, const Geom *const *sources, int count, bool interpolates) {
    return give_heights(0, result, sources, count, interpolates);
}
Geom *with_heights_on(double grid, Geom *result, const Geom *const *sources, int count) {
    return give_heights(grid, result, sources, count, true);
}
