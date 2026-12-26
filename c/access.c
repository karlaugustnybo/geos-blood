// The part of the C API of GEOS that makes geometries and reads what they hold.
#include "geos.h"

#define ILLEGAL "IllegalArgumentException: "

// Coordinate sequences.

API GEOSCoordSequence *GEOSCoordSeq_createWithDimensions_r(H h, unsigned size, int has_z, int has_m) {
    (void)h;
    Geom *s = sequence_new(size, has_z != 0, has_m != 0);
    memset(s->xy, 0, (size_t)size * 8 * (2 + s->has_z + s->has_m));
    return s;
}
API GEOSCoordSequence *GEOSCoordSeq_create_r(H h, unsigned size, unsigned dims) {
    return GEOSCoordSeq_createWithDimensions_r(h, size, dims >= 3 || dims == 0, dims == 4);
}
API GEOSCoordSequence *GEOSCoordSeq_copyFromBuffer_r(H h, const double *from, unsigned size, int has_z, int has_m) {
    (void)h;
    Geom *s = sequence_new(size, has_z != 0, has_m != 0);
    if (!has_z && !has_m) { if (size) memcpy(s->xy, from, (size_t)size * 16); return s; }
    for (unsigned i = 0; i < size; i++) {
        s->xy[2 * i] = *from++;
        s->xy[2 * i + 1] = *from++;
        if (has_z) s->z[i] = *from++;
        if (has_m) s->m[i] = *from++;
    }
    return s;
}
API GEOSCoordSequence *GEOSCoordSeq_copyFromArrays_r(H h, const double *x, const double *y, const double *z, const double *m, unsigned size) {
    (void)h;
    Geom *s = sequence_new(size, z != NULL, m != NULL);
    for (unsigned i = 0; i < size; i++) { s->xy[2 * i] = x[i]; s->xy[2 * i + 1] = y[i]; }
    if (z && size) memcpy(s->z, z, (size_t)size * 8);
    if (m && size) memcpy(s->m, m, (size_t)size * 8);
    return s;
}
API int GEOSCoordSeq_copyToBuffer_r(H h, const Geom *s, double *to, int has_z, int has_m) {
    (void)h;
    if (!has_z && !has_m) { if (s->count) memcpy(to, s->xy, (size_t)s->count * 16); return 1; }
    for (uint32_t i = 0; i < s->count; i++) {
        *to++ = s->xy[2 * i];
        *to++ = s->xy[2 * i + 1];
        if (has_z) *to++ = s->z ? s->z[i] : NAN;
        if (has_m) *to++ = s->m ? s->m[i] : NAN;
    }
    return 1;
}
API int GEOSCoordSeq_copyToArrays_r(H h, const Geom *s, double *x, double *y, double *z, double *m) {
    (void)h;
    for (uint32_t i = 0; i < s->count; i++) {
        if (x) x[i] = s->xy[2 * i];
        if (y) y[i] = s->xy[2 * i + 1];
        if (z) z[i] = s->z ? s->z[i] : NAN;
        if (m) m[i] = s->m ? s->m[i] : NAN;
    }
    return 1;
}
API GEOSCoordSequence *GEOSCoordSeq_clone_r(H h, const Geom *s) {
    (void)h;
    Geom *copy = sequence_new(s->count, s->has_z, s->has_m);
    memcpy(copy->xy, s->xy, (size_t)s->count * 16);
    if (s->z) memcpy(copy->z, s->z, (size_t)s->count * 8);
    if (s->m) memcpy(copy->m, s->m, (size_t)s->count * 8);
    return copy;
}
API void GEOSCoordSeq_destroy_r(H h, Geom *s) { (void)h; geom_free(s); }

