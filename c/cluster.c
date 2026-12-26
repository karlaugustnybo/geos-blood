// Groups of geometries that are near each other.
#include "cluster.h"

uint64_t geos_tree_size(uint64_t count);
void geos_tree_build(const Box *, size_t, Box *, size_t, uint64_t *, size_t);
uint64_t geos_tree_find(const Box *, size_t, const uint64_t *, size_t, const Box *, size_t, uint64_t *, size_t);
char GEOSIntersects_r(H, const Geom *, const Geom *);
char GEOSDistanceWithin_r(H, const Geom *, const Geom *, double);

typedef enum { TOUCHING, WITHIN, BOXES_TOUCHING, BOXES_WITHIN } Rule;

typedef struct {
    H h;
    const Geom *const *parts;
    size_t count;
    Rule rule;
    double reach;
    Box *boxes, *tree;
    size_t tree_count;
    uint64_t *items, *found;
    size_t room;
    bool failed;
} Search;

static double gap(Box p, Box q) {
    double dx = fmax(0, fmax(p.min_x - q.max_x, q.min_x - p.max_x)), dy = fmax(0, fmax(p.min_y - q.max_y, q.min_y - p.max_y));
    return dx == 0 ? dy : dy == 0 ? dx : sqrt(dx * dx + dy * dy);
}

static Search search_new(H h, const Geom *g, Rule rule, double reach) {
    Search s = { .h = h, .parts = (const Geom *const *)g->children, .count = g->parts, .rule = rule, .reach = reach, .room = 64 };
    s.boxes = room((s.count + 1) * sizeof(Box));
    for (size_t i = 0; i < s.count; i++) s.boxes[i] = box_of(s.parts[i]);
    s.tree_count = geos_tree_size(s.count);
    s.tree = room((s.tree_count + 1) * sizeof(Box));
    s.items = room((s.count + 1) * sizeof *s.items);
    s.found = room(s.room * sizeof *s.found);
    if (s.count) geos_tree_build(s.boxes, s.count, s.tree, s.tree_count, s.items, s.count);
    s.failed = trapped(h);
    return s;
}
static void search_drop(Search *s) { free(s->boxes); free(s->tree); free(s->items); free(s->found); }

/// The parts whose boxes may be near enough to that of part `i`, in `found`.
static size_t near_boxes(Search *s, size_t i) {
    if (s->failed || is_empty(s->parts[i])) return 0;
    Box box = s->boxes[i];
    double by = s->rule == TOUCHING || s->rule == BOXES_TOUCHING ? 0 : s->reach;
    // Rounded outward, as the test that follows is the exact one.
    if (by > 0) box = (Box){ nextafter(box.min_x - by, -INFINITY), nextafter(box.min_y - by, -INFINITY), nextafter(box.max_x + by, INFINITY), nextafter(box.max_y + by, INFINITY) };
    uint64_t count = geos_tree_find(s->tree, s->tree_count, s->items, s->count, &box, 1, s->found, s->room);
    if (count > s->room + 1) {
        s->room = 2 * count;
        free(s->found);
        s->found = room(s->room * sizeof *s->found);
        count = geos_tree_find(s->tree, s->tree_count, s->items, s->count, &box, 1, s->found, s->room);
    }
    if (!count) { trapped(s->h); s->failed = true; return 0; }
    return count - 1;
}

static bool is_near(Search *s, size_t i, size_t j) {
    if (i == j) return true;
    char answer = 0;
    switch (s->rule) {
        case TOUCHING: answer = GEOSIntersects_r(s->h, s->parts[i], s->parts[j]); break;
        case WITHIN: answer = GEOSDistanceWithin_r(s->h, s->parts[i], s->parts[j], s->reach); break;
        case BOXES_TOUCHING: return true;
        case BOXES_WITHIN: return gap(s->boxes[i], s->boxes[j]) <= s->reach;
    }
    if (answer == 2) s->failed = true;
    return answer == 1;
}

/// The first of the group, which is its name.
static size_t name_of(size_t *group, size_t i) {
    while (group[i] != i) { group[i] = group[group[i]]; i = group[i]; }
    return i;
}
static void join(size_t *group, size_t i, size_t j) {
    size_t a = name_of(group, i), b = name_of(group, j);
    if (a < b) group[b] = a; else group[a] = b;
}

/// Clusters in the order of their first members. Those with `is_in[i]` false are in none.
static GEOSClusterInfo *info_new(size_t *group, const bool *is_in, size_t count) {
    GEOSClusterInfo *info = room(sizeof *info);
    *info = (GEOSClusterInfo){ .input_count = count };
    info->cluster_of = room((count + 1) * sizeof(size_t));
    info->inputs = room((count + 1) * sizeof(size_t));
    size_t *sizes = room((count + 1) * sizeof(size_t));
    size_t *number = room((count + 1) * sizeof(size_t));
    for (size_t i = 0; i < count; i++) number[i] = CLUSTER_NONE;
    for (size_t i = 0; i < count; i++) {
        info->cluster_of[i] = CLUSTER_NONE;
        if (is_in && !is_in[i]) continue;
        size_t name = name_of(group, i);
        if (number[name] == CLUSTER_NONE) { sizes[info->count] = 0; number[name] = info->count++; }
        info->cluster_of[i] = number[name];
        sizes[number[name]]++;
    }
    info->starts = room((info->count + 1) * sizeof(size_t));
    info->starts[0] = 0;
    for (size_t c = 0; c < info->count; c++) { info->starts[c + 1] = info->starts[c] + sizes[c]; sizes[c] = info->starts[c]; }
    for (size_t i = 0; i < count; i++) if (info->cluster_of[i] != CLUSTER_NONE) info->inputs[sizes[info->cluster_of[i]]++] = i;
    free(sizes); free(number);
    return info;
}

