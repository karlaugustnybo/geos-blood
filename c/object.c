// Geometry objects: making, keeping and taking them apart. No geometry is computed here.
#include "geos.h"
#include <stdatomic.h>

const Box BOX_NONE = { INFINITY, INFINITY, -INFINITY, -INFINITY };

uint32_t blood_rt_last_trap_code(void);
const char *blood_rt_last_trap_msg(void);
size_t geos_index_items(const uint64_t *rings, size_t, const uint64_t *polygons, size_t);
size_t geos_tree_size(uint64_t count);
void geos_index_build(const double *, size_t, const uint64_t *, size_t, const uint64_t *, size_t, Box *, size_t, uint64_t *, size_t);
void geos_dots_index(const double *, size_t, Box *, size_t, uint64_t *, size_t);

// Contexts and messages.

static void report(GEOSMessageHandler_r handler, GEOSMessageHandler old, void *data, const char *format, va_list arguments) {
    if (!handler && !old) return;
    char text[1024];
    vsnprintf(text, sizeof text, format, arguments);
    if (handler) handler(text, data); else old("%s", text);
}

void fail(H h, const char *format, ...) {
    if (!h) return;
    va_list arguments;
    va_start(arguments, format);
    report(h->error, h->error_old, h->error_data, format, arguments);
    va_end(arguments);
}

void notice(H h, const char *format, ...) {
    if (!h) return;
    va_list arguments;
    va_start(arguments, format);
    report(h->notice, h->notice_old, h->notice_data, format, arguments);
    va_end(arguments);
}

void geos_rest(void);

// Interrupts. An algorithm that runs is not stopped: what it was asked for fails when it is done.

static atomic_bool is_interrupted;
static _Thread_local bool is_thread_interrupted;
static void (*_Atomic on_check)(void);

API void (*GEOS_interruptRegisterCallback(void (*callback)(void)))(void) { return atomic_exchange(&on_check, callback); }
API void GEOS_interruptRequest(void) { atomic_store(&is_interrupted, true); }
API void GEOS_interruptThread(void) { is_thread_interrupted = true; }
API void GEOS_interruptCancel(void) { atomic_store(&is_interrupted, false); }

static _Thread_local bool was_stopped;

uint64_t unless_stopped(H h, uint64_t done) {
    void (*callback)(void) = atomic_load_explicit(&on_check, memory_order_relaxed);
    if (callback) callback();
    bool stops = h && h->interrupt && h->interrupt(h->interrupt_data);
    if (is_thread_interrupted) { is_thread_interrupted = false; stops = true; }
    if (atomic_load_explicit(&is_interrupted, memory_order_relaxed) && atomic_exchange(&is_interrupted, false)) stops = true;
    if (!stops) return done;
    if (!trapped(h)) fail(h, "InterruptedException: Interrupted!");
    was_stopped = true;
    return 0;
}

bool trapped(H h) {
    if (was_stopped) { was_stopped = false; return true; }
    uint32_t code = blood_rt_last_trap_code();
    if (code == 0) return false;
    const char *message = blood_rt_last_trap_msg();
    fail(h, "AssertionFailedException: %s (trap %u)", message ? message : "", code);
    // The code stays until the next call into Blood, and not everything that asks for it has made one.
    geos_rest();
    return true;
}

