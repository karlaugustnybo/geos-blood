// How much of each cell of a grid a geometry covers.
#include "geos.h"

API int GEOSGridIntersectionFractions_r(H h, const Geom *g, double, double, double, double, unsigned, unsigned, float *);

uint64_t geos_cell_shares(LAYER_TYPES, const Box *, size_t, const Box *, size_t, uint64_t is_line, uint64_t columns, uint64_t rows, float *, size_t);

API int GEOSGridIntersectionFractions_r(
    H h, const Geom *g, double min_x, double min_y, double max_x, double max_y, unsigned columns, unsigned rows, float *cells
) {
    NO_CURVES(h, g, 0);
    if (!columns || !rows) { fail(h, "IllegalArgumentException: A grid needs columns and rows"); return 0; }
    if (!is_finite(g)) { fail(h, "IllegalArgumentException: Coordinates must be finite"); return 0; }
    if (is_empty(g)) return 1;
    const Shape *s = shape_of(g);
    if (s->dots.point_count) { fail(h, "Unsupported geometry type."); return 0; }
    if (s->lines.point_count && s->areas.point_count) { fail(h, "Mixed-type geometries not supported."); return 0; }
    Box grid = { fmin(min_x, max_x), fmin(min_y, max_y), fmax(min_x, max_x), fmax(min_y, max_y) };
    bool is_line = s->lines.point_count;
    const Layer *layer = is_line ? &s->lines : &s->areas;
    if (geos_cell_shares(LAYER(*layer), &s->box, 1, &grid, 1, is_line, columns, rows, cells, (size_t)columns * rows)) return 1;
    trapped(h);
    return 0;
}
