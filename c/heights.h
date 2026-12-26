#ifndef GEOS_BLOOD_HEIGHTS_H
#define GEOS_BLOOD_HEIGHTS_H
#include "geos.h"

/// Give the points of `result` the heights that `sources` have at those places, if any source has heights. Places
/// that are no points of a source are left without, or are `interpolates` along edges and then from what is around.
Geom *with_heights(Geom *result, const Geom *const *sources, int count, bool interpolates);

#endif
