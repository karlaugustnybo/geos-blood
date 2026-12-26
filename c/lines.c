// Lines clipped, joined, cut out and snapped, and small questions about segments.
#include "geos.h"
#include "answer.h"
#include "heights.h"

uint64_t geos_clip(LAYER_TYPES, LAYER_TYPES, const Box *bounds, size_t, const Box *window, size_t, uint64_t to);
uint64_t geos_merge_lines(const double *, size_t, const uint64_t *, size_t, const uint64_t *, size_t, uint32_t directed, uint64_t *, size_t, uint64_t *, size_t);
uint64_t geos_snap(const Point *, size_t, const Point *, size_t, double, uint64_t *, size_t);
uint64_t geos_segment_meeting(const Point *, size_t, Point *, size_t);
uint64_t geos_side(const Point *, size_t);
uint64_t geos_hilbert(uint64_t column, uint64_t row);
uint64_t geos_edges_at(LAYER_TYPES, const Box *, size_t, double x, double y, double reach, uint64_t *, size_t);

API Geom *GEOSMakeValid_r(H h, const Geom *g);

API Geom *GEOSClipByRect_r(H h, const Geom *g, double min_x, double min_y, double max_x, double max_y) {
    NO_CURVES(h, g, NULL);
    if (!(min_x < max_x) || !(min_y < max_y)) { fail(h, "IllegalArgumentException: Clipping rectangle must be non-empty"); return NULL; }
    Box window = { min_x, min_y, max_x, max_y };
    const Shape *shape = shape_of(g);
    Answer answer = { 0 };
    if (shape->dimension > 0 && boxes_meet(shape->box, window)) {
        uint64_t done = geos_clip(LAYER(shape->lines), LAYER(shape->areas), &shape->box, 1, &window, 1, TO(&answer));
        if (done != 1) {
            bool is_broken = trapped(h);
            bag_drop(&answer.areas); bag_drop(&answer.lines);
            if (is_broken) return NULL;
            // Polygons that cross themselves have no inside to clip until they are repaired.
            Geom *right = is_valid(g) ? NULL : GEOSMakeValid_r(h, g);
            if (!right) { fail(h, "TopologyException: side location conflict. This can occur if the input geometry is invalid."); return NULL; }
            Geom *made = GEOSClipByRect_r(h, right, min_x, min_y, max_x, max_y);
            geom_free(right);
            return made;
        }
    }
    for (uint32_t i = 0; i < answer.lines.count; i++) bag_add(&answer.areas, answer.lines.items[i]);
    free(answer.lines.items);
    const Point *dots = (const Point *)shape->dots.points;
    for (size_t i = 0; i < shape->dots.point_count; i++) {
        if (!(dots[i].x > min_x && dots[i].x < max_x && dots[i].y > min_y && dots[i].y < max_y)) continue;
        Geom *dot = leaf_new(POINT, 1, false, false);
        memcpy(dot->xy, &dots[i], sizeof(Point));
        bag_add(&answer.areas, dot);
    }
    answer.areas.srid = g->srid;
    return with_heights(bag_close(&answer.areas, COLLECTION), &g, 1, true);
}

/// The lines of a geometry, those around its polygons too, that are not of a single point.
typedef struct { const Geom **items; size_t count, room, points; } Tracks;

static void collect_tracks(const Geom *g, Tracks *tracks) {
    if (is_collection(g)) { for (uint32_t i = 0; i < g->parts; i++) collect_tracks(g->children[i], tracks); return; }
    if (g->type == POLYGON) { for (uint32_t i = 0; g->count && i < g->parts; i++) collect_tracks(&g->rings[i], tracks); return; }
    if (g->type != LINE && g->type != RING) return;
    const Point *points = (const Point *)g->xy;
    uint32_t i = 1;
    while (i < g->count && points[i].x == points[0].x && points[i].y == points[0].y) i++;
    if (i >= g->count) return;
    if (tracks->count == tracks->room) {
        tracks->room = tracks->room ? 2 * tracks->room : 8;
        tracks->items = realloc(tracks->items, tracks->room * sizeof *tracks->items);
        if (!tracks->items) abort();
    }
    tracks->items[tracks->count++] = g;
    tracks->points += g->count;
}

