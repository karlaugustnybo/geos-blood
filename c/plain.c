// The functions without a context, each by way of the one with it.
#include "../include/geos_c.h"

static GEOSContextHandle_t whole;

void initGEOS(GEOSMessageHandler notice_function, GEOSMessageHandler error_function) {
    if (whole) finishGEOS_r(whole);
    whole = initGEOS_r(notice_function, error_function);
}
void finishGEOS(void) {
    if (whole) finishGEOS_r(whole);
    whole = NULL;
}
void GEOSFree(void *buffer) { GEOSFree_r(whole, buffer); }
GEOSCoordSequence *GEOSCoordSeq_create(unsigned int size, unsigned int dims) { return GEOSCoordSeq_create_r(whole, size, dims); }
GEOSCoordSequence *GEOSCoordSeq_createWithDimensions(unsigned int size, int hasZ, int hasM) {
    return GEOSCoordSeq_createWithDimensions_r(whole, size, hasZ, hasM);
}
GEOSCoordSequence *GEOSCoordSeq_copyFromBuffer(const double *buf, unsigned int size, int hasZ, int hasM) {
    return GEOSCoordSeq_copyFromBuffer_r(whole, buf, size, hasZ, hasM);
}
GEOSCoordSequence *GEOSCoordSeq_copyFromArrays(const double *x, const double *y, const double *z, const double *m, unsigned int size) {
    return GEOSCoordSeq_copyFromArrays_r(whole, x, y, z, m, size);
}
int GEOSCoordSeq_copyToBuffer(const GEOSCoordSequence *s, double *buf, int hasZ, int hasM) {
    return GEOSCoordSeq_copyToBuffer_r(whole, s, buf, hasZ, hasM);
}
int GEOSCoordSeq_copyToArrays(const GEOSCoordSequence *s, double *x, double *y, double *z, double *m) {
    return GEOSCoordSeq_copyToArrays_r(whole, s, x, y, z, m);
}
GEOSCoordSequence *GEOSCoordSeq_clone(const GEOSCoordSequence *s) { return GEOSCoordSeq_clone_r(whole, s); }
void GEOSCoordSeq_destroy(GEOSCoordSequence *s) { GEOSCoordSeq_destroy_r(whole, s); }
char GEOSCoordSeq_hasZ(GEOSCoordSequence *s) { return GEOSCoordSeq_hasZ_r(whole, s); }
char GEOSCoordSeq_hasM(GEOSCoordSequence *s) { return GEOSCoordSeq_hasM_r(whole, s); }
int GEOSCoordSeq_setX(GEOSCoordSequence *s, unsigned int idx, double val) { return GEOSCoordSeq_setX_r(whole, s, idx, val); }
int GEOSCoordSeq_setY(GEOSCoordSequence *s, unsigned int idx, double val) { return GEOSCoordSeq_setY_r(whole, s, idx, val); }
int GEOSCoordSeq_setZ(GEOSCoordSequence *s, unsigned int idx, double val) { return GEOSCoordSeq_setZ_r(whole, s, idx, val); }
int GEOSCoordSeq_setM(GEOSCoordSequence *s, unsigned int idx, double val) { return GEOSCoordSeq_setM_r(whole, s, idx, val); }
int GEOSCoordSeq_setXY(GEOSCoordSequence *s, unsigned int idx, double x, double y) { return GEOSCoordSeq_setXY_r(whole, s, idx, x, y); }
int GEOSCoordSeq_setXYZ(GEOSCoordSequence *s, unsigned int idx, double x, double y, double z) { return GEOSCoordSeq_setXYZ_r(whole, s, idx, x, y, z); }
int GEOSCoordSeq_setOrdinate(GEOSCoordSequence *s, unsigned int idx, unsigned int dim, double val) {
    return GEOSCoordSeq_setOrdinate_r(whole, s, idx, dim, val);
}
int GEOSCoordSeq_getX(const GEOSCoordSequence *s, unsigned int idx, double *val) { return GEOSCoordSeq_getX_r(whole, s, idx, val); }
int GEOSCoordSeq_getY(const GEOSCoordSequence *s, unsigned int idx, double *val) { return GEOSCoordSeq_getY_r(whole, s, idx, val); }
int GEOSCoordSeq_getZ(const GEOSCoordSequence *s, unsigned int idx, double *val) { return GEOSCoordSeq_getZ_r(whole, s, idx, val); }
int GEOSCoordSeq_getM(const GEOSCoordSequence *s, unsigned int idx, double *val) { return GEOSCoordSeq_getM_r(whole, s, idx, val); }
int GEOSCoordSeq_getXY(const GEOSCoordSequence *s, unsigned int idx, double *x, double *y) { return GEOSCoordSeq_getXY_r(whole, s, idx, x, y); }
int GEOSCoordSeq_getXYZ(const GEOSCoordSequence *s, unsigned int idx, double *x, double *y, double *z) {
    return GEOSCoordSeq_getXYZ_r(whole, s, idx, x, y, z);
}
int GEOSCoordSeq_getOrdinate(const GEOSCoordSequence *s, unsigned int idx, unsigned int dim, double *val) {
    return GEOSCoordSeq_getOrdinate_r(whole, s, idx, dim, val);
}
int GEOSCoordSeq_getSize(const GEOSCoordSequence *s, unsigned int *size) { return GEOSCoordSeq_getSize_r(whole, s, size); }
int GEOSCoordSeq_getDimensions(const GEOSCoordSequence *s, unsigned int *dims) { return GEOSCoordSeq_getDimensions_r(whole, s, dims); }
int GEOSCoordSeq_isCCW(const GEOSCoordSequence *s, char *is_ccw) { return GEOSCoordSeq_isCCW_r(whole, s, is_ccw); }
GEOSGeometry *GEOSGeom_createPoint(GEOSCoordSequence *s) { return GEOSGeom_createPoint_r(whole, s); }
GEOSGeometry *GEOSGeom_createPointFromXY(double x, double y) { return GEOSGeom_createPointFromXY_r(whole, x, y); }
GEOSGeometry *GEOSGeom_createEmptyPoint(void) { return GEOSGeom_createEmptyPoint_r(whole); }
GEOSGeometry *GEOSGeom_createLinearRing(GEOSCoordSequence *s) { return GEOSGeom_createLinearRing_r(whole, s); }
GEOSGeometry *GEOSGeom_createLineString(GEOSCoordSequence *s) { return GEOSGeom_createLineString_r(whole, s); }
GEOSGeometry *GEOSGeom_createEmptyLineString(void) { return GEOSGeom_createEmptyLineString_r(whole); }
GEOSGeometry *GEOSGeom_createEmptyPolygon(void) { return GEOSGeom_createEmptyPolygon_r(whole); }
GEOSGeometry *GEOSGeom_createPolygon(GEOSGeometry *shell, GEOSGeometry **holes, unsigned int nholes) {
    return GEOSGeom_createPolygon_r(whole, shell, holes, nholes);
}
GEOSGeometry *GEOSGeom_createCircularString(GEOSCoordSequence *s) { return GEOSGeom_createCircularString_r(whole, s); }
GEOSGeometry *GEOSGeom_createEmptyCircularString(void) { return GEOSGeom_createEmptyCircularString_r(whole); }
GEOSGeometry *GEOSGeom_createCompoundCurve(GEOSGeometry **curves, unsigned int ncurves) {
    return GEOSGeom_createCompoundCurve_r(whole, curves, ncurves);
}
GEOSGeometry *GEOSGeom_createEmptyCompoundCurve(void) { return GEOSGeom_createEmptyCompoundCurve_r(whole); }
GEOSGeometry *GEOSGeom_createCurvePolygon(GEOSGeometry *shell, GEOSGeometry **holes, unsigned int nholes) {
    return GEOSGeom_createCurvePolygon_r(whole, shell, holes, nholes);
}
GEOSGeometry *GEOSGeom_createEmptyCurvePolygon(void) { return GEOSGeom_createEmptyCurvePolygon_r(whole); }
GEOSGeometry *GEOSGeom_createCollection(int type, GEOSGeometry **geoms, unsigned int ngeoms) {
    return GEOSGeom_createCollection_r(whole, type, geoms, ngeoms);
}
GEOSGeometry **GEOSGeom_releaseCollection(GEOSGeometry *collection, unsigned int *ngeoms) {
    return GEOSGeom_releaseCollection_r(whole, collection, ngeoms);
}
GEOSGeometry *GEOSGeom_createEmptyCollection(int type) { return GEOSGeom_createEmptyCollection_r(whole, type); }
GEOSGeometry *GEOSGeom_createRectangle(double xmin, double ymin, double xmax, double ymax) {
    return GEOSGeom_createRectangle_r(whole, xmin, ymin, xmax, ymax);
}
GEOSGeometry *GEOSGeom_clone(const GEOSGeometry *g) { return GEOSGeom_clone_r(whole, g); }
void GEOSGeom_destroy(GEOSGeometry *g) { GEOSGeom_destroy_r(whole, g); }
char *GEOSGeomType(const GEOSGeometry *g) { return GEOSGeomType_r(whole, g); }
int GEOSGeomTypeId(const GEOSGeometry *g) { return GEOSGeomTypeId_r(whole, g); }
int GEOSGetSRID(const GEOSGeometry *g) { return GEOSGetSRID_r(whole, g); }
void *GEOSGeom_getUserData(const GEOSGeometry *g) { return GEOSGeom_getUserData_r(whole, g); }
int GEOSGetNumGeometries(const GEOSGeometry *g) { return GEOSGetNumGeometries_r(whole, g); }
const GEOSGeometry *GEOSGetGeometryN(const GEOSGeometry *g, int n) { return GEOSGetGeometryN_r(whole, g, n); }
double GEOSGeom_getPrecision(const GEOSGeometry *g) { return GEOSGeom_getPrecision_r(whole, g); }
int GEOSGetNumInteriorRings(const GEOSGeometry *g) { return GEOSGetNumInteriorRings_r(whole, g); }
int GEOSGeomGetNumPoints(const GEOSGeometry *g) { return GEOSGeomGetNumPoints_r(whole, g); }
int GEOSGeomGetX(const GEOSGeometry *g, double *x) { return GEOSGeomGetX_r(whole, g, x); }
int GEOSGeomGetY(const GEOSGeometry *g, double *y) { return GEOSGeomGetY_r(whole, g, y); }
int GEOSGeomGetZ(const GEOSGeometry *g, double *z) { return GEOSGeomGetZ_r(whole, g, z); }
int GEOSGeomGetM(const GEOSGeometry *g, double *m) { return GEOSGeomGetM_r(whole, g, m); }
const GEOSGeometry *GEOSGetInteriorRingN(const GEOSGeometry *g, int n) { return GEOSGetInteriorRingN_r(whole, g, n); }
const GEOSGeometry *GEOSGetExteriorRing(const GEOSGeometry *g) { return GEOSGetExteriorRing_r(whole, g); }
int GEOSGetNumCoordinates(const GEOSGeometry *g) { return GEOSGetNumCoordinates_r(whole, g); }
const GEOSCoordSequence *GEOSGeom_getCoordSeq(const GEOSGeometry *g) { return GEOSGeom_getCoordSeq_r(whole, g); }
int GEOSGeom_getDimensions(const GEOSGeometry *g) { return GEOSGeom_getDimensions_r(whole, g); }
int GEOSGeom_getCoordinateDimension(const GEOSGeometry *g) { return GEOSGeom_getCoordinateDimension_r(whole, g); }
int GEOSGeom_getXMin(const GEOSGeometry *g, double *value) { return GEOSGeom_getXMin_r(whole, g, value); }
int GEOSGeom_getYMin(const GEOSGeometry *g, double *value) { return GEOSGeom_getYMin_r(whole, g, value); }
int GEOSGeom_getXMax(const GEOSGeometry *g, double *value) { return GEOSGeom_getXMax_r(whole, g, value); }
int GEOSGeom_getYMax(const GEOSGeometry *g, double *value) { return GEOSGeom_getYMax_r(whole, g, value); }
int GEOSGeom_getExtent(const GEOSGeometry *g, double *xmin, double *ymin, double *xmax, double *ymax) {
    return GEOSGeom_getExtent_r(whole, g, xmin, ymin, xmax, ymax);
}
GEOSGeometry *GEOSGeomGetPointN(const GEOSGeometry *g, int n) { return GEOSGeomGetPointN_r(whole, g, n); }
GEOSGeometry *GEOSGeomGetStartPoint(const GEOSGeometry *g) { return GEOSGeomGetStartPoint_r(whole, g); }
GEOSGeometry *GEOSGeomGetEndPoint(const GEOSGeometry *g) { return GEOSGeomGetEndPoint_r(whole, g); }
char GEOSisEmpty(const GEOSGeometry *g) { return GEOSisEmpty_r(whole, g); }
char GEOSisRing(const GEOSGeometry *g) { return GEOSisRing_r(whole, g); }
char GEOSHasZ(const GEOSGeometry *g) { return GEOSHasZ_r(whole, g); }
char GEOSHasM(const GEOSGeometry *g) { return GEOSHasM_r(whole, g); }
char GEOSisClosed(const GEOSGeometry *g) { return GEOSisClosed_r(whole, g); }
void GEOSSetSRID(GEOSGeometry *g, int SRID) { GEOSSetSRID_r(whole, g, SRID); }
void GEOSGeom_setUserData(GEOSGeometry *g, void *userData) { GEOSGeom_setUserData_r(whole, g, userData); }
int GEOSNormalize(GEOSGeometry *g) { return GEOSNormalize_r(whole, g); }
int GEOSOrientPolygons(GEOSGeometry *g, int exteriorCW) { return GEOSOrientPolygons_r(whole, g, exteriorCW); }
char GEOSisSimple(const GEOSGeometry *g) { return GEOSisSimple_r(whole, g); }
char GEOSisSimpleDetail(const GEOSGeometry *g, int findAllLocations, GEOSGeometry **locations) {
    return GEOSisSimpleDetail_r(whole, g, findAllLocations, locations);
}
char GEOSisValid(const GEOSGeometry *g) { return GEOSisValid_r(whole, g); }
char *GEOSisValidReason(const GEOSGeometry *g) { return GEOSisValidReason_r(whole, g); }
char GEOSisValidDetail(const GEOSGeometry *g, int flags, char **reason, GEOSGeometry **location) {
    return GEOSisValidDetail_r(whole, g, flags, reason, location);
}
GEOSGeometry *GEOSMakeValid(const GEOSGeometry *g) { return GEOSMakeValid_r(whole, g); }
GEOSGeometry *GEOSMakeValidWithParams(const GEOSGeometry *g, const GEOSMakeValidParams *makeValidParams) {
    return GEOSMakeValidWithParams_r(whole, g, makeValidParams);
}
GEOSMakeValidParams *GEOSMakeValidParams_create(void) { return GEOSMakeValidParams_create_r(whole); }
void GEOSMakeValidParams_destroy(GEOSMakeValidParams *parms) { GEOSMakeValidParams_destroy_r(whole, parms); }
int GEOSMakeValidParams_setMethod(GEOSMakeValidParams *p, enum GEOSMakeValidMethods method) {
    return GEOSMakeValidParams_setMethod_r(whole, p, method);
}
int GEOSMakeValidParams_setKeepCollapsed(GEOSMakeValidParams *p, int keepCollapsed) {
    return GEOSMakeValidParams_setKeepCollapsed_r(whole, p, keepCollapsed);
}
int GEOSMinimumClearance(const GEOSGeometry *g, double *d) { return GEOSMinimumClearance_r(whole, g, d); }
GEOSGeometry *GEOSMinimumClearanceLine(const GEOSGeometry *g) { return GEOSMinimumClearanceLine_r(whole, g); }
GEOSGeometry *GEOSRemoveRepeatedPoints(const GEOSGeometry *g, double tolerance) { return GEOSRemoveRepeatedPoints_r(whole, g, tolerance); }
int GEOSArea(const GEOSGeometry *g, double *area) { return GEOSArea_r(whole, g, area); }
int GEOSLength(const GEOSGeometry *g, double *length) { return GEOSLength_r(whole, g, length); }
int GEOSGeomGetLength(const GEOSGeometry *g, double *length) { return GEOSGeomGetLength_r(whole, g, length); }
int GEOSDistance(const GEOSGeometry *g1, const GEOSGeometry *g2, double *dist) { return GEOSDistance_r(whole, g1, g2, dist); }
char GEOSDistanceWithin(const GEOSGeometry *g1, const GEOSGeometry *g2, double dist) { return GEOSDistanceWithin_r(whole, g1, g2, dist); }
int GEOSDistanceIndexed(const GEOSGeometry *g1, const GEOSGeometry *g2, double *dist) { return GEOSDistanceIndexed_r(whole, g1, g2, dist); }
GEOSCoordSequence *GEOSNearestPoints(const GEOSGeometry *g1, const GEOSGeometry *g2) { return GEOSNearestPoints_r(whole, g1, g2); }
int GEOSHausdorffDistance(const GEOSGeometry *g1, const GEOSGeometry *g2, double *dist) { return GEOSHausdorffDistance_r(whole, g1, g2, dist); }
int GEOSHausdorffDistanceDensify(const GEOSGeometry *g1, const GEOSGeometry *g2, double densifyFrac, double *dist) {
    return GEOSHausdorffDistanceDensify_r(whole, g1, g2, densifyFrac, dist);
}
int GEOSFrechetDistance(const GEOSGeometry *g1, const GEOSGeometry *g2, double *dist) { return GEOSFrechetDistance_r(whole, g1, g2, dist); }
int GEOSFrechetDistanceDensify(const GEOSGeometry *g1, const GEOSGeometry *g2, double densifyFrac, double *dist) {
    return GEOSFrechetDistanceDensify_r(whole, g1, g2, densifyFrac, dist);
}
double GEOSProject(const GEOSGeometry *line, const GEOSGeometry *point) { return GEOSProject_r(whole, line, point); }
GEOSGeometry *GEOSInterpolate(const GEOSGeometry *line, double d) { return GEOSInterpolate_r(whole, line, d); }
double GEOSProjectNormalized(const GEOSGeometry *line, const GEOSGeometry *point) { return GEOSProjectNormalized_r(whole, line, point); }
GEOSGeometry *GEOSInterpolateNormalized(const GEOSGeometry *line, double proportion) { return GEOSInterpolateNormalized_r(whole, line, proportion); }
GEOSGeometry *GEOSIntersection(const GEOSGeometry *g1, const GEOSGeometry *g2) { return GEOSIntersection_r(whole, g1, g2); }
GEOSGeometry *GEOSIntersectionPrec(const GEOSGeometry *g1, const GEOSGeometry *g2, double gridSize) {
    return GEOSIntersectionPrec_r(whole, g1, g2, gridSize);
}
GEOSGeometry *GEOSDifference(const GEOSGeometry *ga, const GEOSGeometry *gb) { return GEOSDifference_r(whole, ga, gb); }
GEOSGeometry *GEOSDifferencePrec(const GEOSGeometry *ga, const GEOSGeometry *gb, double gridSize) {
    return GEOSDifferencePrec_r(whole, ga, gb, gridSize);
}
GEOSGeometry *GEOSSymDifference(const GEOSGeometry *ga, const GEOSGeometry *gb) { return GEOSSymDifference_r(whole, ga, gb); }
GEOSGeometry *GEOSSymDifferencePrec(const GEOSGeometry *ga, const GEOSGeometry *gb, double gridSize) {
    return GEOSSymDifferencePrec_r(whole, ga, gb, gridSize);
}
GEOSGeometry *GEOSUnion(const GEOSGeometry *ga, const GEOSGeometry *gb) { return GEOSUnion_r(whole, ga, gb); }
GEOSGeometry *GEOSUnionPrec(const GEOSGeometry *ga, const GEOSGeometry *gb, double gridSize) { return GEOSUnionPrec_r(whole, ga, gb, gridSize); }
GEOSGeometry *GEOSUnaryUnion(const GEOSGeometry *g) { return GEOSUnaryUnion_r(whole, g); }
GEOSGeometry *GEOSUnaryUnionPrec(const GEOSGeometry *g, double gridSize) { return GEOSUnaryUnionPrec_r(whole, g, gridSize); }
GEOSGeometry *GEOSDisjointSubsetUnion(const GEOSGeometry *g) { return GEOSDisjointSubsetUnion_r(whole, g); }
GEOSGeometry *GEOSClipByRect(const GEOSGeometry *g, double xmin, double ymin, double xmax, double ymax) {
    return GEOSClipByRect_r(whole, g, xmin, ymin, xmax, ymax);
}
int GEOSGridIntersectionFractions(
    const GEOSGeometry *g, double xmin, double ymin, double xmax, double ymax, unsigned nx, unsigned ny, float *buf) {
    return GEOSGridIntersectionFractions_r(whole, g, xmin, ymin, xmax, ymax, nx, ny, buf);
}
GEOSGeometry *GEOSSharedPaths(const GEOSGeometry *g1, const GEOSGeometry *g2) { return GEOSSharedPaths_r(whole, g1, g2); }
GEOSClusterInfo *GEOSClusterDBSCAN(const GEOSGeometry *g, double eps, unsigned minPoints) { return GEOSClusterDBSCAN_r(whole, g, eps, minPoints); }
GEOSClusterInfo *GEOSClusterGeometryDistance(const GEOSGeometry *g, double d) { return GEOSClusterGeometryDistance_r(whole, g, d); }
GEOSClusterInfo *GEOSClusterGeometryIntersects(const GEOSGeometry *g) { return GEOSClusterGeometryIntersects_r(whole, g); }
GEOSClusterInfo *GEOSClusterEnvelopeDistance(const GEOSGeometry *g, double d) { return GEOSClusterEnvelopeDistance_r(whole, g, d); }
GEOSClusterInfo *GEOSClusterEnvelopeIntersects(const GEOSGeometry *g) { return GEOSClusterEnvelopeIntersects_r(whole, g); }
size_t GEOSClusterInfo_getNumClusters(const GEOSClusterInfo *clusters) { return GEOSClusterInfo_getNumClusters_r(whole, clusters); }
size_t GEOSClusterInfo_getClusterSize(const GEOSClusterInfo *clusters, size_t i) { return GEOSClusterInfo_getClusterSize_r(whole, clusters, i); }
size_t *GEOSClusterInfo_getClustersForInputs(const GEOSClusterInfo *clusters) { return GEOSClusterInfo_getClustersForInputs_r(whole, clusters); }
const size_t *GEOSClusterInfo_getInputsForClusterN(const GEOSClusterInfo *clusters, size_t i) {
    return GEOSClusterInfo_getInputsForClusterN_r(whole, clusters, i);
}
void GEOSClusterInfo_destroy(GEOSClusterInfo *clusters) { GEOSClusterInfo_destroy_r(whole, clusters); }
GEOSGeometry *GEOSBuffer(const GEOSGeometry *g, double width, int quadsegs) { return GEOSBuffer_r(whole, g, width, quadsegs); }
GEOSBufferParams *GEOSBufferParams_create(void) { return GEOSBufferParams_create_r(whole); }
void GEOSBufferParams_destroy(GEOSBufferParams *parms) { GEOSBufferParams_destroy_r(whole, parms); }
int GEOSBufferParams_setEndCapStyle(GEOSBufferParams *p, int style) { return GEOSBufferParams_setEndCapStyle_r(whole, p, style); }
int GEOSBufferParams_setJoinStyle(GEOSBufferParams *p, int joinStyle) { return GEOSBufferParams_setJoinStyle_r(whole, p, joinStyle); }
int GEOSBufferParams_setMitreLimit(GEOSBufferParams *p, double mitreLimit) { return GEOSBufferParams_setMitreLimit_r(whole, p, mitreLimit); }
int GEOSBufferParams_setQuadrantSegments(GEOSBufferParams *p, int quadSegs) { return GEOSBufferParams_setQuadrantSegments_r(whole, p, quadSegs); }
int GEOSBufferParams_setSingleSided(GEOSBufferParams *p, int singleSided) { return GEOSBufferParams_setSingleSided_r(whole, p, singleSided); }
GEOSGeometry *GEOSBufferWithParams(const GEOSGeometry *g, const GEOSBufferParams *p, double width) {
    return GEOSBufferWithParams_r(whole, g, p, width);
}
GEOSGeometry *GEOSBufferWithStyle(const GEOSGeometry *g, double width, int quadsegs, int endCapStyle, int joinStyle, double mitreLimit) {
    return GEOSBufferWithStyle_r(whole, g, width, quadsegs, endCapStyle, joinStyle, mitreLimit);
}
GEOSGeometry *GEOSOffsetCurve(const GEOSGeometry *g, double width, int quadsegs, int joinStyle, double mitreLimit) {
    return GEOSOffsetCurve_r(whole, g, width, quadsegs, joinStyle, mitreLimit);
}
GEOSGeometry *GEOSCoverageUnion(const GEOSGeometry *g) { return GEOSCoverageUnion_r(whole, g); }
int GEOSCoverageIsValid(const GEOSGeometry *input, double gapWidth, GEOSGeometry **invalidEdges) {
    return GEOSCoverageIsValid_r(whole, input, gapWidth, invalidEdges);
}
GEOSGeometry *GEOSCoverageSimplifyVW(const GEOSGeometry *input, double tolerance, int preserveBoundary) {
    return GEOSCoverageSimplifyVW_r(whole, input, tolerance, preserveBoundary);
}
GEOSCoverageCleanParams *GEOSCoverageCleanParams_create(void) { return GEOSCoverageCleanParams_create_r(whole); }
void GEOSCoverageCleanParams_destroy(GEOSCoverageCleanParams *params) { GEOSCoverageCleanParams_destroy_r(whole, params); }
int GEOSCoverageCleanParams_setSnappingDistance(GEOSCoverageCleanParams *params, double snappingDistance) {
    return GEOSCoverageCleanParams_setSnappingDistance_r(whole, params, snappingDistance);
}
int GEOSCoverageCleanParams_setGapMaximumWidth(GEOSCoverageCleanParams *params, double gapMaximumWidth) {
    return GEOSCoverageCleanParams_setGapMaximumWidth_r(whole, params, gapMaximumWidth);
}
int GEOSCoverageCleanParams_setOverlapMergeStrategy(GEOSCoverageCleanParams *params, int overlapMergeStrategy) {
    return GEOSCoverageCleanParams_setOverlapMergeStrategy_r(whole, params, overlapMergeStrategy);
}
GEOSGeometry *GEOSCoverageCleanWithParams(const GEOSGeometry *input, const GEOSCoverageCleanParams *params) {
    return GEOSCoverageCleanWithParams_r(whole, input, params);
}
GEOSGeometry *GEOSCoverageClean(const GEOSGeometry *input) { return GEOSCoverageClean_r(whole, input); }
GEOSGeometry *GEOSEnvelope(const GEOSGeometry *g) { return GEOSEnvelope_r(whole, g); }
GEOSGeometry *GEOSBoundary(const GEOSGeometry *g) { return GEOSBoundary_r(whole, g); }
GEOSGeometry *GEOSConvexHull(const GEOSGeometry *g) { return GEOSConvexHull_r(whole, g); }
GEOSGeometry *GEOSConcaveHull(const GEOSGeometry *g, double ratio, unsigned int allowHoles) { return GEOSConcaveHull_r(whole, g, ratio, allowHoles); }
GEOSGeometry *GEOSConcaveHullByLength(const GEOSGeometry *g, double length, unsigned int allowHoles) {
    return GEOSConcaveHullByLength_r(whole, g, length, allowHoles);
}
GEOSGeometry *GEOSConcaveHullOfPolygons(const GEOSGeometry *g, double lengthRatio, unsigned int isTight, unsigned int isHolesAllowed) {
    return GEOSConcaveHullOfPolygons_r(whole, g, lengthRatio, isTight, isHolesAllowed);
}
GEOSGeometry *GEOSPolygonHullSimplify(const GEOSGeometry *g, unsigned int isOuter, double vertexNumFraction) {
    return GEOSPolygonHullSimplify_r(whole, g, isOuter, vertexNumFraction);
}
GEOSGeometry *GEOSPolygonHullSimplifyMode(const GEOSGeometry *g, unsigned int isOuter, unsigned int parameterMode, double parameter) {
    return GEOSPolygonHullSimplifyMode_r(whole, g, isOuter, parameterMode, parameter);
}
GEOSGeometry *GEOSMinimumRotatedRectangle(const GEOSGeometry *g) { return GEOSMinimumRotatedRectangle_r(whole, g); }
GEOSGeometry *GEOSMaximumInscribedCircle(const GEOSGeometry *g, double tolerance) { return GEOSMaximumInscribedCircle_r(whole, g, tolerance); }
GEOSGeometry *GEOSLargestEmptyCircle(const GEOSGeometry *obstacles, const GEOSGeometry *boundary, double tolerance) {
    return GEOSLargestEmptyCircle_r(whole, obstacles, boundary, tolerance);
}
GEOSGeometry *GEOSMinimumWidth(const GEOSGeometry *g) { return GEOSMinimumWidth_r(whole, g); }
GEOSGeometry *GEOSPointOnSurface(const GEOSGeometry *g) { return GEOSPointOnSurface_r(whole, g); }
GEOSGeometry *GEOSGetCentroid(const GEOSGeometry *g) { return GEOSGetCentroid_r(whole, g); }
GEOSGeometry *GEOSMinimumBoundingCircle(const GEOSGeometry *g, double *radius, GEOSGeometry **center) {
    return GEOSMinimumBoundingCircle_r(whole, g, radius, center);
}
GEOSGeometry *GEOSDelaunayTriangulation(const GEOSGeometry *g, double tolerance, int onlyEdges) {
    return GEOSDelaunayTriangulation_r(whole, g, tolerance, onlyEdges);
}
GEOSGeometry *GEOSConstrainedDelaunayTriangulation(const GEOSGeometry *g) { return GEOSConstrainedDelaunayTriangulation_r(whole, g); }
GEOSGeometry *GEOSVoronoiDiagram(const GEOSGeometry *g, const GEOSGeometry *env, double tolerance, int flags) {
    return GEOSVoronoiDiagram_r(whole, g, env, tolerance, flags);
}
GEOSGeometry *GEOSNode(const GEOSGeometry *g) { return GEOSNode_r(whole, g); }
GEOSGeometry *GEOSPolygonize(const GEOSGeometry *const geoms[], unsigned int ngeoms) { return GEOSPolygonize_r(whole, geoms, ngeoms); }
GEOSGeometry *GEOSPolygonize_valid(const GEOSGeometry *const geoms[], unsigned int ngeoms) { return GEOSPolygonize_valid_r(whole, geoms, ngeoms); }
GEOSGeometry *GEOSPolygonizer_getCutEdges(const GEOSGeometry *const geoms[], unsigned int ngeoms) {
    return GEOSPolygonizer_getCutEdges_r(whole, geoms, ngeoms);
}
GEOSGeometry *GEOSPolygonize_full(const GEOSGeometry *input, GEOSGeometry **cuts, GEOSGeometry **dangles, GEOSGeometry **invalid) {
    return GEOSPolygonize_full_r(whole, input, cuts, dangles, invalid);
}
GEOSGeometry *GEOSBuildArea(const GEOSGeometry *g) { return GEOSBuildArea_r(whole, g); }
GEOSGeometry *GEOSDensify(const GEOSGeometry *g, double tolerance) { return GEOSDensify_r(whole, g, tolerance); }
GEOSGeometry *GEOSLineMerge(const GEOSGeometry *g) { return GEOSLineMerge_r(whole, g); }
GEOSGeometry *GEOSLineMergeDirected(const GEOSGeometry *g) { return GEOSLineMergeDirected_r(whole, g); }
GEOSGeometry *GEOSLineSubstring(const GEOSGeometry *g, double start_fraction, double end_fraction) {
    return GEOSLineSubstring_r(whole, g, start_fraction, end_fraction);
}
GEOSGeometry *GEOSReverse(const GEOSGeometry *g) { return GEOSReverse_r(whole, g); }
GEOSGeometry *GEOSSimplify(const GEOSGeometry *g, double tolerance) { return GEOSSimplify_r(whole, g, tolerance); }
GEOSGeometry *GEOSTopologyPreserveSimplify(const GEOSGeometry *g, double tolerance) { return GEOSTopologyPreserveSimplify_r(whole, g, tolerance); }
GEOSGeometry *GEOSGeom_extractUniquePoints(const GEOSGeometry *g) { return GEOSGeom_extractUniquePoints_r(whole, g); }
int GEOSHilbertCode(const GEOSGeometry *geom, const GEOSGeometry *extent, unsigned int level, unsigned int *code) {
    return GEOSHilbertCode_r(whole, geom, extent, level, code);
}
GEOSGeometry *GEOSGeom_transformXY(const GEOSGeometry *g, GEOSTransformXYCallback callback, void *userdata) {
    return GEOSGeom_transformXY_r(whole, g, callback, userdata);
}
GEOSGeometry *GEOSGeom_transformXYZ(const GEOSGeometry *g, GEOSTransformXYZCallback callback, void *userdata) {
    return GEOSGeom_transformXYZ_r(whole, g, callback, userdata);
}
GEOSGeometry *GEOSSnap(const GEOSGeometry *input, const GEOSGeometry *snap_target, double tolerance) {
    return GEOSSnap_r(whole, input, snap_target, tolerance);
}
GEOSGeometry *GEOSGeom_setPrecision(const GEOSGeometry *g, double gridSize, int flags) { return GEOSGeom_setPrecision_r(whole, g, gridSize, flags); }
char GEOSDisjoint(const GEOSGeometry *g1, const GEOSGeometry *g2) { return GEOSDisjoint_r(whole, g1, g2); }
char GEOSTouches(const GEOSGeometry *g1, const GEOSGeometry *g2) { return GEOSTouches_r(whole, g1, g2); }
char GEOSIntersects(const GEOSGeometry *g1, const GEOSGeometry *g2) { return GEOSIntersects_r(whole, g1, g2); }
char GEOSCrosses(const GEOSGeometry *g1, const GEOSGeometry *g2) { return GEOSCrosses_r(whole, g1, g2); }
char GEOSWithin(const GEOSGeometry *g1, const GEOSGeometry *g2) { return GEOSWithin_r(whole, g1, g2); }
char GEOSContains(const GEOSGeometry *g1, const GEOSGeometry *g2) { return GEOSContains_r(whole, g1, g2); }
char GEOSOverlaps(const GEOSGeometry *g1, const GEOSGeometry *g2) { return GEOSOverlaps_r(whole, g1, g2); }
char GEOSEquals(const GEOSGeometry *g1, const GEOSGeometry *g2) { return GEOSEquals_r(whole, g1, g2); }
char GEOSCovers(const GEOSGeometry *g1, const GEOSGeometry *g2) { return GEOSCovers_r(whole, g1, g2); }
char GEOSCoveredBy(const GEOSGeometry *g1, const GEOSGeometry *g2) { return GEOSCoveredBy_r(whole, g1, g2); }
char GEOSEqualsExact(const GEOSGeometry *g1, const GEOSGeometry *g2, double tolerance) { return GEOSEqualsExact_r(whole, g1, g2, tolerance); }
char GEOSEqualsIdentical(const GEOSGeometry *g1, const GEOSGeometry *g2) { return GEOSEqualsIdentical_r(whole, g1, g2); }
char GEOSRelatePattern(const GEOSGeometry *g1, const GEOSGeometry *g2, const char *imPattern) { return GEOSRelatePattern_r(whole, g1, g2, imPattern); }
char *GEOSRelate(const GEOSGeometry *g1, const GEOSGeometry *g2) { return GEOSRelate_r(whole, g1, g2); }
char GEOSRelatePatternMatch(const char *intMatrix, const char *imPattern) { return GEOSRelatePatternMatch_r(whole, intMatrix, imPattern); }
char *GEOSRelateBoundaryNodeRule(const GEOSGeometry *g1, const GEOSGeometry *g2, int bnr) { return GEOSRelateBoundaryNodeRule_r(whole, g1, g2, bnr); }
const GEOSPreparedGeometry *GEOSPrepare(const GEOSGeometry *g) { return GEOSPrepare_r(whole, g); }
void GEOSPreparedGeom_destroy(const GEOSPreparedGeometry *g) { GEOSPreparedGeom_destroy_r(whole, g); }
char GEOSPreparedContains(const GEOSPreparedGeometry *pg1, const GEOSGeometry *g2) { return GEOSPreparedContains_r(whole, pg1, g2); }
char GEOSPreparedContainsXY(const GEOSPreparedGeometry *pg1, double x, double y) { return GEOSPreparedContainsXY_r(whole, pg1, x, y); }
char GEOSPreparedContainsProperly(const GEOSPreparedGeometry *pg1, const GEOSGeometry *g2) { return GEOSPreparedContainsProperly_r(whole, pg1, g2); }
char GEOSPreparedCoveredBy(const GEOSPreparedGeometry *pg1, const GEOSGeometry *g2) { return GEOSPreparedCoveredBy_r(whole, pg1, g2); }
char GEOSPreparedCovers(const GEOSPreparedGeometry *pg1, const GEOSGeometry *g2) { return GEOSPreparedCovers_r(whole, pg1, g2); }
char GEOSPreparedCrosses(const GEOSPreparedGeometry *pg1, const GEOSGeometry *g2) { return GEOSPreparedCrosses_r(whole, pg1, g2); }
char GEOSPreparedDisjoint(const GEOSPreparedGeometry *pg1, const GEOSGeometry *g2) { return GEOSPreparedDisjoint_r(whole, pg1, g2); }
char GEOSPreparedIntersects(const GEOSPreparedGeometry *pg1, const GEOSGeometry *g2) { return GEOSPreparedIntersects_r(whole, pg1, g2); }
char GEOSPreparedIntersectsXY(const GEOSPreparedGeometry *pg1, double x, double y) { return GEOSPreparedIntersectsXY_r(whole, pg1, x, y); }
char GEOSPreparedOverlaps(const GEOSPreparedGeometry *pg1, const GEOSGeometry *g2) { return GEOSPreparedOverlaps_r(whole, pg1, g2); }
char GEOSPreparedTouches(const GEOSPreparedGeometry *pg1, const GEOSGeometry *g2) { return GEOSPreparedTouches_r(whole, pg1, g2); }
char GEOSPreparedWithin(const GEOSPreparedGeometry *pg1, const GEOSGeometry *g2) { return GEOSPreparedWithin_r(whole, pg1, g2); }
char *GEOSPreparedRelate(const GEOSPreparedGeometry *pg1, const GEOSGeometry *g2) { return GEOSPreparedRelate_r(whole, pg1, g2); }
char GEOSPreparedRelatePattern(const GEOSPreparedGeometry *pg1, const GEOSGeometry *g2, const char *imPattern) {
    return GEOSPreparedRelatePattern_r(whole, pg1, g2, imPattern);
}
GEOSCoordSequence *GEOSPreparedNearestPoints(const GEOSPreparedGeometry *pg1, const GEOSGeometry *g2) {
    return GEOSPreparedNearestPoints_r(whole, pg1, g2);
}
int GEOSPreparedDistance(const GEOSPreparedGeometry *pg1, const GEOSGeometry *g2, double *dist) { return GEOSPreparedDistance_r(whole, pg1, g2, dist); }
char GEOSPreparedDistanceWithin(const GEOSPreparedGeometry *pg1, const GEOSGeometry *g2, double dist) {
    return GEOSPreparedDistanceWithin_r(whole, pg1, g2, dist);
}
GEOSSTRtree *GEOSSTRtree_create(size_t nodeCapacity) { return GEOSSTRtree_create_r(whole, nodeCapacity); }
int GEOSSTRtree_build(GEOSSTRtree *tree) { return GEOSSTRtree_build_r(whole, tree); }
void GEOSSTRtree_insert(GEOSSTRtree *tree, const GEOSGeometry *g, void *item) { GEOSSTRtree_insert_r(whole, tree, g, item); }
void GEOSSTRtree_query(GEOSSTRtree *tree, const GEOSGeometry *g, GEOSQueryCallback callback, void *userdata) {
    GEOSSTRtree_query_r(whole, tree, g, callback, userdata);
}
const GEOSGeometry *GEOSSTRtree_nearest(GEOSSTRtree *tree, const GEOSGeometry *geom) { return GEOSSTRtree_nearest_r(whole, tree, geom); }
const void *GEOSSTRtree_nearest_generic(
    GEOSSTRtree *tree, const void *item, const GEOSGeometry *itemEnvelope, GEOSDistanceCallback distancefn, void *userdata) {
    return GEOSSTRtree_nearest_generic_r(whole, tree, item, itemEnvelope, distancefn, userdata);
}
void GEOSSTRtree_iterate(GEOSSTRtree *tree, GEOSQueryCallback callback, void *userdata) { GEOSSTRtree_iterate_r(whole, tree, callback, userdata); }
char GEOSSTRtree_remove(GEOSSTRtree *tree, const GEOSGeometry *g, void *item) { return GEOSSTRtree_remove_r(whole, tree, g, item); }
void GEOSSTRtree_destroy(GEOSSTRtree *tree) { GEOSSTRtree_destroy_r(whole, tree); }
int GEOSSegmentIntersection(
    double ax0, double ay0, double ax1, double ay1, double bx0, double by0, double bx1, double by1, double *cx, double *cy) {
    return GEOSSegmentIntersection_r(whole, ax0, ay0, ax1, ay1, bx0, by0, bx1, by1, cx, cy);
}
int GEOSOrientationIndex(double Ax, double Ay, double Bx, double By, double Px, double Py) {
    return GEOSOrientationIndex_r(whole, Ax, Ay, Bx, By, Px, Py);
}
GEOSWKTReader *GEOSWKTReader_create(void) { return GEOSWKTReader_create_r(whole); }
void GEOSWKTReader_destroy(GEOSWKTReader *reader) { GEOSWKTReader_destroy_r(whole, reader); }
GEOSGeometry *GEOSWKTReader_read(GEOSWKTReader *reader, const char *wkt) { return GEOSWKTReader_read_r(whole, reader, wkt); }
void GEOSWKTReader_setFixStructure(GEOSWKTReader *reader, char doFix) { GEOSWKTReader_setFixStructure_r(whole, reader, doFix); }
GEOSWKTWriter *GEOSWKTWriter_create(void) { return GEOSWKTWriter_create_r(whole); }
void GEOSWKTWriter_destroy(GEOSWKTWriter *writer) { GEOSWKTWriter_destroy_r(whole, writer); }
char *GEOSWKTWriter_write(GEOSWKTWriter *writer, const GEOSGeometry *g) { return GEOSWKTWriter_write_r(whole, writer, g); }
void GEOSWKTWriter_setTrim(GEOSWKTWriter *writer, char trim) { GEOSWKTWriter_setTrim_r(whole, writer, trim); }
void GEOSWKTWriter_setRoundingPrecision(GEOSWKTWriter *writer, int precision) { GEOSWKTWriter_setRoundingPrecision_r(whole, writer, precision); }
void GEOSWKTWriter_setOutputDimension(GEOSWKTWriter *writer, int dim) { GEOSWKTWriter_setOutputDimension_r(whole, writer, dim); }
int GEOSWKTWriter_getOutputDimension(GEOSWKTWriter *writer) { return GEOSWKTWriter_getOutputDimension_r(whole, writer); }
void GEOSWKTWriter_setOld3D(GEOSWKTWriter *writer, int useOld3D) { GEOSWKTWriter_setOld3D_r(whole, writer, useOld3D); }
GEOSWKBReader *GEOSWKBReader_create(void) { return GEOSWKBReader_create_r(whole); }
void GEOSWKBReader_destroy(GEOSWKBReader *reader) { GEOSWKBReader_destroy_r(whole, reader); }
void GEOSWKBReader_setFixStructure(GEOSWKBReader *reader, char doFix) { GEOSWKBReader_setFixStructure_r(whole, reader, doFix); }
GEOSGeometry *GEOSWKBReader_read(GEOSWKBReader *reader, const unsigned char *wkb, size_t size) {
    return GEOSWKBReader_read_r(whole, reader, wkb, size);
}
GEOSGeometry *GEOSWKBReader_readHEX(GEOSWKBReader *reader, const unsigned char *hex, size_t size) {
    return GEOSWKBReader_readHEX_r(whole, reader, hex, size);
}
GEOSWKBWriter *GEOSWKBWriter_create(void) { return GEOSWKBWriter_create_r(whole); }
void GEOSWKBWriter_destroy(GEOSWKBWriter *writer) { GEOSWKBWriter_destroy_r(whole, writer); }
unsigned char *GEOSWKBWriter_write(GEOSWKBWriter *writer, const GEOSGeometry *g, size_t *size) { return GEOSWKBWriter_write_r(whole, writer, g, size); }
unsigned char *GEOSWKBWriter_writeHEX(GEOSWKBWriter *writer, const GEOSGeometry *g, size_t *size) {
    return GEOSWKBWriter_writeHEX_r(whole, writer, g, size);
}
int GEOSWKBWriter_getOutputDimension(const GEOSWKBWriter *writer) { return GEOSWKBWriter_getOutputDimension_r(whole, writer); }
void GEOSWKBWriter_setOutputDimension(GEOSWKBWriter *writer, int newDimension) { GEOSWKBWriter_setOutputDimension_r(whole, writer, newDimension); }
int GEOSWKBWriter_getByteOrder(const GEOSWKBWriter *writer) { return GEOSWKBWriter_getByteOrder_r(whole, writer); }
void GEOSWKBWriter_setByteOrder(GEOSWKBWriter *writer, int byteOrder) { GEOSWKBWriter_setByteOrder_r(whole, writer, byteOrder); }
int GEOSWKBWriter_getFlavor(const GEOSWKBWriter *writer) { return GEOSWKBWriter_getFlavor_r(whole, writer); }
void GEOSWKBWriter_setFlavor(GEOSWKBWriter *writer, int flavor) { GEOSWKBWriter_setFlavor_r(whole, writer, flavor); }
char GEOSWKBWriter_getIncludeSRID(const GEOSWKBWriter *writer) { return GEOSWKBWriter_getIncludeSRID_r(whole, writer); }
void GEOSWKBWriter_setIncludeSRID(GEOSWKBWriter *writer, const char writeSRID) { GEOSWKBWriter_setIncludeSRID_r(whole, writer, writeSRID); }
GEOSGeoJSONReader *GEOSGeoJSONReader_create(void) { return GEOSGeoJSONReader_create_r(whole); }
void GEOSGeoJSONReader_destroy(GEOSGeoJSONReader *reader) { GEOSGeoJSONReader_destroy_r(whole, reader); }
GEOSGeometry *GEOSGeoJSONReader_readGeometry(GEOSGeoJSONReader *reader, const char *geojson) {
    return GEOSGeoJSONReader_readGeometry_r(whole, reader, geojson);
}
GEOSGeoJSONWriter *GEOSGeoJSONWriter_create(void) { return GEOSGeoJSONWriter_create_r(whole); }
void GEOSGeoJSONWriter_destroy(GEOSGeoJSONWriter *writer) { GEOSGeoJSONWriter_destroy_r(whole, writer); }
char *GEOSGeoJSONWriter_writeGeometry(GEOSGeoJSONWriter *writer, const GEOSGeometry *g, int indent) {
    return GEOSGeoJSONWriter_writeGeometry_r(whole, writer, g, indent);
}
void GEOSGeoJSONWriter_setOutputDimension(GEOSGeoJSONWriter *writer, int dim) { GEOSGeoJSONWriter_setOutputDimension_r(whole, writer, dim); }
int GEOSGeoJSONWriter_getOutputDimension(GEOSGeoJSONWriter *writer) { return GEOSGeoJSONWriter_getOutputDimension_r(whole, writer); }
GEOSGeometry *GEOSSingleSidedBuffer(const GEOSGeometry *g, double width, int quadsegs, int joinStyle, double mitreLimit, int leftSide) {
    return GEOSSingleSidedBuffer_r(whole, g, width, quadsegs, joinStyle, mitreLimit, leftSide);
}
GEOSGeometry *GEOSGeomFromWKT(const char *wkt) { return GEOSGeomFromWKT_r(whole, wkt); }
char *GEOSGeomToWKT(const GEOSGeometry *g) { return GEOSGeomToWKT_r(whole, g); }
int GEOS_getWKBOutputDims(void) { return GEOS_getWKBOutputDims_r(whole); }
int GEOS_setWKBOutputDims(int newDims) { return GEOS_setWKBOutputDims_r(whole, newDims); }
int GEOS_getWKBByteOrder(void) { return GEOS_getWKBByteOrder_r(whole); }
int GEOS_setWKBByteOrder(int byteOrder) { return GEOS_setWKBByteOrder_r(whole, byteOrder); }
GEOSGeometry *GEOSGeomFromWKB_buf(const unsigned char *wkb, size_t size) { return GEOSGeomFromWKB_buf_r(whole, wkb, size); }
unsigned char *GEOSGeomToWKB_buf(const GEOSGeometry *g, size_t *size) { return GEOSGeomToWKB_buf_r(whole, g, size); }
GEOSGeometry *GEOSGeomFromHEX_buf(const unsigned char *hex, size_t size) { return GEOSGeomFromHEX_buf_r(whole, hex, size); }
unsigned char *GEOSGeomToHEX_buf(const GEOSGeometry *g, size_t *size) { return GEOSGeomToHEX_buf_r(whole, g, size); }
GEOSGeometry *GEOSUnionCascaded(const GEOSGeometry *g) { return GEOSUnionCascaded_r(whole, g); }