static double *ordinate(H h, const Geom *s, unsigned i, unsigned dim) {
    if (i >= s->count) { fail(h, ILLEGAL "Coordinate index %u out of range", i); return NULL; }
    if (dim < 2) return &s->xy[2 * (size_t)i + dim];
    if (dim == 2 && s->z) return &s->z[i];
    if (dim == (s->z ? 3u : 2u) && s->m) return &s->m[i];
    return NULL;
}
static int set_ordinate(H h, Geom *s, unsigned i, unsigned dim, double value) {
    double *at = ordinate(h, s, i, dim);
    if (at) *at = value;
    // As in GEOS, a value for a dimension that is not there is let go.
    return at || i < s->count ? 1 : 0;
}
static int get_ordinate(H h, const Geom *s, unsigned i, unsigned dim, double *value) {
    double *at = ordinate(h, s, i, dim);
    if (!at && i >= s->count) return 0;
    *value = at ? *at : NAN;
    return 1;
}
API int GEOSCoordSeq_setOrdinate_r(H h, Geom *s, unsigned i, unsigned dim, double value) { return set_ordinate(h, s, i, dim, value); }
API int GEOSCoordSeq_getOrdinate_r(H h, const Geom *s, unsigned i, unsigned dim, double *value) { return get_ordinate(h, s, i, dim, value); }
API int GEOSCoordSeq_setX_r(H h, Geom *s, unsigned i, double value) { return set_ordinate(h, s, i, 0, value); }
API int GEOSCoordSeq_setY_r(H h, Geom *s, unsigned i, double value) { return set_ordinate(h, s, i, 1, value); }
API int GEOSCoordSeq_setZ_r(H h, Geom *s, unsigned i, double value) { return set_ordinate(h, s, i, 2, value); }
API int GEOSCoordSeq_setM_r(H h, Geom *s, unsigned i, double value) { return set_ordinate(h, s, i, s->z ? 3 : 2, value); }
API int GEOSCoordSeq_setXY_r(H h, Geom *s, unsigned i, double x, double y) { return set_ordinate(h, s, i, 0, x) && set_ordinate(h, s, i, 1, y); }
API int GEOSCoordSeq_setXYZ_r(H h, Geom *s, unsigned i, double x, double y, double z) {
    return GEOSCoordSeq_setXY_r(h, s, i, x, y) && set_ordinate(h, s, i, 2, z);
}
API int GEOSCoordSeq_getX_r(H h, const Geom *s, unsigned i, double *value) { return get_ordinate(h, s, i, 0, value); }
API int GEOSCoordSeq_getY_r(H h, const Geom *s, unsigned i, double *value) { return get_ordinate(h, s, i, 1, value); }
API int GEOSCoordSeq_getZ_r(H h, const Geom *s, unsigned i, double *value) {
    if (!s->z && i < s->count) { *value = NAN; return 1; }
    return get_ordinate(h, s, i, 2, value);
}
API int GEOSCoordSeq_getM_r(H h, const Geom *s, unsigned i, double *value) {
    if (!s->m && i < s->count) { *value = NAN; return 1; }
    return get_ordinate(h, s, i, s->z ? 3 : 2, value);
}
API int GEOSCoordSeq_getXY_r(H h, const Geom *s, unsigned i, double *x, double *y) { return get_ordinate(h, s, i, 0, x) && get_ordinate(h, s, i, 1, y); }
API int GEOSCoordSeq_getXYZ_r(H h, const Geom *s, unsigned i, double *x, double *y, double *z) {
    return GEOSCoordSeq_getXY_r(h, s, i, x, y) && GEOSCoordSeq_getZ_r(h, s, i, z);
}
API int GEOSCoordSeq_getSize_r(H h, const Geom *s, unsigned *size) { (void)h; *size = s->count; return 1; }
API int GEOSCoordSeq_getDimensions_r(H h, const Geom *s, unsigned *dims) { (void)h; *dims = 2 + s->has_z + s->has_m; return 1; }
API char GEOSCoordSeq_hasZ_r(H h, Geom *s) { (void)h; return s->has_z; }
API char GEOSCoordSeq_hasM_r(H h, Geom *s) { (void)h; return s->has_m; }

