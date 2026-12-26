// Time one pair of polygons in one call against GEOS's C interface, with no Python on either side.
//
//     cc -O2 -Iinclude c/bench_one_pair.c -lgeos_c bin/libgeos_c.1.dylib -lm -Wl,-rpath,bin -o bin/bench_one_pair
//     bin/bench_one_pair
//
// GEOS is asked in two ways: `prepared` makes and destroys its index around the question, `plain` has none.
// Both have their polygons already, with the bounds that GEOS keeps; Blood reads the points anew each time.
// So GEOS is far ahead where the bounds do not meet, and that case is not here.
#include <geos_c.h>
#include <math.h>
#include <stdio.h>
#include <time.h>

#include "geometry.h"

#define POINTS_MAX 10001
#define ROUNDS 5

static double now_ns(void) {
    struct timespec time;
    clock_gettime(CLOCK_MONOTONIC, &time);
    return 1e9 * (double)time.tv_sec + (double)time.tv_nsec;
}

/// Write a closed, wavy ring of `count` edges and answer how many points that is.
static int write_ring(double *points, int count, double x, double y, double radius) {
    for (int i = 0; i < count; i++) {
        double angle = i * 2 * 3.141592653589793 / count;
        double wave = 1 + .1 * sin(3 * angle + 1) + .05 * sin(9 * angle) + (count > 50 ? .02 * sin(27 * angle) : 0);
        points[2 * i] = x + radius * wave * cos(angle);
        points[2 * i + 1] = y + radius * wave * sin(angle);
    }
    points[2 * count] = points[0];
    points[2 * count + 1] = points[1];
    return count + 1;
}

static GEOSGeometry *polygon(GEOSContextHandle_t geos, const double *points, int count) {
    GEOSCoordSequence *sequence = GEOSCoordSeq_copyFromBuffer_r(geos, points, count, 0, 0);
    return GEOSGeom_createPolygon_r(geos, GEOSGeom_createLinearRing_r(geos, sequence), NULL, 0);
}

int main(void) {
    static double points[4 * POINTS_MAX];
    const int sizes[][2] = {{6, 6}, {50, 6}, {100, 4}, {100, 30}, {100, 100}, {1000, 4}, {1000, 100}, {10000, 4}, {10000, 100}};
    const struct { const char *name; double x, y; } places[] = {{"inside", 0, 0}, {"on the edge", .9, 0}, {"only boxes meet", .95, .95}};
    GEOSContextHandle_t geos = GEOS_init_r();
    printf("%6s %6s  %-16s %9s %9s %9s  ns\n", "a", "b", "b is", "Blood", "prepared", "plain");
    for (size_t size = 0; size < sizeof sizes / sizeof *sizes; size++) {
        for (size_t place = 0; place < sizeof places / sizeof *places; place++) {
            int first = write_ring(points, sizes[size][0], 0, 0, 1);
            int second = write_ring(points + 2 * first, sizes[size][1], places[place].x, places[place].y, .2);
            GEOSGeometry *a = polygon(geos, points, first), *b = polygon(geos, points + 2 * first, second);
            int calls = 1000000 / first, yes[3] = {0};
            double best[3] = {INFINITY, INFINITY, INFINITY};
            for (int round = 0; round < ROUNDS; round++) {
                double start = now_ns();
                for (int i = 0; i < calls; i++) yes[0] += geometry_relate_shells((const geometry_Point *)points, first + second, first, 0) == 2;
                best[0] = fmin(best[0], (now_ns() - start) / calls);
                start = now_ns();
                for (int i = 0; i < calls; i++) {
                    const GEOSPreparedGeometry *prepared = GEOSPrepare_r(geos, a);
                    yes[1] += GEOSPreparedIntersects_r(geos, prepared, b);
                    GEOSPreparedGeom_destroy_r(geos, prepared);
                }
                best[1] = fmin(best[1], (now_ns() - start) / calls);
                start = now_ns();
                for (int i = 0; i < calls; i++) yes[2] += GEOSIntersects_r(geos, a, b);
                best[2] = fmin(best[2], (now_ns() - start) / calls);
            }
            printf("%6d %6d  %-16s %9.0f %9.0f %9.0f\n", sizes[size][0], sizes[size][1], places[place].name, best[0], best[1], best[2]);
            GEOSGeom_destroy_r(geos, a);
            GEOSGeom_destroy_r(geos, b);
            if (yes[0] != yes[1] || yes[0] != yes[2]) {
                fprintf(stderr, "answers differ\n");
                return 1;
            }
        }
    }
    GEOS_finish_r(geos);
    return 0;
}