API H GEOS_init_r(void) {
    H h = room(sizeof *h);
    memset(h, 0, sizeof *h);
    h->wkb_dims = 2;
    h->wkb_order = 1;
    return h;
}
API void GEOS_finish_r(H h) { free(h); }
API H initGEOS_r(GEOSMessageHandler notice_handler, GEOSMessageHandler error_handler) {
    H h = GEOS_init_r();
    h->notice_old = notice_handler;
    h->error_old = error_handler;
    return h;
}
API void finishGEOS_r(H h) { free(h); }
API GEOSMessageHandler GEOSContext_setNoticeHandler_r(H h, GEOSMessageHandler f) {
    GEOSMessageHandler old = h->notice_old;
    h->notice_old = f; h->notice = NULL;
    return old;
}
API GEOSMessageHandler GEOSContext_setErrorHandler_r(H h, GEOSMessageHandler f) {
    GEOSMessageHandler old = h->error_old;
    h->error_old = f; h->error = NULL;
    return old;
}
API GEOSMessageHandler_r GEOSContext_setNoticeMessageHandler_r(H h, GEOSMessageHandler_r f, void *data) {
    GEOSMessageHandler_r old = h->notice;
    h->notice = f; h->notice_data = data; h->notice_old = NULL;
    return old;
}
API GEOSMessageHandler_r GEOSContext_setErrorMessageHandler_r(H h, GEOSMessageHandler_r f, void *data) {
    GEOSMessageHandler_r old = h->error;
    h->error = f; h->error_data = data; h->error_old = NULL;
    return old;
}
typedef int (Interrupt)(void *);
API Interrupt *GEOSContext_setInterruptCallback_r(H h, Interrupt *f, void *data) {
    Interrupt *old = h->interrupt;
    h->interrupt = f; h->interrupt_data = data;
    return old;
}
API void GEOSFree_r(H h, void *buffer) { (void)h; free(buffer); }
API const char *GEOSversion(void) { return "3.14.1-CAPI-1.20.5"; }

// Memory. Running out of it ends the program: nothing here could go on without.

void *room(size_t size) {
    void *memory = malloc(size ? size : 1);
    if (!memory) { fputs("geos: out of memory\n", stderr); abort(); }
    return memory;
}

/// A header with `extra` bytes after it and then the coordinates. Those are not set.
static Geom *block_new(int type, uint32_t count, bool has_z, bool has_m, size_t extra) {
    size_t head = sizeof(Geom) + extra;
    Geom *g = room(head + (size_t)count * 8 * (2 + has_z + has_m));
    memset(g, 0, sizeof *g);
    g->type = type;
    g->count = count;
    g->has_z = has_z;
    g->has_m = has_m;
    g->xy = (double *)((char *)g + head);
    if (has_z) g->z = g->xy + 2 * (size_t)count;
    if (has_m) g->m = g->xy + (2 + has_z) * (size_t)count;
    g->span[1] = count;
    g->one[1] = 1;
    return g;
}

Geom *sequence_new(uint32_t count, bool has_z, bool has_m) { return block_new(SEQUENCE, count, has_z, has_m, 0); }
Geom *leaf_new(int type, uint32_t count, bool has_z, bool has_m) {
    Geom *g = block_new(type, count, has_z, has_m, 0);
    g->curved = type == ARCS;
    return g;
}

Geom *polygon_new(uint32_t rings, const uint32_t *counts, bool has_z, bool has_m) {
    uint32_t total = 0;
    for (uint32_t r = 0; r < rings; r++) total += counts[r];
    Geom *g = block_new(POLYGON, total, has_z, has_m, rings * sizeof(Geom) + (rings + 1) * sizeof(uint64_t));
    g->parts = rings;
    g->rings = (Geom *)(g + 1);
    g->offsets = (uint64_t *)(g->rings + rings);
    g->one[1] = rings;
    uint32_t at = 0;
    for (uint32_t r = 0; r < rings; r++) {
        Geom *ring = &g->rings[r];
        memset(ring, 0, sizeof *ring);
        ring->type = RING;
        ring->is_view = true;
        ring->count = counts[r];
        ring->has_z = has_z;
        ring->has_m = has_m;
        ring->xy = g->xy + 2 * (size_t)at;
        if (has_z) ring->z = g->z + at;
        if (has_m) ring->m = g->m + at;
        ring->span[1] = counts[r];
        ring->one[1] = 1;
        g->offsets[r] = at;
        at += counts[r];
    }
    g->offsets[rings] = at;
    return g;
}

Geom *collection_new(int type, Geom **children, uint32_t count) {
    Geom *shell = type == CURVEPOLYGON && !count ? empty_new(RING) : NULL;
    if (shell) { children = &shell; count = 1; }
    Geom *g = block_new(type, 0, false, false, count * sizeof(Geom *));
    g->parts = count;
    g->children = (Geom **)(g + 1);
    g->curved = type > COLLECTION;
    if (count) memcpy(g->children, children, count * sizeof(Geom *));
    for (uint32_t i = 0; i < count; i++) {
        g->curved |= children[i]->curved;
        g->has_z |= any_z(children[i]);
        g->has_m |= any_m(children[i]);
    }
    return g;
}

