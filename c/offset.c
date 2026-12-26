// Buffers, and the lines beside a line.
#include "answer.h"
#include "overlay.h"

uint64_t geos_buffer(
    SHAPE_TYPES, double distance, uint64_t quarter, uint32_t cap, uint32_t join, double mitre_limit, uint32_t is_single_sided, uint64_t to
);

typedef struct GEOSBufParams_t { int cap, join, quarter, single_sided; double mitre_limit; } GEOSBufferParams;

API GEOSBufferParams *GEOSBufferParams_create_r(H h) {
    (void)h;
    GEOSBufferParams *p = room(sizeof *p);
    *p = (GEOSBufferParams){ .cap = 1, .join = 1, .quarter = 8, .single_sided = 0, .mitre_limit = 5 };
    return p;
}
API void GEOSBufferParams_destroy_r(H h, GEOSBufferParams *p) { (void)h; free(p); }

static bool is_style(H h, int style, const char *name) {
    if (style >= 1 && style <= 3) return true;
    fail(h, "IllegalArgumentException: Invalid buffer %s style", name);
    return false;
}
API int GEOSBufferParams_setEndCapStyle_r(H h, GEOSBufferParams *p, int style) {
    if (!is_style(h, style, "endCap")) return 0;
    p->cap = style;
    return 1;
}
API int GEOSBufferParams_setJoinStyle_r(H h, GEOSBufferParams *p, int style) {
    if (!is_style(h, style, "join")) return 0;
    p->join = style;
    return 1;
}
API int GEOSBufferParams_setMitreLimit_r(H h, GEOSBufferParams *p, double limit) { (void)h; p->mitre_limit = limit; return 1; }
API int GEOSBufferParams_setQuadrantSegments_r(H h, GEOSBufferParams *p, int quarter) { (void)h; p->quarter = quarter; return 1; }
API int GEOSBufferParams_setSingleSided_r(H h, GEOSBufferParams *p, int single_sided) { (void)h; p->single_sided = single_sided; return 1; }

enum { QUARTER_MAX = 100000 };

static GEOSBufferParams settled(GEOSBufferParams p) {
    // Fewer than one edge to a quarter asks for corners of another kind.
    if (p.quarter == 0) p.join = 3;
    if (p.quarter < 0) { p.join = 2; p.mitre_limit = -(double)p.quarter; }
    if (p.quarter <= 0) p.quarter = 1;
    if (p.quarter > QUARTER_MAX) p.quarter = QUARTER_MAX;
    return p;
}

static Geom *buffer(H h, const Geom *g, double distance, GEOSBufferParams p) {
    if (isnan(distance)) { fail(h, "IllegalArgumentException: Buffer distance is not a number"); return NULL; }
    p = settled(p);
    Answer answer = { 0 };
    const Shape *shape = shape_of(g);
    if (shape->finite && shape->dimension >= 0 && isfinite(distance)) {
        uint64_t done;
        QUIETLY(done = unless_stopped(h, geos_buffer(SHAPE(shape), distance, (uint64_t)p.quarter, (uint32_t)p.cap, (uint32_t)p.join, p.mitre_limit, p.single_sided != 0, TO(&answer))));
        if (done != 1) {
            if (!trapped(h)) fail(h, "TopologyException: found non-noded intersection");
            bag_drop(&answer.areas);
            return NULL;
        }
    }
    answer.areas.srid = g->srid;
    return bag_close(&answer.areas, POLYGON);
}

API Geom *GEOSBufferWithParams_r(H h, const Geom *g, const GEOSBufferParams *p, double distance) { NO_CURVES(h, g, NULL); return on_grid_of(g, buffer(h, g, distance, *p)); }
API Geom *GEOSBufferWithStyle_r(H h, const Geom *g, double distance, int quarter, int cap, int join, double mitre_limit) {
    NO_CURVES(h, g, NULL);
    if (!is_style(h, cap, "endCap") || !is_style(h, join, "join")) return NULL;
    return on_grid_of(g, buffer(h, g, distance, (GEOSBufferParams){ .cap = cap, .join = join, .quarter = quarter, .mitre_limit = mitre_limit }));
}
API Geom *GEOSBuffer_r(H h, const Geom *g, double distance, int quarter) { NO_CURVES(h, g, NULL); return GEOSBufferWithStyle_r(h, g, distance, quarter, 1, 1, 5); }

uint64_t geos_offset_curve(const double *, size_t, double distance, uint64_t quarter, uint32_t join, double mitre_limit, uint64_t to);

static Geom *line_like(const Geom *g) {
    Geom *line = leaf_new(LINE, g->count, g->has_z, g->has_m);
    memcpy(line->xy, g->xy, g->count * sizeof(Point));
    if (g->z) memcpy(line->z, g->z, g->count * sizeof(double));
    if (g->m) memcpy(line->m, g->m, g->count * sizeof(double));
    return line;
}

static bool add_offset(H h, const Geom *g, double distance, GEOSBufferParams p, Answer *answer) {
    if (g->type == POLYGON) {
        if (is_empty(g)) return true;
        p.cap = 2;
        Geom *around = buffer(h, g, distance, p);
        if (!around) return false;
        uint32_t count = around->type == MULTIPOLYGON ? around->parts : 1;
        for (uint32_t i = 0; i < count; i++) {
            const Geom *polygon = around->type == MULTIPOLYGON ? around->children[i] : around;
            for (uint32_t r = 0; polygon->count && r < polygon->parts; r++) bag_add(&answer->lines, line_like(&polygon->rings[r]));
        }
        geom_free(around);
        return true;
    }
    if (g->type == LINE || g->type == RING) {
        if (g->count < 2 || !is_finite(g)) return true;
        if (distance == 0) { bag_add(&answer->lines, line_like(g)); return true; }
        p = settled(p);
        uint64_t done;
        QUIETLY(done = geos_offset_curve(g->xy, g->count, distance, (uint64_t)p.quarter, (uint32_t)p.join, p.mitre_limit, TO(answer)));
        if (done == 1) return true;
        if (!trapped(h)) fail(h, "TopologyException: found non-noded intersection");
        return false;
    }
    if (is_collection(g)) for (uint32_t i = 0; i < g->parts; i++) if (!add_offset(h, g->children[i], distance, p, answer)) return false;
    return true;
}

API Geom *GEOSOffsetCurve_r(H h, const Geom *g, double distance, int quarter, int join, double mitre_limit) {
    NO_CURVES(h, g, NULL);
    if (!is_style(h, join, "join")) return NULL;
    if (!isfinite(distance)) { fail(h, "IllegalArgumentException: OffsetCurve distance must be a finite value"); return NULL; }
    Answer answer = { 0 };
    if (!add_offset(h, g, distance, (GEOSBufferParams){ .cap = 2, .join = join, .quarter = quarter, .mitre_limit = mitre_limit }, &answer)) {
        bag_drop(&answer.lines);
        return NULL;
    }
    answer.lines.srid = g->srid;
    return bag_close(&answer.lines, LINE);
}
API Geom *GEOSSingleSidedBuffer_r(H h, const Geom *g, double distance, int quarter, int join, double mitre_limit, int left) {
    NO_CURVES(h, g, NULL);
    return GEOSOffsetCurve_r(h, g, left ? distance : -distance, quarter, join, mitre_limit);
}