static bool same_place(const double *a, const double *b) { return a[0] == b[0] && a[1] == b[1]; }

/// Append a line to one with room for it, without repeats of points, from its end to its start if `backwards`.
static void append_track(Geom *line, const Geom *track, bool backwards) {
    for (uint32_t i = 0; i < track->count; i++) {
        uint32_t from = backwards ? track->count - 1 - i : i, at = line->count;
        if (at && same_place(line->xy + 2 * (at - 1), track->xy + 2 * from)) continue;
        memcpy(line->xy + 2 * at, track->xy + 2 * from, sizeof(Point));
        if (line->z) line->z[at] = track->z ? track->z[from] : NAN;
        if (line->m) line->m[at] = track->m ? track->m[from] : NAN;
        line->count++;
    }
}

static Geom *merge(H h, const Geom *g, bool directed) {
    Tracks tracks = { 0 };
    collect_tracks(g, &tracks);
    Bag lines = { .srid = g->srid };
    size_t count = tracks.count;
    if (count) {
        // Joining asks only for the first and last edge of each line.
        Point *points = room(4 * count * sizeof *points);
        uint64_t *rings = room((count + 1) * sizeof *rings), all[2] = { 0, count };
        uint64_t *order = room(count * sizeof *order), *starts = room((count + 1) * sizeof *starts);
        for (size_t t = 0; t < count; t++) {
            const Geom *track = tracks.items[t];
            const Point *p = (const Point *)track->xy;
            uint32_t second = 1, before = track->count - 2;
            while (same_place(&p[second].x, &p[0].x)) second++;
            while (same_place(&p[before].x, &p[track->count - 1].x)) before--;
            points[4 * t] = p[0]; points[4 * t + 1] = p[second]; points[4 * t + 2] = p[before]; points[4 * t + 3] = p[track->count - 1];
            rings[t] = 4 * t;
        }
        rings[count] = 4 * count;
        uint64_t joined = geos_merge_lines(&points->x, 4 * count, rings, count + 1, all, 2, directed, order, count, starts, count + 1);
        for (uint64_t l = 0; l + 1 < joined; l++) {
            uint32_t length = 0;
            for (uint64_t i = starts[l]; i < starts[l + 1]; i++) length += tracks.items[order[i] / 2]->count;
            Geom *line = leaf_new(LINE, length, any_z(g), any_m(g));
            line->count = 0;
            for (uint64_t i = starts[l]; i < starts[l + 1]; i++) append_track(line, tracks.items[order[i] / 2], order[i] & 1);
            line->span[1] = line->count;
            bag_add(&lines, line);
        }
        free(points); free(rings); free(order); free(starts);
        if (!joined) { trapped(h); free(tracks.items); return NULL; }
    }
    free(tracks.items);
    return bag_close(&lines, COLLECTION);
}
API Geom *GEOSLineMerge_r(H h, const Geom *g) { NO_CURVES(h, g, NULL); return merge(h, g, false); }
API Geom *GEOSLineMergeDirected_r(H h, const Geom *g) { NO_CURVES(h, g, NULL); return merge(h, g, true); }

static double length_along(const Geom *line, uint32_t end) {
    double length = 0;
    for (uint32_t i = 1; i <= end; i++) length += hypot(line->xy[2 * i] - line->xy[2 * i - 2], line->xy[2 * i + 1] - line->xy[2 * i - 1]);
    return length;
}

static void put_place(Geom *line, const Geom *from, uint32_t edge, double fraction) {
    uint32_t at = line->count, next = fraction > 0 ? edge + 1 : edge;
    double x = from->xy[2 * edge] + fraction * (from->xy[2 * next] - from->xy[2 * edge]);
    double y = from->xy[2 * edge + 1] + fraction * (from->xy[2 * next + 1] - from->xy[2 * edge + 1]);
    line->xy[2 * at] = x; line->xy[2 * at + 1] = y;
    if (line->z) line->z[at] = from->z[edge] + fraction * (from->z[next] - from->z[edge]);
    if (line->m) line->m[at] = from->m[edge] + fraction * (from->m[next] - from->m[edge]);
    line->count++;
}