Geom *empty_new(int type) {
    if (is_collection_type(type)) return collection_new(type, NULL, 0);
    if (type == POLYGON) { uint32_t none = 0; return polygon_new(1, &none, false, false); }
    return leaf_new(type, 0, false, false);
}

static void copy_coordinates(Geom *to, const Geom *from) {
    memcpy(to->xy, from->xy, (size_t)from->count * 16);
    if (to->z) memcpy(to->z, from->z, (size_t)from->count * 8);
    if (to->m) memcpy(to->m, from->m, (size_t)from->count * 8);
}

Geom *geom_clone(const Geom *g) {
    Geom *copy;
    if (g->type == POLYGON) {
        uint32_t few[8], *counts = g->parts <= 8 ? few : room(g->parts * sizeof *counts);
        for (uint32_t r = 0; r < g->parts; r++) counts[r] = g->rings[r].count;
        copy = polygon_new(g->parts, counts, g->has_z, g->has_m);
        if (counts != few) free(counts);
        copy_coordinates(copy, g);
        for (uint32_t r = 0; r < g->parts; r++) { copy->rings[r].srid = g->rings[r].srid; copy->rings[r].user = g->rings[r].user; }
    } else if (is_collection(g)) {
        copy = collection_new(g->type, g->children, g->parts);
        for (uint32_t i = 0; i < g->parts; i++) copy->children[i] = geom_clone(g->children[i]);
    } else {
        copy = leaf_new(g->type, g->count, g->has_z, g->has_m);
        copy_coordinates(copy, g);
    }
    copy->srid = g->srid;
    copy->grid = g->grid;
    copy->user = g->user;
    copy->has_z = g->has_z;
    copy->has_m = g->has_m;
    return copy;
}

static void shape_free(Shape *shape) {
    if (!shape) return;
    free(atomic_load(&shape->dots_index));
    free(shape);
}

void geom_changed(Geom *g) {
    shape_free(atomic_exchange(&g->shape, NULL));
    atomic_store(&g->box_state, 0);
    if (g->type == POLYGON) for (uint32_t r = 0; r < g->parts; r++) geom_changed(&g->rings[r]);
}

void geom_free(Geom *g) {
    if (!g || g->is_view) return;
    geom_changed(g);
    if (is_collection(g)) for (uint32_t i = 0; i < g->parts; i++) geom_free(g->children[i]);
    free(g);
}

// What is known of an object without looking at its coordinates.

bool is_empty(const Geom *g) {
    if (!is_collection(g)) return g->count == 0;
    for (uint32_t i = 0; i < g->parts; i++) if (!is_empty(g->children[i])) return false;
    return true;
}

bool any_z(const Geom *g) { return g->has_z; }
bool any_m(const Geom *g) { return g->has_m; }

bool refuse_curves(H h) { fail(h, "UnsupportedOperationException: Curved geometry types are not supported."); return false; }

/// -1 for a collection of nothing.
int dimension(const Geom *g) {
    switch (g->type) {
        case POINT: case MULTIPOINT: return 0;
        case LINE: case RING: case MULTILINE: case ARCS: case COMPOUND: case MULTICURVE: return 1;
        case POLYGON: case MULTIPOLYGON: case CURVEPOLYGON: case MULTISURFACE: return 2;
    }
    int most = -1;
    for (uint32_t i = 0; i < g->parts; i++) { int d = dimension(g->children[i]); if (d > most) most = d; }
    return most;
}

// Bounds.

static Box box_union(Box a, Box b) {
    return (Box){ a.min_x < b.min_x ? a.min_x : b.min_x, a.min_y < b.min_y ? a.min_y : b.min_y,
                  a.max_x > b.max_x ? a.max_x : b.max_x, a.max_y > b.max_y ? a.max_y : b.max_y };
}