// Making geometries. Each takes its parts, also if it fails.

API Geom *GEOSGeom_createPoint_r(H h, Geom *s) {
    if (s->count > 1) { fail(h, ILLEGAL "Point coordinate list must contain a single element"); geom_free(s); return NULL; }
    s->type = POINT;
    return s;
}
API Geom *GEOSGeom_createPointFromXY_r(H h, double x, double y) {
    (void)h;
    Geom *g = leaf_new(POINT, 1, false, false);
    g->xy[0] = x; g->xy[1] = y;
    return g;
}
API Geom *GEOSGeom_createLineString_r(H h, Geom *s) {
    if (s->count == 1) { fail(h, ILLEGAL "point array must contain 0 or >1 elements"); geom_free(s); return NULL; }
    s->type = LINE;
    return s;
}
static bool ends_meet(const Geom *s) {
    size_t last = 2 * ((size_t)s->count - 1);
    return s->xy[0] == s->xy[last] && s->xy[1] == s->xy[last + 1];
}
API Geom *GEOSGeom_createLinearRing_r(H h, Geom *s) {
    if (s->count && !ends_meet(s)) { fail(h, ILLEGAL "Points of LinearRing do not form a closed linestring"); geom_free(s); return NULL; }
    if (s->count && s->count < 3) {
        fail(h, ILLEGAL "Invalid number of points in LinearRing found %u - must be 0 or >= 3", s->count);
        geom_free(s);
        return NULL;
    }
    s->type = RING;
    return s;
}
API Geom *GEOSGeom_createEmptyPoint_r(H h) { (void)h; return empty_new(POINT); }
API Geom *GEOSGeom_createEmptyLineString_r(H h) { (void)h; return empty_new(LINE); }
API Geom *GEOSGeom_createEmptyPolygon_r(H h) { (void)h; return empty_new(POLYGON); }

