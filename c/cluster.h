// Groups of geometries that are near each other.
#ifndef GEOS_BLOOD_CLUSTER_H
#define GEOS_BLOOD_CLUSTER_H
#include "geos.h"

typedef struct GEOSClusterInfo_t GEOSClusterInfo;
struct GEOSClusterInfo_t {
    size_t count;
    /// The inputs of cluster n are inputs[starts[n]..starts[n + 1]].
    size_t *starts, *inputs;
    /// The cluster of each input, or CLUSTER_NONE.
    size_t *cluster_of;
    size_t input_count;
};
#define CLUSTER_NONE ((size_t)-1)

/// The parts that touch each other, directly or through others. NULL after an error.
GEOSClusterInfo *cluster_touching(H h, const Geom *g);
void cluster_free(GEOSClusterInfo *info);
#endif