/// NaN is left out, as a comparison with it is false.
static Box box_of_points(const double *xy, size_t count, bool *finite) {
    Box box = BOX_NONE;
    double zero = 0;
    for (size_t i = 0; i < count; i++) {
        double x = xy[2 * i], y = xy[2 * i + 1];
        box.min_x = x < box.min_x ? x : box.min_x;
        box.min_y = y < box.min_y ? y : box.min_y;
        box.max_x = x > box.max_x ? x : box.max_x;
        box.max_y = y > box.max_y ? y : box.max_y;
        // This stays 0 until something is NaN or infinite.
        zero += x * 0 + y * 0;
    }
    if (zero != 0) *finite = false;
    return box;
}

/// Add the places where the arc through three points goes farthest left, right, up and down.
static Box box_with_arc(Box box, const double *p) {
    double ax = p[2] - p[0], ay = p[3] - p[1], bx = p[4] - p[0], by = p[5] - p[1];
    double turn = ax * by - ay * bx, x, y;
    if (bx == 0 && by == 0) {
        // A whole circle, with the middle point across from the ends.
        x = p[0] + ax / 2; y = p[1] + ay / 2;
    } else {
        if (turn == 0) return box;
        double a = ax * ax + ay * ay, b = bx * bx + by * by;
        x = p[0] + (by * a - ay * b) / (2 * turn);
        y = p[1] + (ax * b - bx * a) / (2 * turn);
    }
    double radius = hypot(p[0] - x, p[1] - y);
    const double far[4][2] = { { x + radius, y }, { x, y + radius }, { x - radius, y }, { x, y - radius } };
    for (int i = 0; i < 4; i++) {
        // On the arc if it is on the same side of the chord as the middle point.
        double side = (far[i][0] - p[0]) * by - (far[i][1] - p[1]) * bx;
        if ((bx != 0 || by != 0) && !(turn > 0 ? side > 0 : side < 0)) continue;
        box = box_union(box, (Box){ far[i][0], far[i][1], far[i][0], far[i][1] });
    }
    return box;
}

Box box_of(const Geom *constant) {
    Geom *g = (Geom *)constant;
    if (atomic_load_explicit(&g->box_state, memory_order_acquire)) return g->box;
    bool finite = true;
    Box box = BOX_NONE;
    if (is_collection(g)) {
        for (uint32_t i = 0; i < g->parts; i++) {
            box = box_union(box, box_of(g->children[i]));
            finite &= is_finite(g->children[i]);
        }
    } else {
        box = box_of_points(g->xy, g->count, &finite);
        if (g->type == ARCS && finite) for (uint32_t i = 0; i + 2 < g->count; i += 2) box = box_with_arc(box, g->xy + 2 * (size_t)i);
    }
    // Two threads may both get here, and then they write the same.
    g->box = box;
    atomic_store_explicit(&g->box_state, finite ? 1 : 2, memory_order_release);
    return box;
}

bool is_finite(const Geom *g) { box_of(g); return atomic_load(&((Geom *)g)->box_state) != 2; }

// Shapes.

enum { INDEXED_EDGES_MIN = 65 };

typedef struct { size_t dots, lines, line_points, polygons, rings, ring_points; } Census;

/// Whether a line stays where it starts. Then it is a point to every algorithm.
static bool is_spot(const Geom *g) {
    if (g->type != LINE && g->type != RING) return g->type == POINT;
    for (uint32_t i = 1; i < g->count; i++) if (g->xy[2 * i] != g->xy[0] || g->xy[2 * i + 1] != g->xy[1]) return false;
    return true;
}

static void take_census(const Geom *g, Census *c) {
    if (is_collection(g)) { for (uint32_t i = 0; i < g->parts; i++) take_census(g->children[i], c); return; }
    if (g->count == 0) return;
    if (is_spot(g)) { c->dots++; return; }
    if (g->type != POLYGON) { c->lines++; c->line_points += g->count; return; }
    c->polygons++;
    c->ring_points += g->count;
    for (uint32_t r = 0; r < g->parts; r++) c->rings += g->rings[r].count > 0;
}

typedef struct { double *points; uint64_t *rings, *polygons; size_t point, ring, polygon; } Filler;

