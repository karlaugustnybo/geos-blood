// What can be measured of curves without turning them into straight lines.
#include "geos.h"
#include <math.h>

/// The arc from `p` through `p + 2` to `p + 4`.
typedef struct { double radius, sweep, turn; } Arc;

static Arc arc_of(const double *p) {
    double ax = p[0] - p[2], ay = p[1] - p[3], bx = p[4] - p[2], by = p[5] - p[3];
    double a = hypot(ax, ay), b = hypot(bx, by);
    // A whole circle, with the middle point across from the ends.
    if (p[0] == p[4] && p[1] == p[5]) return (Arc){ a / 2, 2 * M_PI, 1 };
    double cross = bx * ay - by * ax, dot = ax * bx + ay * by;
    if (cross == 0) return (Arc){ 0 };
    // The angle seen from a point on a circle is half of the one seen from its centre.
    return (Arc){ a * b * hypot(p[4] - p[0], p[5] - p[1]) / (2 * fabs(cross)), 2 * atan2(fabs(cross), -dot), cross > 0 ? 1 : -1 };
}

static double part_length(const double *p) { return hypot(p[2] - p[0], p[3] - p[1]); }

static double length_of_arcs(const Geom *g) {
    double length = 0;
    for (uint32_t i = 0; i + 2 < g->count; i += 2) {
        const double *p = g->xy + 2 * (size_t)i;
        Arc arc = arc_of(p);
        length += arc.turn ? arc.radius * arc.sweep : part_length(p) + part_length(p + 2);
    }
    return length;
}

/// The area between an arc and its chord, positive where the arc turns left.
static double area_of_cap(const double *p) {
    Arc arc = arc_of(p);
    double sweep = arc.sweep, square = sweep * sweep;
    // The difference loses its digits when the angle is small.
    double wide = sweep < 0.01 ? sweep * square / 6 * (1 - square / 20 * (1 - square / 42)) : sweep - sin(sweep);
    return arc.turn * arc.radius * arc.radius / 2 * wide;
}

/// Twice the area is not halved until the end. Points are taken from `origin`, which keeps the numbers small.
static double signed_area(const Geom *curve, const double *origin) {
    double twice = 0;
    if (curve->type == COMPOUND) {
        for (uint32_t i = 0; i < curve->parts; i++) twice += signed_area(curve->children[i], origin);
        return twice;
    }
    uint32_t step = curve->type == ARCS ? 2 : 1;
    for (uint32_t i = 0; i + step < curve->count; i += step) {
        const double *p = curve->xy + 2 * (size_t)i, *q = p + 2 * step;
        twice += (p[0] - origin[0]) * (q[1] - origin[1]) - (q[0] - origin[0]) * (p[1] - origin[1]);
        if (step == 2) twice += 2 * area_of_cap(p);
    }
    return twice;
}

API char GEOSisClosed_r(H h, const Geom *g);

/// The area of a geometry with curves. False if a ring is open.
bool curved_area(H h, const Geom *g, double *area) {
    *area = 0;
    if (dimension(g) < 2 || is_empty(g)) return true;
    if (g->type == CURVEPOLYGON) {
        for (uint32_t i = 0; i < g->parts; i++) {
            const Geom *ring = g->children[i];
            if (is_empty(ring)) continue;
            if (GEOSisClosed_r(h, ring) != 1) { fail(h, "IllegalArgumentException: Argument is not closed"); return false; }
            const Geom *first = ring;
            while (first->type == COMPOUND) first = first->children[0];
            double part = fabs(signed_area(ring, first->xy)) / 2;
            *area += i ? -part : part;
        }
        return true;
    }
    for (uint32_t i = 0; i < g->parts; i++) {
        double part = 0;
        if (g->children[i]->curved ? !curved_area(h, g->children[i], &part) : !GEOSArea_r(h, g->children[i], &part)) return false;
        *area += part;
    }
    return true;
}

bool curved_length(H h, const Geom *g, double *length) {
    *length = g->type == ARCS ? length_of_arcs(g) : 0;
    if (!is_collection(g)) return true;
    for (uint32_t i = 0; i < g->parts; i++) {
        double part = 0;
        if (g->children[i]->curved ? !curved_length(h, g->children[i], &part) : !GEOSLength_r(h, g->children[i], &part)) return false;
        *length += part;
    }
    return true;
}