API Geom *GEOSGeom_createPolygon_r(H h, Geom *shell, Geom **holes, unsigned hole_count) {
    Geom *few[8], **all = hole_count < 8 ? few : room((hole_count + 1) * sizeof *all);
    uint32_t few_counts[8], *counts = hole_count < 8 ? few_counts : room((hole_count + 1) * sizeof *counts);
    all[0] = shell;
    for (unsigned i = 0; i < hole_count; i++) all[i + 1] = holes[i];
    const char *wrong = NULL;
    bool has_z = false, has_m = false;
    for (unsigned i = 0; i <= hole_count; i++) {
        if (!all[i] || (all[i]->type != RING && all[i]->type != LINE)) { wrong = i ? "holes must be LinearRings" : "Shell is not a LinearRing"; break; }
        has_z |= all[i]->has_z;
        has_m |= all[i]->has_m;
        counts[i] = all[i]->count;
        if (i && counts[i] && !counts[0]) wrong = "shell is empty but holes are not";
    }
    Geom *g = NULL;
    if (wrong) {
        fail(h, ILLEGAL "%s", wrong);
    } else {
        g = polygon_new(hole_count + 1, counts, has_z, has_m);
        for (unsigned i = 0; i <= hole_count; i++) {
            size_t count = counts[i];
            if (!count) continue;
            memcpy(g->rings[i].xy, all[i]->xy, count * 16);
            for (size_t k = 0; has_z && k < count; k++) g->rings[i].z[k] = all[i]->z ? all[i]->z[k] : NAN;
            for (size_t k = 0; has_m && k < count; k++) g->rings[i].m[k] = all[i]->m ? all[i]->m[k] : NAN;
        }
    }
    for (unsigned i = 0; i <= hole_count; i++) geom_free(all[i]);
    if (all != few) { free(all); free(counts); }
    return g;
}
API Geom *GEOSGeom_createRectangle_r(H h, double min_x, double min_y, double max_x, double max_y) {
    (void)h;
    if (min_x == max_x || min_y == max_y) {
        bool dot = min_x == max_x && min_y == max_y;
        Geom *g = leaf_new(dot ? POINT : LINE, dot ? 1 : 2, false, false);
        g->xy[0] = min_x; g->xy[1] = min_y;
        if (!dot) { g->xy[2] = max_x; g->xy[3] = max_y; }
        return g;
    }
    uint32_t five = 5;
    Geom *g = polygon_new(1, &five, false, false);
    memcpy(g->xy, (double[]){ min_x, min_y, max_x, min_y, max_x, max_y, min_x, max_y, min_x, min_y }, 80);
    return g;
}
static bool may_hold(int type, const Geom *child) {
    switch (type) {
        case MULTIPOINT: return child->type == POINT;
        case MULTILINE: return child->type == LINE || child->type == RING;
        case MULTIPOLYGON: return child->type == POLYGON;
        case COLLECTION: return true;
        case COMPOUND: return child->type == LINE || child->type == ARCS;
        case CURVEPOLYGON: case MULTICURVE: return child->type == LINE || child->type == RING || child->type == ARCS || child->type == COMPOUND;
        case MULTISURFACE: return child->type == POLYGON || child->type == CURVEPOLYGON;
    }
    return false;
}
API Geom *GEOSGeom_createCollection_r(H h, int type, Geom **children, unsigned count) {
    if (type < MULTIPOINT || type > MULTISURFACE || (type > COLLECTION && type < MULTICURVE)) { fail(h, ILLEGAL "Unsupported type request for GEOSGeom_createCollection_r"); return NULL; }
    for (unsigned i = 0; i < count; i++) {
        if (children[i] && may_hold(type, children[i])) continue;
        fail(h, ILLEGAL "Unexpected element of a collection of type %d", type);
        for (unsigned k = 0; k < count; k++) geom_free(children[k]);
        return NULL;
    }
    return collection_new(type, children, count);
}
API Geom *GEOSGeom_createEmptyCollection_r(H h, int type) { return GEOSGeom_createCollection_r(h, type, NULL, 0); }
static bool is_many(const Geom *g);
API Geom **GEOSGeom_releaseCollection_r(H h, Geom *g, unsigned *count) {
    if (!is_many(g)) { fail(h, ILLEGAL "Parameter collection of GEOSGeom_releaseCollection_r must not be a simple geometry"); return NULL; }
    *count = g->parts;
    Geom **children = g->parts ? room(g->parts * sizeof *children) : NULL;
    if (g->parts) memcpy(children, g->children, g->parts * sizeof *children);
    geom_changed(g);
    g->parts = 0;
    return children;
}
API Geom *GEOSGeom_clone_r(H h, const Geom *g) { (void)h; return geom_clone(g); }
API void GEOSGeom_destroy_r(H h, Geom *g) { (void)h; geom_free(g); }

// Curves.

API Geom *GEOSGeom_createCircularString_r(H h, Geom *s) {
    if (s->count == 2) {
        fail(h, ILLEGAL "point array must contain 0 or >2 elements");
        geom_free(s);
        return NULL;
    }
    s->type = ARCS;
    s->curved = true;
    return s;
}
API Geom *GEOSGeom_createEmptyCircularString_r(H h) { (void)h; return empty_new(ARCS); }
API Geom *GEOSGeom_createEmptyCompoundCurve_r(H h) { (void)h; return empty_new(COMPOUND); }
API Geom *GEOSGeom_createEmptyCurvePolygon_r(H h) { (void)h; return empty_new(CURVEPOLYGON); }

static const double *curve_end(const Geom *curve, bool last) {
    if (curve->type == COMPOUND) {
        if (is_empty(curve)) return NULL;
        return curve_end(curve->children[last ? curve->parts - 1 : 0], last);
    }
    return curve->count ? curve->xy + (last ? 2 * ((size_t)curve->count - 1) : 0) : NULL;
}