static void fill_ring(Filler *f, const Geom *g) {
    if (g->count == 0) return;
    memcpy(f->points + 2 * f->point, g->xy, (size_t)g->count * 16);
    f->point += g->count;
    f->rings[++f->ring] = f->point;
}

static void fill(const Geom *g, Filler *dots, Filler *lines, Filler *areas) {
    if (is_collection(g)) { for (uint32_t i = 0; i < g->parts; i++) fill(g->children[i], dots, lines, areas); return; }
    if (g->count == 0) return;
    if (is_spot(g)) {
        memcpy(dots->points + 2 * dots->point++, g->xy, 16);
    } else if (g->type != POLYGON) {
        fill_ring(lines, g);
        lines->polygons[lines->ring] = lines->ring;
    } else {
        for (uint32_t r = 0; r < g->parts; r++) fill_ring(areas, &g->rings[r]);
        areas->polygons[++areas->polygon] = areas->ring;
    }
}

static const uint64_t NO_OFFSETS[1] = { 0 };

static size_t index_bytes(size_t edges, size_t rings) {
    if (edges < INDEXED_EDGES_MIN) return 0;
    size_t items = edges / 8 + rings;
    return geos_tree_size(items) * sizeof(Box) + items * 8;
}

/// Index a layer in `memory`, which has the `index_bytes` for it, and answer the end of what was used.
static char *index_layer(Layer *layer, char *memory, size_t edges) {
    if (edges < INDEXED_EDGES_MIN) return memory;
    size_t items = geos_index_items(layer->rings, layer->ring_offsets, layer->polygons, layer->polygon_offsets);
    size_t boxes = geos_tree_size(items);
    Box *box = (Box *)memory;
    uint64_t *item = (uint64_t *)(box + boxes);
    geos_index_build(layer->points, layer->point_count, layer->rings, layer->ring_offsets, layer->polygons, layer->polygon_offsets,
                     box, boxes, item, items);
    layer->boxes = box; layer->box_count = boxes;
    layer->items = item; layer->item_count = items;
    return (char *)(item + items);
}

static Shape *shape_new(const Geom *g) {
    Census c = { 0 };
    take_census(g, &c);
    size_t line_edges = c.line_points - c.lines, ring_edges = c.ring_points - c.rings;
    // One geometry that is a single part without empty rings is in flat arrays already.
    bool is_flat = !is_collection(g) && (g->type != POLYGON || c.rings == g->parts);
    size_t bytes = sizeof(Shape) + index_bytes(line_edges, c.lines) + index_bytes(ring_edges, c.rings);
    size_t flat = is_flat ? 0 : (c.dots + c.line_points + c.ring_points) * 16 + (2 * c.lines + c.rings + c.polygons + 4) * 8;
    Shape *shape = room(bytes + flat);
    memset(shape, 0, sizeof *shape);
    char *memory = (char *)(shape + 1);
    shape->box = box_of(g);
    shape->finite = is_finite(g);
    shape->dimension = c.polygons ? 2 : c.lines ? 1 : c.dots ? 0 : -1;
    Layer none = { .rings = NO_OFFSETS, .ring_offsets = 1, .polygons = NO_OFFSETS, .polygon_offsets = 1 };
    shape->dots = shape->lines = shape->areas = none;
    if (is_flat && g->count) {
        Layer *layer = c.dots ? &shape->dots : g->type == POLYGON ? &shape->areas : &shape->lines;
        layer->points = g->xy;
        layer->point_count = c.dots ? 1 : g->count;
        if (!c.dots) {
            layer->rings = g->type == POLYGON ? g->offsets : g->span;
            layer->ring_offsets = g->one[1] + 1;
            layer->polygons = g->one;
            layer->polygon_offsets = 2;
        }
    } else if (!is_flat) {
        Filler dots = { 0 }, lines = { 0 }, areas = { 0 };
        dots.points = (double *)memory;
        lines.points = dots.points + 2 * c.dots;
        areas.points = lines.points + 2 * c.line_points;
        lines.rings = (uint64_t *)(areas.points + 2 * c.ring_points);
        lines.polygons = lines.rings + c.lines + 1;
        areas.rings = lines.polygons + c.lines + 1;
        areas.polygons = areas.rings + c.rings + 1;
        memory = (char *)(areas.polygons + c.polygons + 1);
        lines.rings[0] = lines.polygons[0] = areas.rings[0] = areas.polygons[0] = 0;
        fill(g, &dots, &lines, &areas);
        shape->dots.points = dots.points;
        shape->dots.point_count = c.dots;
        shape->lines = (Layer){ lines.points, c.line_points, lines.rings, c.lines + 1, lines.polygons, c.lines + 1, NULL, 0, NULL, 0 };
        shape->areas = (Layer){ areas.points, c.ring_points, areas.rings, c.rings + 1, areas.polygons, c.polygons + 1, NULL, 0, NULL, 0 };
    }
    if (shape->finite) {
        memory = index_layer(&shape->lines, memory, line_edges);
        index_layer(&shape->areas, memory, ring_edges);
    }
    return shape;
}