API Geom *GEOSLineSubstring_r(H h, const Geom *g, double start, double end) {
    NO_CURVES(h, g, NULL);
    if (!(start >= 0 && end >= 0)) { fail(h, "IllegalArgumentException: start fraction must be >= 0"); return NULL; }
    if (!(start <= 1 && end <= 1)) { fail(h, "IllegalArgumentException: end fraction must be <= 1"); return NULL; }
    if (g->type != LINE && g->type != RING) { fail(h, "IllegalArgumentException: Input geometry must be linear"); return NULL; }
    if (g->count < 2) { Geom *none = empty_new(COLLECTION); none->srid = g->srid; return none; }
    bool backwards = start > end;
    if (backwards) { double swapped = start; start = end; end = swapped; }
    double length = length_along(g, g->count - 1), marks[2] = { start * length, end * length }, passed = 0;
    Geom *line = leaf_new(LINE, g->count + 2, g->has_z, g->has_m);
    line->count = 0;
    line->srid = g->srid;
    int mark = 0;
    for (uint32_t i = 0; i + 1 < g->count && mark < 2; i++) {
        double edge = hypot(g->xy[2 * i + 2] - g->xy[2 * i], g->xy[2 * i + 3] - g->xy[2 * i + 1]);
        bool is_last = i + 2 == g->count;
        if (mark == 1 && passed > marks[0]) put_place(line, g, i, 0);
        for (; mark < 2 && (marks[mark] < passed + edge || is_last || (mark == 1 && marks[1] == passed + edge)); mark++) {
            double fraction = edge > 0 ? fmin(1, (marks[mark] - passed) / edge) : 0;
            if (fraction == 1 || (is_last && (mark ? end : start) == 1)) put_place(line, g, i + 1, 0); else put_place(line, g, i, fraction);
        }
        passed += edge;
    }
    line->span[1] = line->count;
    if (!backwards) return line;
    Geom *turned = leaf_new(LINE, line->count, g->has_z, g->has_m);
    turned->count = 0;
    turned->srid = g->srid;
    for (uint32_t i = line->count; i-- > 0;) put_place(turned, line, i, 0);
    geom_free(line);
    return turned;
}

static void collect_points(const Geom *g, Geom *into) {
    if (is_collection(g)) { for (uint32_t i = 0; i < g->parts; i++) collect_points(g->children[i], into); return; }
    memcpy(into->xy + 2 * into->count, g->xy, g->count * sizeof(Point));
    if (into->z) for (uint32_t i = 0; i < g->count; i++) into->z[into->count + i] = g->z ? g->z[i] : NAN;
    into->count += g->count;
}
static uint32_t point_total(const Geom *g) {
    if (!is_collection(g)) return g->count;
    uint32_t total = 0;
    for (uint32_t i = 0; i < g->parts; i++) total += point_total(g->children[i]);
    return total;
}

typedef struct { const Geom *points; double tolerance; } Targets;

static Geom *snap(H h, const Geom *g, const Targets *to);

/// A line, ring or point snapped. `counts` of a polygon's ring may grow.
static Geom *snap_leaf(H h, const Geom *g, const Targets *to) {
    size_t most = g->count + to->points->count;
    uint64_t *origins = room(most * sizeof *origins);
    uint64_t count;
    QUIETLY(count = geos_snap((const Point *)g->xy, g->count, (const Point *)to->points->xy, to->points->count, to->tolerance, origins, most));
    if (!count--) { trapped(h); free(origins); return NULL; }
    bool has_z = g->has_z || to->points->has_z;
    Geom *line = leaf_new(g->type, (uint32_t)count, has_z, g->has_m);
    for (uint64_t i = 0; i < count; i++) {
        const Geom *from = origins[i] < g->count ? g : to->points;
        uint64_t at = origins[i] < g->count ? origins[i] : origins[i] - g->count;
        memcpy(line->xy + 2 * i, from->xy + 2 * at, sizeof(Point));
        if (line->z) line->z[i] = from->z ? from->z[at] : NAN;
        if (line->m) line->m[i] = from->m ? from->m[at] : NAN;
    }
    line->srid = g->srid;
    free(origins);
    return line;
}