/// Why these cannot be the parts of a geometry of this type, or NULL if they can.
const char *wrong_parts(int type, Geom *const *parts, uint32_t count) {
    for (uint32_t i = 0; i < count; i++) {
        if (!parts[i] || !may_hold(type, parts[i])) return "Unexpected element of a collection";
        if (type != COMPOUND && type != CURVEPOLYGON) continue;
        const double *start = curve_end(parts[i], false);
        if (type == CURVEPOLYGON) {
            if (!start && i == 0 && count > 1 && !is_empty(parts[1])) return "shell is empty but holes are not";
            continue;
        }
        if (!start) return "A section of CompoundCurve is empty";
        if (i == 0) continue;
        const double *before = curve_end(parts[i - 1], true);
        if (start[0] != before[0] || start[1] != before[1]) return "Sections of CompoundCurve are not contiguous";
    }
    return NULL;
}
static Geom *curve_of(H h, int type, Geom **parts, uint32_t count) {
    const char *wrong = wrong_parts(type, parts, count);
    if (!wrong) return collection_new(type, parts, count);
    fail(h, ILLEGAL "%s", wrong);
    for (uint32_t i = 0; i < count; i++) geom_free(parts[i]);
    return NULL;
}
API Geom *GEOSGeom_createCompoundCurve_r(H h, Geom **curves, unsigned count) { return curve_of(h, COMPOUND, curves, count); }
API Geom *GEOSGeom_createCurvePolygon_r(H h, Geom *shell, Geom **holes, unsigned count) {
    Geom **rings = room((count + 1) * sizeof *rings);
    rings[0] = shell;
    if (count) memcpy(rings + 1, holes, count * sizeof *holes);
    Geom *made = curve_of(h, CURVEPOLYGON, rings, count + 1);
    free(rings);
    return made;
}

// Reading geometries.

static const char *const TYPE_NAMES[] = { "Point", "LineString", "LinearRing", "Polygon", "MultiPoint", "MultiLineString",
                                          "MultiPolygon", "GeometryCollection", "CircularString", "CompoundCurve", "CurvePolygon", "MultiCurve", "MultiSurface" };