const Shape *shape_of(const Geom *constant) {
    Geom *g = (Geom *)constant;
    Shape *shape = atomic_load_explicit(&g->shape, memory_order_acquire);
    if (shape) return shape;
    Shape *made = shape_new(g);
    if (atomic_compare_exchange_strong(&g->shape, &shape, made)) return made;
    // Another thread was first.
    shape_free(made);
    return shape;
}

const Shape *shape_with_dots(const Geom *g) {
    static _Thread_local Shape local[2];
    static _Thread_local int turn;
    Shape *shape = (Shape *)shape_of(g);
    size_t count = shape->dots.point_count;
    if (count < INDEXED_EDGES_MIN || !shape->finite) return shape;
    size_t boxes = geos_tree_size(count);
    void *index = atomic_load_explicit(&shape->dots_index, memory_order_acquire);
    if (!index) {
        Box *made = room(boxes * sizeof(Box) + count * 8);
        geos_dots_index(shape->dots.points, count, made, boxes, (uint64_t *)(made + boxes), count);
        if (atomic_compare_exchange_strong(&shape->dots_index, &index, (void *)made)) index = made; else free(made);
    }
    // The shape itself may be read by others, so the view with the tree is this thread's own. Two at a time.
    Shape *view = &local[turn ^= 1];
    memcpy((void *)view, shape, sizeof *view);
    view->dots.boxes = index; view->dots.box_count = boxes;
    view->dots.items = (uint64_t *)((Box *)index + boxes); view->dots.item_count = count;
    return view;
}

// Bags.

void bag_add(Bag *bag, Geom *g) {
    if (!g) { bag->failed = true; return; }
    if (bag->count == bag->room) {
        bag->room = bag->room ? 2 * bag->room : 8;
        bag->items = realloc(bag->items, bag->room * sizeof(Geom *));
        if (!bag->items) abort();
    }
    bag->items[bag->count++] = g;
}

void bag_drop(Bag *bag) {
    for (uint32_t i = 0; i < bag->count; i++) geom_free(bag->items[i]);
    free(bag->items);
    *bag = (Bag){ 0 };
}

Geom *bag_close_as(Bag *bag, int type) {
    Geom *g = collection_new(type, bag->items, bag->count);
    g->srid = bag->srid;
    free(bag->items);
    *bag = (Bag){ 0 };
    return g;
}

Geom *bag_close(Bag *bag, int type_if_empty) {
    if (bag->failed) { bag_drop(bag); return NULL; }
    if (bag->count == 0) { Geom *g = empty_new(type_if_empty); g->srid = bag->srid; bag_drop(bag); return g; }
    if (bag->count == 1) { Geom *g = bag->items[0]; g->srid = bag->srid; free(bag->items); *bag = (Bag){ 0 }; return g; }
    int kind = -1;
    for (uint32_t i = 0; i < bag->count; i++) {
        int type = bag->items[i]->type;
        int own = type == POINT ? MULTIPOINT : type == LINE || type == RING ? MULTILINE : type == POLYGON ? MULTIPOLYGON : COLLECTION;
        kind = kind == -1 || kind == own ? own : COLLECTION;
    }
    return bag_close_as(bag, kind);
}
