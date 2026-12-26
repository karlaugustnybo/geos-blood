#ifndef GEOS_BLOOD_HEIGHTS_H
#define GEOS_BLOOD_HEIGHTS_H
#include "geos.h"

/// Give the points of `result` the heights that `sources` have at those places, if any source has heights. Places
/// that are no points of a source are left without, or are `interpolates` along edges and then from what is around.
Geom *with_heights(Geom *result, const Geom *const *sources, int count, bool interpolates);
/// The same, interpolated, for a result whose points were rounded to a grid if `grid` is above 0.
Geom *with_heights_on(double grid, Geom *result, const Geom *const *sources, int count);

#endif
