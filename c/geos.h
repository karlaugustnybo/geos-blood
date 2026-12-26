// Geometry objects behind the C API of GEOS, and the calls into Blood, where the geometry itself is done.
#ifndef GEOS_BLOOD_H
#define GEOS_BLOOD_H

#include <math.h>
#include <fenv.h>
#include <float.h>
#include <stdarg.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define API __attribute__((visibility("default")))

enum { POINT, LINE, RING, POLYGON, MULTIPOINT, MULTILINE, MULTIPOLYGON, COLLECTION, ARCS, COMPOUND, CURVEPOLYGON, MULTICURVE, MULTISURFACE, SEQUENCE = -1 };

typedef struct { double min_x, min_y, max_x, max_y; } Box;
typedef struct { double x, y; } Point;

/// One kind of parts in flat arrays, laid out as area.blood says. Of lines, each is a "polygon" of one open ring.
typedef struct {
    const double *points; size_t point_count;
    const uint64_t *rings; size_t ring_offsets;
    const uint64_t *polygons; size_t polygon_offsets;
    const Box *boxes; size_t box_count;
    const uint64_t *items; size_t item_count;
} Layer;

/// All that an algorithm needs to know of a geometry, whatever its type: its points, lines and polygons apart,
/// without the empty ones. Made once for each geometry.
typedef struct Shape {
    Layer dots, lines, areas;
    Box box;
    bool finite;
    int dimension;        ///< Of the highest layer that has something, -1 if none has.
    _Atomic(void *) dots_index;
    _Atomic(void *) slabs; ///< Of the areas' edges, see locate.c.
} Shape;
/// 0 inside, 1 on the boundary, 2 outside, for a shape that has areas only and a point in its box.
uint64_t locate_in_areas(const Shape *shape, double x, double y);
void slabs_free(void *slabs);

typedef struct GEOSGeom_t Geom;
typedef Geom GEOSGeometry;
/// A sequence is a geometry that has no type yet, so that making a line of one copies nothing.
typedef Geom GEOSCoordSequence;

struct GEOSGeom_t {
    // What answers about boxes need comes first, to read few cache lines: a large array of geometries is not in the cache.
    Box box;
    atomic_int box_state; ///< 0 unknown, 1 finite, 2 with NaN or infinities.
    int32_t type;
    double *xy;
    uint32_t count;       ///< Points in xy, for a polygon those of all rings.
    uint32_t parts;       ///< Rings of a polygon, children of a collection.
    bool has_z, has_m;
    bool curved;          ///< Has arcs, or a type that may have them. Those are kept, read and written, and no more.
    bool is_view;         ///< A ring within its polygon, which owns the memory.
    int32_t srid;
    double *z, *m;
    double grid;
    void *user;
    Geom *rings;          ///< A polygon's own, in the same block.
    uint64_t *offsets;    ///< Where each ring starts in xy, and the end.
    Geom **children;
    uint64_t one[2];      ///< The offsets of the only element: 0 and the number of rings.
    uint64_t span[2];     ///< The offsets of the only sequence.
    _Atomic(Shape *) shape;
};

typedef void (*GEOSMessageHandler)(const char *, ...);
typedef void (*GEOSMessageHandler_r)(const char *, void *);

typedef struct GEOSPrepGeom_t { const Geom *geometry; } GEOSPreparedGeometry;

typedef struct GEOSContextHandle_HS {
    GEOSMessageHandler notice_old, error_old;
    GEOSMessageHandler_r notice, error;
    void *notice_data, *error_data;
    int (*interrupt)(void *);
    void *interrupt_data;
    int wkb_dims, wkb_order;
} Context, *GEOSContextHandle_t;
typedef GEOSContextHandle_t H;