API int GEOSGeomTypeId_r(H h, const Geom *g) { (void)h; return g->type; }
API char *GEOSGeomType_r(H h, const Geom *g) { (void)h; return strdup(TYPE_NAMES[g->type]); }
API int GEOSGetSRID_r(H h, const Geom *g) { (void)h; return g->srid; }
API void GEOSSetSRID_r(H h, Geom *g, int srid) {
    (void)h;
    g->srid = srid;
    if (is_collection(g)) for (uint32_t i = 0; i < g->parts; i++) GEOSSetSRID_r(h, g->children[i], srid);
}
API void *GEOSGeom_getUserData_r(H h, const Geom *g) { (void)h; return g->user; }
API void GEOSGeom_setUserData_r(H h, Geom *g, void *data) { (void)h; g->user = data; }
API double GEOSGeom_getPrecision_r(H h, const Geom *g) { (void)h; return g->grid; }
API char GEOSisEmpty_r(H h, const Geom *g) { (void)h; return is_empty(g); }
API char GEOSHasZ_r(H h, const Geom *g) { (void)h; return any_z(g); }
API char GEOSHasM_r(H h, const Geom *g) { (void)h; return any_m(g); }
API int GEOSGeom_getDimensions_r(H h, const Geom *g) { (void)h; return dimension(g); }
API int GEOSGeom_getCoordinateDimension_r(H h, const Geom *g) { (void)h; return 2 + any_z(g) + any_m(g); }
/// To whoever asks, the parts of these two curves are no geometries of their own.
static bool is_many(const Geom *g) { return is_collection(g) && g->type != COMPOUND && g->type != CURVEPOLYGON; }
API int GEOSGetNumGeometries_r(H h, const Geom *g) { (void)h; return is_many(g) ? (int)g->parts : 1; }
API const Geom *GEOSGetGeometryN_r(H h, const Geom *g, int n) {
    if (n < 0 || n >= GEOSGetNumGeometries_r(h, g)) { fail(h, ILLEGAL "Index out of range"); return NULL; }
    return is_many(g) ? g->children[n] : g;
}
API int GEOSGetNumInteriorRings_r(H h, const Geom *g) {
    if (g->type == CURVEPOLYGON) return (int)g->parts - 1;
    if (g->type != POLYGON) { fail(h, ILLEGAL "Argument is not a Surface"); return -1; }
    return (int)g->parts - 1;
}
API const Geom *GEOSGetInteriorRingN_r(H h, const Geom *g, int n) {
    if (g->type != POLYGON && g->type != CURVEPOLYGON) { fail(h, ILLEGAL "Invalid argument (must be a Surface)"); return NULL; }
    if (n < 0 || n + 1 >= (int)g->parts) { fail(h, ILLEGAL "Index out of range"); return NULL; }
    return g->type == POLYGON ? &g->rings[n + 1] : g->children[n + 1];
}
API const Geom *GEOSGetExteriorRing_r(H h, const Geom *g) {
    if (g->type != POLYGON && g->type != CURVEPOLYGON) { fail(h, ILLEGAL "Invalid argument (must be a Surface)"); return NULL; }
    if (g->type == CURVEPOLYGON) return g->children[0];
    return &g->rings[0];
}
API int GEOSGetNumCoordinates_r(H h, const Geom *g) {
    if (!is_collection(g)) return (int)g->count;
    int count = 0;
    for (uint32_t i = 0; i < g->parts; i++) count += GEOSGetNumCoordinates_r(h, g->children[i]);
    return count;
}
API const GEOSCoordSequence *GEOSGeom_getCoordSeq_r(H h, const Geom *g) {
    if (g->type > RING && g->type != ARCS) { fail(h, ILLEGAL "Geometry must be a Point or LineString"); return NULL; }
    return g;
}
static bool want_line(H h, const Geom *g) {
    if (g->type == LINE || g->type == RING || g->type == ARCS) return true;
    fail(h, ILLEGAL "Argument is not a SimpleCurve");
    return false;
}
API int GEOSGeomGetNumPoints_r(H h, const Geom *g) { return want_line(h, g) ? (int)g->count : -1; }
API Geom *GEOSGeomGetPointN_r(H h, const Geom *g, int n) {
    if (!want_line(h, g)) return NULL;
    if (n < 0 || n >= (int)g->count) { fail(h, ILLEGAL "Index out of range"); return NULL; }
    Geom *point = leaf_new(POINT, 1, g->has_z, g->has_m);
    memcpy(point->xy, g->xy + 2 * (size_t)n, 16);
    if (g->z) point->z[0] = g->z[n];
    if (g->m) point->m[0] = g->m[n];
    point->srid = g->srid;
    return point;
}
API Geom *GEOSGeomGetStartPoint_r(H h, const Geom *g) { return GEOSGeomGetPointN_r(h, g, 0); }
API Geom *GEOSGeomGetEndPoint_r(H h, const Geom *g) { return GEOSGeomGetPointN_r(h, g, (int)g->count - 1); }

static int point_ordinate(H h, const Geom *g, const double *values, int at, double *value) {
    if (g->type != POINT) { fail(h, ILLEGAL "Argument is not a Point"); return 0; }
    if (g->count == 0) { fail(h, "UnsupportedOperationException: getX called on empty Point"); return 0; }
    *value = values ? values[at] : NAN;
    return 1;
}
API int GEOSGeomGetX_r(H h, const Geom *g, double *value) { return point_ordinate(h, g, g->xy, 0, value); }
API int GEOSGeomGetY_r(H h, const Geom *g, double *value) { return point_ordinate(h, g, g->xy, 1, value); }
API int GEOSGeomGetZ_r(H h, const Geom *g, double *value) { return point_ordinate(h, g, g->z, 0, value); }
API int GEOSGeomGetM_r(H h, const Geom *g, double *value) { return point_ordinate(h, g, g->m, 0, value); }