static Geom *snap_polygon(H h, const Geom *g, const Targets *to) {
    Geom **rings = room(g->parts * sizeof *rings);
    uint32_t *counts = room(g->parts * sizeof *counts), done = 0;
    bool has_z = false;
    for (; done < g->parts; done++) {
        rings[done] = snap_leaf(h, &g->rings[done], to);
        if (!rings[done]) break;
        counts[done] = rings[done]->count;
        has_z |= rings[done]->has_z;
    }
    Geom *polygon = NULL;
    if (done == g->parts) {
        polygon = polygon_new(g->parts, counts, has_z, g->has_m);
        polygon->srid = g->srid;
        for (uint32_t r = 0; r < done; r++) {
            uint64_t at = polygon->offsets[r];
            memcpy(polygon->xy + 2 * at, rings[r]->xy, counts[r] * sizeof(Point));
            if (polygon->z) memcpy(polygon->z + at, rings[r]->z, counts[r] * sizeof(double));
            if (polygon->m) memcpy(polygon->m + at, rings[r]->m, counts[r] * sizeof(double));
        }
    }
    for (uint32_t r = 0; r < done; r++) geom_free(rings[r]);
    free(rings); free(counts);
    return polygon;
}

static Geom *snap(H h, const Geom *g, const Targets *to) {
    if (is_empty(g) || !to->points->count) return geom_clone(g);
    if (g->type == POLYGON) return snap_polygon(h, g, to);
    if (!is_collection(g)) return snap_leaf(h, g, to);
    Geom **children = room((g->parts + 1) * sizeof *children);
    for (uint32_t i = 0; i < g->parts; i++) {
        children[i] = snap(h, g->children[i], to);
        if (children[i]) continue;
        while (i--) geom_free(children[i]);
        free(children);
        return NULL;
    }
    // GEOS answers a lone part of a Multi by itself.
    Geom *all = g->parts == 1 && g->type != COLLECTION ? children[0] : collection_new(g->type, children, g->parts);
    all->srid = g->srid;
    free(children);
    return all;
}

/// Leave out points that came before.
static void drop_repeats(Geom *points) {
    Seen seen = seen_new(points->count);
    uint32_t kept = 0;
    for (uint32_t i = 0; i < points->count; i++) {
        Point p = { points->xy[2 * i], points->xy[2 * i + 1] };
        if (!seen_add(&seen, p)) continue;
        memcpy(points->xy + 2 * kept, &p, sizeof p);
        if (points->z) points->z[kept] = points->z[i];
        kept++;
    }
    points->count = kept;
    seen_drop(&seen);
}

API Geom *GEOSSnap_r(H h, const Geom *g, const Geom *to, double tolerance) {
    NO_CURVES(h, g, NULL); NO_CURVES(h, to, NULL);
    Geom *points = leaf_new(LINE, point_total(to), any_z(to), false);
    points->count = 0;
    collect_points(to, points);
    drop_repeats(points);
    Geom *answer = snap(h, g, &(Targets){ points, tolerance });
    geom_free(points);
    return answer;
}

/// Whether an edge of the lines that passes `p` runs along `x`, `y`.
static bool runs_along(const Shape *shape, Point p, double x, double y, double reach) {
    uint64_t edges[16];
    uint64_t found = geos_edges_at(LAYER(shape->lines), &shape->box, 1, p.x, p.y, reach, edges, 16);
    double best = 0;
    for (uint64_t e = 0; e + 1 < found; e++) {
        const Point *a = (const Point *)shape->lines.points + edges[e];
        double dx = a[1].x - a[0].x, dy = a[1].y - a[0].y, length = hypot(dx, dy);
        double along = length > 0 ? (dx * x + dy * y) / length : 0;
        if (fabs(along) > fabs(best) * (1 + 1e-9)) best = along;
    }
    return best > 0;
}

