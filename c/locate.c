// Where a point is in polygons, for many points one after another. Edges are listed by slabs of height, so that only
// those near the level of a point are read, without branches. Whatever rounding could turn over is left to
// `geos_locate`, which is exact.
#include "geos.h"
#include <math.h>

uint64_t geos_locate(LAYER_TYPES, const Box *, size_t, double x, double y);

enum {
    EDGES_FEW = 24,         ///< So few are read faster than looked up.
    CROSSINGS_MAX = 64,     ///< With more edges at each level than this the tree is better.
    EDGES_MAX = 1 << 30,
};

struct Slabs {
    double min_y, scale;
    uint32_t count;
    uint32_t starts[];      ///< Of each slab in the edges that follow, and their end.
};

// What `Shape.slabs` holds before there are any, and if there never will be.
static char seen_once, not_wanted;

void slabs_free(void *slabs) { if (slabs != &seen_once && slabs != &not_wanted) free(slabs); }

/// Grows with y, so an edge is in the slab of every level that it reaches.
static inline uint32_t slab_of(const struct Slabs *slabs, double y) {
    double slab = (y - slabs->min_y) * slabs->scale;
    return slab < slabs->count ? (uint32_t)slab : slabs->count - 1;
}

/// The lists for these areas, in O(n), or NULL if they would be too long. They hold about two entries for each edge.
static struct Slabs *slabs_new(const Layer *areas, Box box) {
    const Point *points = (const Point *)areas->points;
    size_t edges = areas->point_count - (areas->ring_offsets - 1);
    double climbed = 0, height = box.max_y - box.min_y;
    for (size_t r = 0; r + 1 < areas->ring_offsets; r++) {
        for (uint64_t i = areas->rings[r]; i + 1 < areas->rings[r + 1]; i++) climbed += fabs(points[i + 1].y - points[i].y);
    }
    if (areas->point_count > EDGES_MAX || !(climbed <= height * CROSSINGS_MAX) || !(climbed < INFINITY)) return NULL;
    double count = climbed > 0 ? floor(edges * (height / climbed)) : 1;
    if (!(count >= 1)) count = 1;
    if (!isfinite(count / height)) return NULL;
    struct Slabs head = { box.min_y, count / height, (uint32_t)count };
    uint32_t *starts = calloc(head.count + 2, sizeof *starts);
    if (!starts) abort();
    // Counted one slab further on, so that filling the lists leaves the starts in place.
    for (size_t r = 0; r + 1 < areas->ring_offsets; r++) {
        for (uint64_t i = areas->rings[r]; i + 1 < areas->rings[r + 1]; i++) {
            uint32_t a = slab_of(&head, points[i].y), b = slab_of(&head, points[i + 1].y);
            for (uint32_t s = a < b ? a : b, last = a < b ? b : a; s <= last; s++) starts[s + 2 <= head.count ? s + 2 : 0]++;
        }
    }
    // The last slab's count is not needed for a start, and was kept in the first place.
    uint32_t in_last = starts[0];
    starts[0] = 0;
    for (uint32_t s = 2; s <= head.count; s++) starts[s] += starts[s - 1];
    size_t entries = (size_t)starts[head.count] + in_last;
    struct Slabs *slabs = room(sizeof *slabs + (head.count + 1 + entries) * sizeof(uint32_t));
    *slabs = head;
    uint32_t *listed = slabs->starts + head.count + 1;
    for (size_t r = 0; r + 1 < areas->ring_offsets; r++) {
        for (uint64_t i = areas->rings[r]; i + 1 < areas->rings[r + 1]; i++) {
            uint32_t a = slab_of(&head, points[i].y), b = slab_of(&head, points[i + 1].y);
            for (uint32_t s = a < b ? a : b, last = a < b ? b : a; s <= last; s++) listed[starts[s + 1]++] = (uint32_t)i;
        }
    }
    memcpy(slabs->starts, starts, (head.count + 1) * sizeof *starts);
    free(starts);
    return slabs;
}

/// What the edges read so far tell: whether an odd number crosses the ray from the point to the right, and whether the
/// point may be on one of them.
typedef struct { unsigned odd, doubt; } Crossed;

static inline Crossed cross(Crossed so_far, Point a, Point b, Point p) {
    // As in Shewchuk's orientation test; the last term is for products too small to round well.
    const double error = 3.3306690738754716e-16, tiny = 1e-290;
    unsigned a_above = a.y > p.y, b_above = b.y > p.y, straddles = a_above ^ b_above;
    double left = (a.x - p.x) * (b.y - p.y), right = (a.y - p.y) * (b.x - p.x), turn = left - right;
    unsigned is_sure = fabs(turn) > error * (fabs(left) + fabs(right)) + tiny;
    unsigned a_level = a.y == p.y, b_level = b.y == p.y;
    unsigned touches = (a_level & (a.x == p.x)) | (b_level & (b.x == p.x)) | (a_level & b_level & ((a.x < p.x) ^ (b.x < p.x)));
    so_far.odd ^= straddles & ((turn > 0) ^ a_above);
    so_far.doubt |= (straddles & !is_sure) | touches;
    return so_far;
}

/// 0 inside, 1 on the boundary, 2 outside. The shape has areas only, and the point is in its box.
uint64_t locate_in_areas(const Shape *constant, double x, double y) {
    Shape *shape = (Shape *)constant;
    const Layer *areas = &shape->areas;
    const Point *points = (const Point *)areas->points, p = { x, y };
    Crossed crossed = { 0, 0 };
    void *known = NULL;
    if (areas->point_count > EDGES_FEW) {
        known = atomic_load_explicit(&shape->slabs, memory_order_acquire);
        if (!known) {
            // Lists are worth making from the second point on.
            atomic_compare_exchange_strong(&shape->slabs, &known, &seen_once);
            known = NULL;
        } else if (known == &seen_once) {
            struct Slabs *made = slabs_new(areas, shape->box);
            void *wanted = made ? (void *)made : &not_wanted;
            if (atomic_compare_exchange_strong(&shape->slabs, &known, wanted)) known = wanted;
            else free(made);
        }
        if (known == &not_wanted) return geos_locate(LAYER(*areas), &shape->box, 1, x, y);
    }
    if (known) {
        const struct Slabs *slabs = known;
        uint32_t slab = slab_of(slabs, y);
        const uint32_t *listed = slabs->starts + slabs->count + 1;
        for (uint32_t i = slabs->starts[slab]; i < slabs->starts[slab + 1]; i++) {
            crossed = cross(crossed, points[listed[i]], points[listed[i] + 1], p);
        }
    } else {
        for (size_t r = 0; r + 1 < areas->ring_offsets; r++) {
            for (uint64_t i = areas->rings[r]; i + 1 < areas->rings[r + 1]; i++) crossed = cross(crossed, points[i], points[i + 1], p);
        }
    }
    if (crossed.doubt) return geos_locate(LAYER(*areas), &shape->box, 1, x, y);
    return crossed.odd ? 0 : 2;
}
