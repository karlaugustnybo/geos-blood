// Overlay, and rounding to a grid.
#ifndef GEOS_BLOOD_OVERLAY_H
#define GEOS_BLOOD_OVERLAY_H
#include "geos.h"

enum { INTERSECTION, UNION, DIFFERENCE, EITHER };

/// Of `a` alone if there is no `b`. Rounded to a grid if `grid` is above 0.
Geom *overlay(H h, const Geom *a, const Geom *b, int operation, double grid);

/// The nearest point of the grid. Halfway goes up. The same as `Lattice.round`.
Point round_to(double grid, Point p);
/// The grid that a caller means: a negative one is 1, and 0 or no number is the one of the geometry itself.
double step_for(double grid, const Geom *g);
/// Say that a geometry and its parts are on a grid.
void set_grid(Geom *g, double grid);
/// Round every coordinate to the grid of `source`, if it has one.
Geom *on_grid_of(const Geom *source, Geom *g);
/// The lines and rings in a geometry, as lines.
Geom *as_lines(const Geom *g);
#endif
