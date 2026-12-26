// Length, area and centroid.
#include "geos.h"
#include "overlay.h"

double geos_area(LAYER_TYPES);
double geos_length(LAYER_TYPES);
void geos_centroid(SHAPE_TYPES, double *, size_t);

API int GEOSArea_r(H h, const Geom *g, double *answer) {
    if (g->curved) return curved_area(h, g, answer);
    // A shape is worth making for what several algorithms use; one polygon needs none for its area.
    if (g->type == POLYGON && g->count && g->parts == 1) {
        *answer = geos_area(g->xy, g->count, g->offsets, 2, g->one, 2, NULL, 0, NULL, 0);
    } else {
        *answer = dimension(g) < 2 ? 0 : geos_area(LAYER(shape_of(g)->areas));
    }
    return !trapped(h);
}

API int GEOSLength_r(H h, const Geom *g, double *answer) {
    if (g->curved) return curved_length(h, g, answer);
    if (g->type == LINE || g->type == RING) {
        *answer = g->count ? geos_length(g->xy, g->count, g->span, 2, g->one, 2, NULL, 0, NULL, 0) : 0;
        return !trapped(h);
    }
    const Shape *shape = shape_of(g);
    *answer = shape->dimension < 1 ? 0 : geos_length(LAYER(shape->lines)) + geos_length(LAYER(shape->areas));
    return !trapped(h);
}
API int GEOSGeomGetLength_r(H h, const Geom *g, double *answer) {
    if (g->type != LINE && g->type != RING) { fail(h, "IllegalArgumentException: Argument is not a LineString"); return 0; }
    return GEOSLength_r(h, g, answer);
}

API Geom *GEOSGetCentroid_r(H h, const Geom *g) {
    NO_CURVES(h, g, NULL);
    const Shape *shape = shape_of(g);
    if (shape->dimension < 0) { Geom *none = empty_new(POINT); none->srid = g->srid; return none; }
    Geom *point = leaf_new(POINT, 1, false, false);
    point->srid = g->srid;
    geos_centroid(SHAPE(shape), point->xy, 2);
    if (trapped(h)) { geom_free(point); return NULL; }
    return on_grid_of(g, point);
}
