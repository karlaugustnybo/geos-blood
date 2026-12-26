// What Blood answers through geos_give, and points seen before.
#ifndef GEOS_BLOOD_ANSWER_H
#define GEOS_BLOOD_ANSWER_H
#include "geos.h"

/// What Blood answers, as geometries. Its address is what the calls name `to`.
typedef struct { Bag areas, lines, dots; } Answer;
#define TO(answer) ((uint64_t)(uintptr_t)(answer))

/// Points seen before, for leaving out repeats.
typedef struct { Point *slots; bool *used; size_t mask; } Seen;

static inline Seen seen_new(size_t count) {
    size_t size = 16;
    while (size < 2 * count) size *= 2;
    Seen seen = { room(size * sizeof(Point)), calloc(size, 1), size - 1 };
    if (!seen.used) abort();
    return seen;
}
static inline void seen_drop(Seen *seen) { free(seen->slots); free(seen->used); }

/// Whether the point is new. It is no longer.
static inline bool seen_add(Seen *seen, Point p) {
    uint64_t x, y;
    double px = p.x + 0.0, py = p.y + 0.0;
    memcpy(&x, &px, 8); memcpy(&y, &py, 8);
    uint64_t mixed = x * 0x9e3779b97f4a7c15u ^ y * 0xc2b2ae3d27d4eb4fu;
    size_t at = ((mixed ^ mixed >> 29) * 0xbf58476d1ce4e5b9u >> 32) & seen->mask;
    for (; seen->used[at]; at = (at + 1) & seen->mask) if (seen->slots[at].x == p.x && seen->slots[at].y == p.y) return false;
    seen->used[at] = true;
    seen->slots[at] = p;
    return true;
}

#endif