static bool is_lineal(const Geom *g) { return g->type == LINE || g->type == RING || g->type == MULTILINE; }

API Geom *GEOSIntersection_r(H, const Geom *, const Geom *);
API Geom *GEOSSharedPaths_r(H h, const Geom *a, const Geom *b) {
    NO_CURVES(h, a, NULL); NO_CURVES(h, b, NULL);
    if (!is_lineal(a) || !is_lineal(b)) { fail(h, "IllegalArgumentException: Geometry is not lineal"); return NULL; }
    Geom *shared = GEOSIntersection_r(h, a, b);
    if (!shared) return NULL;
    const Shape *s = shape_of(a), *t = shape_of(b);
    double reach = 1e-12 * fmax(fmax(fabs(s->box.min_x), fabs(s->box.max_x)), fmax(fabs(s->box.min_y), fabs(s->box.max_y)));
    Bag same = { 0 }, opposite = { 0 };
    uint32_t count = is_collection(shared) ? shared->parts : 1;
    for (uint32_t i = 0; i < count; i++) {
        Geom *line = is_collection(shared) ? shared->children[i] : shared;
        if (line->type != LINE || line->count < 2) continue;
        Point p = { (line->xy[0] + line->xy[2]) / 2, (line->xy[1] + line->xy[3]) / 2 };
        double x = line->xy[2] - line->xy[0], y = line->xy[3] - line->xy[1];
        bool with_a = runs_along(s, p, x, y, reach), with_b = runs_along(t, p, x, y, reach);
        bag_add(with_a == with_b ? &same : &opposite, geom_clone(line));
    }
    geom_free(shared);
    Geom *both[2] = { bag_close_as(&same, MULTILINE), bag_close_as(&opposite, MULTILINE) };
    Geom *answer = collection_new(COLLECTION, both, 2);
    answer->srid = a->srid;
    return answer;
}

API int GEOSOrientationIndex_r(H h, double ax, double ay, double bx, double by, double px, double py) {
    Point three[3] = { { ax, ay }, { bx, by }, { px, py } };
    uint64_t side = geos_side(three, 3);
    if (!side) { trapped(h); return 2; }
    return 2 - (int)side;
}

API int GEOSSegmentIntersection_r(H h, double ax, double ay, double bx, double by, double cx, double cy, double dx, double dy, double *x, double *y) {
    Point ends[4] = { { ax, ay }, { bx, by }, { cx, cy }, { dx, dy } }, place;
    uint64_t met = geos_segment_meeting(ends, 4, &place, 1);
    if (!met) { trapped(h); return 0; }
    if (met == 2) return -1;
    *x = place.x; *y = place.y;
    return 1;
}

API int GEOSHilbertCode_r(H h, const Geom *g, const Geom *extent, unsigned level, unsigned *code) {
    if (level > 16) { fail(h, "IllegalArgumentException: Level out of range"); return 0; }
    if (!level || is_empty(extent) || is_empty(g)) { *code = 0; return 1; }
    Box whole = box_of(extent), box = box_of(g);
    double cells = (double)((1u << level) - 1);
    double width = whole.max_x - whole.min_x, height = whole.max_y - whole.min_y;
    double x = box.min_x + (box.max_x - box.min_x) / 2 - whole.min_x, y = box.min_y + (box.max_y - box.min_y) / 2 - whole.min_y;
    uint64_t column = width > 0 ? (uint64_t)fmin(cells, fmax(0, x / (width / cells))) : 0;
    uint64_t row = height > 0 ? (uint64_t)fmin(cells, fmax(0, y / (height / cells))) : 0;
    unsigned shift = 16 - level;
    *code = (unsigned)(geos_hilbert(column << shift, row << shift) >> (2 * shift));
    return 1;
}