/// GEOS sees one geometry that is no collection as a collection of that one.
static Geom as_collection(const Geom *g, Geom **child) {
    if (is_collection(g)) return *g;
    *child = (Geom *)g;
    return (Geom){ .type = COLLECTION, .parts = 1, .children = child };
}

static GEOSClusterInfo *cluster(H h, const Geom *g, Rule rule, double reach) {
    Geom *child;
    Geom all = as_collection(g, &child);
    Search s = search_new(h, &all, rule, reach);
    size_t *group = room((s.count + 1) * sizeof *group);
    for (size_t i = 0; i < s.count; i++) group[i] = i;
    for (size_t i = 0; i < s.count && !s.failed; i++) {
        size_t near = near_boxes(&s, i);
        for (size_t n = 0; n < near && !s.failed; n++) {
            size_t j = s.found[n];
            if (j <= i || name_of(group, i) == name_of(group, j)) continue;
            if (is_near(&s, i, j)) join(group, i, j);
        }
    }
    GEOSClusterInfo *info = s.failed ? NULL : info_new(group, NULL, s.count);
    free(group);
    search_drop(&s);
    return info;
}

GEOSClusterInfo *cluster_touching(H h, const Geom *g) { return cluster(h, g, TOUCHING, 0); }

/// The parts with enough others near them, themselves counted, make the clusters. Others that are near such a part
/// are in the first cluster that has one.
API GEOSClusterInfo *GEOSClusterDBSCAN_r(H h, const Geom *g, double reach, unsigned least) {
    NO_CURVES(h, g, NULL);
    Geom *child;
    Geom all = as_collection(g, &child);
    Search s = search_new(h, &all, WITHIN, reach);
    size_t *group = room((s.count + 1) * sizeof *group);
    bool *is_core = calloc(s.count + 1, 1), *is_in = calloc(s.count + 1, 1);
    if (!is_core || !is_in) abort();
    for (size_t i = 0; i < s.count && !s.failed; i++) {
        group[i] = i;
        size_t near = near_boxes(&s, i), count = 0;
        for (size_t n = 0; n < near && count < least && !s.failed; n++) count += is_near(&s, i, s.found[n]);
        is_core[i] = is_in[i] = count >= least && (least > 0 || !is_empty(s.parts[i]));
    }
    for (int wants_core = 1; wants_core >= 0; wants_core--) {
        for (size_t i = 0; i < s.count && !s.failed; i++) {
            if (is_core[i] != wants_core) continue;
            size_t near = near_boxes(&s, i), best = CLUSTER_NONE;
            for (size_t n = 0; n < near && !s.failed; n++) {
                size_t j = s.found[n];
                if (!is_core[j] || (wants_core && j <= i)) continue;
                size_t name = name_of(group, j);
                if (wants_core ? name == name_of(group, i) : best <= name) continue;
                if (!is_near(&s, i, j)) continue;
                if (wants_core) join(group, i, j); else best = name;
            }
            if (best != CLUSTER_NONE) { is_in[i] = true; group[i] = best; }
        }
    }
    GEOSClusterInfo *info = s.failed ? NULL : info_new(group, is_in, s.count);
    free(group); free(is_core); free(is_in);
    search_drop(&s);
    return info;
}

API GEOSClusterInfo *GEOSClusterGeometryDistance_r(H h, const Geom *g, double reach) { NO_CURVES(h, g, NULL); return cluster(h, g, WITHIN, reach); }
API GEOSClusterInfo *GEOSClusterGeometryIntersects_r(H h, const Geom *g) { NO_CURVES(h, g, NULL); return cluster(h, g, TOUCHING, 0); }
API GEOSClusterInfo *GEOSClusterEnvelopeDistance_r(H h, const Geom *g, double reach) { NO_CURVES(h, g, NULL); return cluster(h, g, BOXES_WITHIN, reach); }
API GEOSClusterInfo *GEOSClusterEnvelopeIntersects_r(H h, const Geom *g) { NO_CURVES(h, g, NULL); return cluster(h, g, BOXES_TOUCHING, 0); }

API size_t GEOSClusterInfo_getNumClusters_r(H h, const GEOSClusterInfo *info) { (void)h; return info->count; }
API size_t GEOSClusterInfo_getClusterSize_r(H h, const GEOSClusterInfo *info, size_t i) { (void)h; return info->starts[i + 1] - info->starts[i]; }
API size_t *GEOSClusterInfo_getClustersForInputs_r(H h, const GEOSClusterInfo *info) {
    (void)h;
    size_t *copy = room((info->input_count + 1) * sizeof *copy);
    memcpy(copy, info->cluster_of, info->input_count * sizeof *copy);
    return copy;
}
API const size_t *GEOSClusterInfo_getInputsForClusterN_r(H h, const GEOSClusterInfo *info, size_t i) { (void)h; return info->inputs + info->starts[i]; }

void cluster_free(GEOSClusterInfo *info) {
    if (!info) return;
    free(info->starts); free(info->inputs); free(info->cluster_of); free(info);
}
API void GEOSClusterInfo_destroy_r(H h, GEOSClusterInfo *info) { (void)h; cluster_free(info); }