API char GEOSisClosed_r(H h, const Geom *g) {
    if (g->type == COMPOUND) {
        const double *start = curve_end(g, false), *end = curve_end(g, true);
        return start && start[0] == end[0] && start[1] == end[1];
    }
    if (g->type == MULTILINE || g->type == MULTICURVE) {
        for (uint32_t i = 0; i < g->parts; i++) if (!GEOSisClosed_r(h, g->children[i])) return 0;
        return g->parts > 0;
    }
    if (g->type != LINE && g->type != RING && g->type != ARCS) { fail(h, ILLEGAL "Argument is not a Curve, MultiLineString, or MultiCurve"); return 2; }
    return g->count ? ends_meet(g) : g->type == RING;
}

API int GEOSGeom_getExtent_r(H h, const Geom *g, double *min_x, double *min_y, double *max_x, double *max_y) {
    (void)h;
    if (is_empty(g)) return 0;
    Box box = box_of(g);
    if (min_x) *min_x = box.min_x;
    if (min_y) *min_y = box.min_y;
    if (max_x) *max_x = box.max_x;
    if (max_y) *max_y = box.max_y;
    return 1;
}
API int GEOSGeom_getXMin_r(H h, const Geom *g, double *value) { return GEOSGeom_getExtent_r(h, g, value, NULL, NULL, NULL); }
API int GEOSGeom_getYMin_r(H h, const Geom *g, double *value) { return GEOSGeom_getExtent_r(h, g, NULL, value, NULL, NULL); }
API int GEOSGeom_getXMax_r(H h, const Geom *g, double *value) { return GEOSGeom_getExtent_r(h, g, NULL, NULL, value, NULL); }
API int GEOSGeom_getYMax_r(H h, const Geom *g, double *value) { return GEOSGeom_getExtent_r(h, g, NULL, NULL, NULL, value); }

API Geom *GEOSEnvelope_r(H h, const Geom *g) {
    Box box = box_of(g);
    Geom *made = is_empty(g) ? empty_new(POLYGON) : GEOSGeom_createRectangle_r(h, box.min_x, box.min_y, box.max_x, box.max_y);
    made->srid = g->srid;
    return made;
}

typedef int (*TransformXY)(double *, double *, void *);
typedef int (*TransformXYZ)(double *, double *, double *, void *);
static bool transform(Geom *g, TransformXY flat, TransformXYZ solid, void *data) {
    if (is_collection(g)) {
        for (uint32_t i = 0; i < g->parts; i++) if (!transform(g->children[i], flat, solid, data)) return false;
        return true;
    }
    for (uint32_t i = 0; i < g->count; i++) {
        double none = NAN;
        int done = flat ? flat(&g->xy[2 * i], &g->xy[2 * i + 1], data) : solid(&g->xy[2 * i], &g->xy[2 * i + 1], g->z ? &g->z[i] : &none, data);
        if (!done) return false;
    }
    return true;
}
static Geom *transformed(H h, const Geom *g, TransformXY flat, TransformXYZ solid, void *data) {
    Geom *copy = geom_clone(g);
    if (transform(copy, flat, solid, data)) return copy;
    geom_free(copy);
    fail(h, ILLEGAL "Failed to transform coordinates.");
    return NULL;
}
API Geom *GEOSGeom_transformXY_r(H h, const Geom *g, TransformXY f, void *data) { return transformed(h, g, f, NULL, data); }
API Geom *GEOSGeom_transformXYZ_r(H h, const Geom *g, TransformXYZ f, void *data) { return transformed(h, g, NULL, f, data); }