// object.c
void fail(H h, const char *format, ...) __attribute__((format(printf, 2, 3)));
void notice(H h, const char *format, ...) __attribute__((format(printf, 2, 3)));
/// What an algorithm that may take long answered, or 0 if someone asked to stop meanwhile. `trapped` is then true once.
uint64_t unless_stopped(H h, uint64_t done);
/// Whether the last call into Blood stopped on an error, which is then reported.
bool trapped(H h);
void *room(size_t size);
Geom *sequence_new(uint32_t count, bool has_z, bool has_m);
Geom *leaf_new(int type, uint32_t count, bool has_z, bool has_m);
/// A polygon with room for its points; ring r has counts[r] of them.
Geom *polygon_new(uint32_t rings, const uint32_t *counts, bool has_z, bool has_m);
/// Takes the children, not the array.
Geom *collection_new(int type, Geom **children, uint32_t count);
/// An empty geometry of a type.
Geom *empty_new(int type);
Geom *geom_clone(const Geom *g);
void geom_free(Geom *g);
void geom_changed(Geom *g);
bool is_empty(const Geom *g);
int dimension(const Geom *g);
bool any_z(const Geom *g);
bool any_m(const Geom *g);
Box box_of(const Geom *g);
static inline bool is_finite(const Geom *g) {
    int state = atomic_load_explicit(&((Geom *)g)->box_state, memory_order_acquire);
    if (!state) { box_of(g); state = atomic_load_explicit(&((Geom *)g)->box_state, memory_order_acquire); }
    return state != 2;
}
/// How many points a geometry has, with those of its parts, and a copy of them. Answers where the copy ends.
size_t point_count(const Geom *g);
double *pour_points(const Geom *g, double *to);
const Shape *shape_of(const Geom *g);
/// The same, with a tree over the points if there are many.
const Shape *shape_with_dots(const Geom *g);
static inline bool is_collection_type(int type) { return type >= MULTIPOINT && type != ARCS; }
/// Whether a geometry has its parts as children.
static inline bool is_collection(const Geom *g) { return is_collection_type(g->type); }
static inline bool boxes_meet(Box a, Box b) {
    return a.min_x <= b.max_x && b.min_x <= a.max_x && a.min_y <= b.max_y && b.min_y <= a.max_y;
}

API int GEOSArea_r(H h, const Geom *g, double *answer);
API int GEOSLength_r(H h, const Geom *g, double *answer);
/// The area and length of a geometry with curves, which are false if they fail.
bool curved_area(H h, const Geom *g, double *area);
bool curved_length(H h, const Geom *g, double *length);
/// Always false, after it said that curves are not for algorithms.
bool refuse_curves(H h);
#define NO_CURVES(h, g, otherwise) do { if ((g) && (g)->curved && !refuse_curves(h)) return otherwise; } while (0)

/// Compiled code may divide before it knows whether it needs the quotient. NumPy would warn of that, so where it happens
/// the processor's notes of invalid operations are put back.
#define QUIETLY(...) do { fexcept_t noted; fegetexceptflag(&noted, FE_ALL_EXCEPT); __VA_ARGS__; fesetexceptflag(&noted, FE_ALL_EXCEPT); } while (0)

/// Geometries that an algorithm answers, one after another.
typedef struct { Geom **items; uint32_t count, room; int srid; bool failed; } Bag;
void bag_add(Bag *bag, Geom *g);
/// One geometry of everything in the bag: itself if alone, a Multi if all are of one kind, or else a collection.
Geom *bag_close(Bag *bag, int type_if_empty);
/// The same, but always of this collection type.
Geom *bag_close_as(Bag *bag, int type);
void bag_drop(Bag *bag);

/// Whether a geometry breaks no rule. Whoever asks in a call from outside answers for traps.
bool is_valid(const Geom *g);

// Slices as Blood takes them.
#define LAYER_TYPES const double *, size_t, const uint64_t *, size_t, const uint64_t *, size_t, const Box *, size_t, const uint64_t *, size_t
#define LAYER(l) (l).points, (l).point_count, (l).rings, (l).ring_offsets, (l).polygons, (l).polygon_offsets, \
    (l).boxes, (l).box_count, (l).items, (l).item_count
#define SHAPE_TYPES LAYER_TYPES, LAYER_TYPES, LAYER_TYPES, const Box *, size_t
#define SHAPE(s) LAYER((s)->dots), LAYER((s)->lines), LAYER((s)->areas), &(s)->box, 1

#endif
