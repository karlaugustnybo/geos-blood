// WKB, WKT and GeoJSON.
#include "geos.h"

/// The shortest digits that read back as `value`, which is finite and not 0, into `digits` (at most 17), and the
/// power of ten that the first digit stands for. Answers how many there are.
size_t geos_shortest(double value, uint8_t *digits, size_t, int32_t *exponent, size_t);

typedef struct { char *text; size_t length, room; } Text;

static void grow(Text *t, size_t extra) {
    if (t->length + extra <= t->room) return;
    t->room = 2 * t->room + extra + 64;
    t->text = realloc(t->text, t->room);
    if (!t->text) abort();
}
static void put(Text *t, const void *bytes, size_t count) { grow(t, count); memcpy(t->text + t->length, bytes, count); t->length += count; }
static void say(Text *t, const char *text) { put(t, text, strlen(text)); }
static char *finish(Text *t) { put(t, "", 1); return t->text; }

// Numbers as text.

/// Round digits to `keep` of them, half to even. Answers whether that carried into a new first digit.
static bool round_digits(uint8_t *digits, int *count, int keep) {
    if (keep >= *count) return false;
    bool up = false;
    if (keep >= 0) {
        bool rest = false;
        for (int i = keep + 1; i < *count; i++) rest |= digits[i] != 0;
        int before = keep > 0 ? digits[keep - 1] : 0;
        up = digits[keep] > 5 || (digits[keep] == 5 && (rest || before % 2 == 1));
    } else {
        keep = 0;
    }
    *count = keep;
    if (!up) return false;
    int at = keep;
    while (at > 0 && digits[at - 1] == 9) digits[--at] = 0;
    if (at > 0) { digits[at - 1]++; return false; }
    // All were nines, or none were kept.
    memmove(digits + 1, digits, (size_t)keep);
    digits[0] = 1;
    *count = keep + 1;
    return true;
}

/// Most numbers can be made whole by a power of ten and rounded there. False if this one may come out differently: if
/// it is near the middle between two results, or too large, or so small that other rules hold.
static bool say_usual(Text *t, double value, int precision) {
    static const uint64_t TENS[] = { 1, 10, 100, 1000, 10000, 100000, 1000000, 10000000, 100000000, 1000000000, 10000000000 };
    if (precision < 0 || precision > 10) return false;
    double scaled = fabs(value) * (double)TENS[precision];
    if (!(scaled < 4e15) || fabs(value) < 1e-3 || scaled < 10) return false;
    double whole = nearbyint(scaled);
    if (fabs(scaled - whole) > 0.5 - scaled * 5e-16) return false;
    uint64_t number = (uint64_t)whole;
    int decimals = precision;
    while (decimals >= 3 && number % 1000 == 0) { number /= 1000; decimals -= 3; }
    while (decimals > 0 && number % 10 == 0) { number /= 10; decimals--; }
    uint64_t units = number / TENS[decimals], rest = number % TENS[decimals];
    char text[40];
    int at = sizeof text;
    if (decimals) { for (int i = 0; i < decimals; i++) { text[--at] = (char)('0' + rest % 10); rest /= 10; } text[--at] = '.'; }
    do { text[--at] = (char)('0' + units % 10); units /= 10; } while (units);
    if (value < 0) text[--at] = '-';
    put(t, text + at, sizeof text - (size_t)at);
    return true;
}

/// Splits a number of at most 18 digits, without the zeros at its end. Answers how many there are, `length` with them.
static int split_digits(uint64_t number, uint8_t digits[20], int *length) {
    // Two halves at once, since each digit waits for the one before.
    uint32_t high = (uint32_t)(number / 1000000000), low = (uint32_t)(number % 1000000000);
    uint8_t all[18];
    for (int i = 8; i >= 0; i--) {
        all[i] = (uint8_t)(high % 10); high /= 10;
        all[i + 9] = (uint8_t)(low % 10); low /= 10;
    }
    int first = 0, end = 18;
    while (all[first] == 0) first++;
    while (all[end - 1] == 0) end--;
    memcpy(digits, all + first, (size_t)(end - first));
    *length = 18 - first;
    return end - first;
}

/// The same as `shortest_digits` for a size from 0.001 to 2^52 that is not a power of two: all of it is exact in 128
/// bits. Answers 0 for others.
static int shortest_of_usual(double size, uint8_t digits[20], int32_t *exponent) {
    static const double sizes[] = { 1e-2, 1e-1, 1e0, 1e1, 1e2, 1e3, 1e4, 1e5, 1e6, 1e7, 1e8, 1e9, 1e10, 1e11, 1e12, 1e13, 1e14, 1e15, 1e16 };
    static const uint64_t powers[] = { 1u, 10u, 100u, 1000u, 10000u, 100000u, 1000000u, 10000000u, 100000000u, 1000000000u, 10000000000u,
        100000000000u, 1000000000000u, 10000000000000u, 100000000000000u, 1000000000000000u, 10000000000000000u,
        100000000000000000u, 1000000000000000000u, 10000000000000000000u };
    if (!(size >= 1e-3 && size < 0x1p52)) return 0;
    uint64_t bits;
    memcpy(&bits, &size, sizeof bits);
    uint64_t fraction = bits & 0xfffffffffffffu;
    if (!fraction) return 0;
    // In units of 2^-shift, so that half the way to the next double is a whole number.
    int shift = 1075 - (int)(bits >> 52) + 1, power = 0;
    while (size >= sizes[power]) power++;
    // Scaled to 17 digits before the point, which always tell doubles apart.
    unsigned __int128 half = powers[19 - power], scaled = (unsigned __int128)(fraction | 0x10000000000000u) * powers[19 - power] * 2;
    unsigned __int128 mask = ((unsigned __int128)1 << shift) - 1, low = scaled - half, high = scaled + half;
    uint64_t least = (uint64_t)((low + mask) >> shift), most = (uint64_t)(high >> shift);
    if (fraction & 1) {
        // Halfway is read as the neighbour, whose last bit is even.
        if (!(low & mask)) least++;
        if (!(high & mask)) most--;
    }
    // Leave out as many digits as some number between those allows, then take the one nearest to the value.
    uint64_t step = 1;
    while (most / (step * 10) * (step * 10) >= least) step *= 10;
    uint64_t whole = (uint64_t)(scaled >> shift), below = whole / step * step;
    unsigned __int128 past = scaled - ((unsigned __int128)below << shift), all = (unsigned __int128)step << shift;
    if (past * 2 == all) return 0;
    int length, count = split_digits(past * 2 > all ? below + step : below, digits, &length);
    *exponent = power - 3 + length - 17;
    return count;
}

/// The shortest digits that read back as `value`, which is finite and not 0. Answers how many there are.
static int shortest_digits(double value, uint8_t digits[20], int32_t *exponent) {
    // A whole number below 2^53 divided by 10^7 is rounded once, so if that gives the value back its digits are right.
    // No two numbers of 15 digits or fewer read as the same value, so there are no others as short.
    double size = fabs(value), whole = nearbyint(size * 1e7);
    if (whole < 1e15 && whole / 1e7 == size) {
        int length, count = split_digits((uint64_t)whole, digits, &length);
        *exponent = length - 8;
        return count;
    }
    int count = shortest_of_usual(size, digits, exponent);
    return count ? count : (int)geos_shortest(value, digits, 20, exponent, 1);
}

/// As GEOS writes a trimmed number: the shortest digits, no more than `precision` of them after the point, in
/// exponential form if very large or small.
static void say_trimmed(Text *t, double value, int precision) {
    if (say_usual(t, value, precision)) return;
    if (isnan(value)) { say(t, "NaN"); return; }
    if (isinf(value)) { say(t, value > 0 ? "Infinity" : "-Infinity"); return; }
    if (value == 0) { say(t, "0"); return; }
    uint8_t digits[20];
    int32_t exponent;
    int count = shortest_digits(value, digits, &exponent);
    double size = fabs(value);
    char text[64];
    int at = 0;
    if (value < 0) text[at++] = '-';
    if (size < 1e-4 || size >= 1e17) {
        int last = exponent;
        bool carried = round_digits(digits, &count, 1 + precision);
        while (count > 1 && digits[count - 1] == 0) count--;
        // GEOS does not move the point after such a carry.
        text[at++] = (char)('0' + digits[0]);
        if (carried) text[at++] = '0';
        if (count > 1) { text[at++] = '.'; for (int i = 1; i < count; i++) text[at++] = (char)('0' + digits[i]); }
        at += snprintf(text + at, 16, "e%+d", last);
        put(t, text, (size_t)at);
        return;
    }
    // Below 1 at least one digit stays.
    int keep = exponent + 1 + precision;
    if (exponent < 0 && keep < 1) keep = 1;
    if (round_digits(digits, &count, keep)) exponent++;
    while (count > 0 && digits[count - 1] == 0) count--;
    if (count == 0) { say(t, "0"); return; }
    if (exponent < 0) {
        text[at++] = '0'; text[at++] = '.';
        for (int i = -1; i > exponent; i--) text[at++] = '0';
        for (int i = 0; i < count; i++) text[at++] = (char)('0' + digits[i]);
    } else {
        for (int i = 0; i <= exponent; i++) text[at++] = i < count ? (char)('0' + digits[i]) : '0';
        if (count > exponent + 1) text[at++] = '.';
        for (int i = exponent + 1; i < count; i++) text[at++] = (char)('0' + digits[i]);
    }
    put(t, text, (size_t)at);
}

static void say_padded(Text *t, double value, int precision) {
    if (!isfinite(value)) { say(t, isnan(value) ? "nan" : value > 0 ? "inf" : "-inf"); return; }
    grow(t, 340 + (size_t)precision);
    size_t from = t->length;
    t->length += (size_t)snprintf(t->text + from, 340 + (size_t)precision, "%.*f", precision, value);
    // The point is a point in every locale.
    for (size_t i = from; i < t->length; i++) if (t->text[i] == ',') t->text[i] = '.';
}

API int GEOS_printDouble(double value, unsigned precision, char *result) {
    Text t = { 0 };
    say_trimmed(&t, value, (int)precision);
    memcpy(result, t.text, t.length);
    result[t.length] = 0;
    free(t.text);
    return (int)t.length;
}

// Reading numbers, whatever the locale. Most have few digits, and then one division of exact numbers is right.
static const double POWERS[] = { 1e0, 1e1, 1e2, 1e3, 1e4, 1e5, 1e6, 1e7, 1e8, 1e9, 1e10, 1e11, 1e12, 1e13, 1e14, 1e15, 1e16,
                                 1e17, 1e18, 1e19, 1e20, 1e21, 1e22 };
double geos_parse(const uint8_t *text, size_t length);

static bool read_number(const char **at, double *value) {
    const char *p = *at, *start = p;
    bool negative = *p == '-';
    if (*p == '-' || *p == '+') p++;
    uint64_t mantissa = 0;
    int digits = 0, scale = 0;
    bool any = false;
    for (; *p >= '0' && *p <= '9'; p++) { any = true; if (mantissa || *p != '0') digits++; if (digits <= 19) mantissa = mantissa * 10 + (uint64_t)(*p - '0'); }
    if (*p == '.') {
        p++;
        for (; *p >= '0' && *p <= '9'; p++) { any = true; if (mantissa || *p != '0') digits++; scale++; if (digits <= 19) mantissa = mantissa * 10 + (uint64_t)(*p - '0'); }
    }
    if (!any) {
        static const struct { const char *name; double value; } SPECIAL[] = { { "nan", NAN }, { "infinity", INFINITY }, { "inf", INFINITY } };
        for (int i = 0; i < 3; i++) {
            size_t length = strlen(SPECIAL[i].name), same = 0;
            while (same < length && (p[same] | 32) == SPECIAL[i].name[same]) same++;
            if (same < length) continue;
            *at = p + length;
            *value = negative ? -SPECIAL[i].value : SPECIAL[i].value;
            return true;
        }
        return false;
    }
    int exponent = 0;
    if (*p == 'e' || *p == 'E') {
        const char *q = p + 1;
        bool below = *q == '-';
        if (*q == '-' || *q == '+') q++;
        if (*q >= '0' && *q <= '9') {
            for (; *q >= '0' && *q <= '9'; q++) if (exponent < 100000) exponent = exponent * 10 + (*q - '0');
            if (below) exponent = -exponent;
            p = q;
        }
    }
    *at = p;
    exponent -= scale;
    if (digits <= 19 && mantissa <= (1ull << 53) && exponent >= -22 && exponent <= 22) {
        double size = exponent < 0 ? (double)mantissa / POWERS[-exponent] : (double)mantissa * POWERS[exponent];
        *value = negative ? -size : size;
        return true;
    }
    if (*start == '+') start++;
    *value = geos_parse((const uint8_t *)start, (size_t)(p - start));
    return true;
}

// WKB.

typedef struct { const uint8_t *at, *end; H h; bool fix, swap; } Bytes;

static uint32_t take_u32(Bytes *b, bool *ok) {
    if (b->end - b->at < 4) { if (*ok) fail(b->h, "ParseException: Unexpected EOF parsing WKB"); *ok = false; return 0; }
    uint32_t value;
    memcpy(&value, b->at, 4);
    b->at += 4;
    return b->swap ? __builtin_bswap32(value) : value;
}

static bool enough(Bytes *b, uint64_t count, uint64_t each) {
    if (count * each <= (uint64_t)(b->end - b->at)) return true;
    fail(b->h, "ParseException: Input buffer is smaller than requested object size");
    return false;
}

static void take_points(Bytes *b, Geom *g, uint32_t from, uint32_t count) {
    int dims = 2 + g->has_z + g->has_m;
    double *xy = g->xy + 2 * (size_t)from;
    if (dims == 2 && !b->swap) {
        memcpy(xy, b->at, (size_t)count * 16);
        b->at += (size_t)count * 16;
        return;
    }
    for (uint32_t i = 0; i < count; i++) {
        double values[4];
        for (int d = 0; d < dims; d++, b->at += 8) {
            uint64_t bits;
            memcpy(&bits, b->at, 8);
            if (b->swap) bits = __builtin_bswap64(bits);
            memcpy(&values[d], &bits, 8);
        }
        xy[2 * i] = values[0];
        xy[2 * i + 1] = values[1];
        if (g->has_z) g->z[from + i] = values[2];
        if (g->has_m) g->m[from + i] = values[dims - 1];
    }
}

/// Close each ring that does not end where it starts.
Geom *polygon_repaired(const Geom *g) {
    uint32_t *counts = room(g->parts * sizeof *counts);
    for (uint32_t r = 0; r < g->parts; r++) {
        const Geom *ring = &g->rings[r];
        counts[r] = ring->count;
        if (!ring->count) continue;
        size_t last = 2 * ((size_t)ring->count - 1);
        if (ring->xy[0] != ring->xy[last] || ring->xy[1] != ring->xy[last + 1]) counts[r]++;
    }
    Geom *made = polygon_new(g->parts, counts, g->has_z, g->has_m);
    for (uint32_t r = 0; r < g->parts; r++) {
        for (uint32_t i = 0; i < counts[r]; i++) {
            uint32_t from = i < g->rings[r].count ? i : 0;
            memcpy(made->rings[r].xy + 2 * (size_t)i, g->rings[r].xy + 2 * (size_t)from, 16);
            if (g->has_z) made->rings[r].z[i] = g->rings[r].z[from];
            if (g->has_m) made->rings[r].m[i] = g->rings[r].m[from];
        }
    }
    free(counts);
    return made;
}

/// Whether each ring is closed and has enough points; says so if not.
static bool rings_are_right(H h, const Geom *g) {
    for (uint32_t r = 0; r < g->parts; r++) {
        const Geom *ring = &g->rings[r];
        if (!ring->count) continue;
        size_t last = 2 * ((size_t)ring->count - 1);
        if (ring->xy[0] != ring->xy[last] || ring->xy[1] != ring->xy[last + 1]) {
            fail(h, "IllegalArgumentException: Points of LinearRing do not form a closed linestring");
            return false;
        }
        if (ring->count < 3) {
            fail(h, "IllegalArgumentException: Invalid number of points in LinearRing found %u - must be 0 or >= 3", ring->count);
            return false;
        }
    }
    return true;
}

enum { DEPTH_MAX = 512 };

API Geom *GEOSGeom_createCircularString_r(H h, Geom *s);
const char *wrong_parts(int type, Geom *const *parts, uint32_t count);

/// Whether a curved type can have these parts. If not, they are gone.
static bool parts_are_right(H h, int type, Bag *bag) {
    const char *wrong = wrong_parts(type, bag->items, bag->count);
    if (wrong) { fail(h, "IllegalArgumentException: %s", wrong); bag_drop(bag); return false; }
    return true;
}

static Geom *read_wkb(Bytes *b, int depth) {
    bool ok = true;
    if (b->at >= b->end) { fail(b->h, "ParseException: Unexpected EOF parsing WKB"); return NULL; }
    if (depth > DEPTH_MAX) { fail(b->h, "ParseException: Geometries are nested too deep"); return NULL; }
    b->swap = *b->at++ != 1;
    uint32_t code = take_u32(b, &ok);
    if (!ok) return NULL;
    uint32_t type = code & 0xffff, iso = type / 1000;
    type %= 1000;
    bool has_z = (code & 0x80000000u) || iso == 1 || iso == 3, has_m = (code & 0x40000000u) || iso == 2 || iso == 3;
    int32_t srid = code & 0x20000000u ? (int32_t)take_u32(b, &ok) : 0;
    if (type < 1 || type > 12 || iso > 3) {
        fail(b->h, "ParseException: Unknown WKB type %u", iso > 3 ? code & 0xffff : type);
        return NULL;
    }
    uint32_t count = ok && type != 1 ? take_u32(b, &ok) : 1;
    if (!ok) return NULL;
    uint64_t point = 8 * (2 + (uint64_t)has_z + has_m);
    Geom *g = NULL;
    if (type == 1) {
        if (!enough(b, 1, point)) return NULL;
        g = leaf_new(POINT, 1, has_z, has_m);
        take_points(b, g, 0, 1);
        // This is how WKB says empty.
        if (isnan(g->xy[0]) && isnan(g->xy[1])) { geom_free(g); g = leaf_new(POINT, 0, has_z, has_m); }
    } else if (type == 8) {
        if (!enough(b, count, point)) return NULL;
        Geom *s = sequence_new(count, has_z, has_m);
        take_points(b, s, 0, count);
        g = GEOSGeom_createCircularString_r(b->h, s);
        if (!g) return NULL;
    } else if (type == 2) {
        if (!enough(b, count, point)) return NULL;
        g = leaf_new(LINE, count, has_z, has_m);
        take_points(b, g, 0, count);
        if (count == 1) {
            geom_free(g);
            fail(b->h, "IllegalArgumentException: point array must contain 0 or >1 elements");
            return NULL;
        }
    } else if (type == 3) {
        if (!enough(b, count, 4)) return NULL;
        // Look at the counts first, so that all rings go in one block.
        uint32_t few[8], *counts = count <= 8 ? few : room(count * sizeof *counts);
        Bytes ahead = *b;
        for (uint32_t r = 0; r < count && ok; r++) {
            counts[r] = take_u32(&ahead, &ok);
            ok = ok && enough(&ahead, counts[r], point);
            if (ok) ahead.at += counts[r] * point;
        }
        if (ok) {
            uint32_t none = 0;
            g = count ? polygon_new(count, counts, has_z, has_m) : polygon_new(1, &none, has_z, has_m);
            for (uint32_t r = 0; r < count; r++) { b->at += 4; take_points(b, g, (uint32_t)g->offsets[r], counts[r]); }
            if (b->fix) { Geom *right = polygon_repaired(g); geom_free(g); g = right; }
            if (!rings_are_right(b->h, g)) { geom_free(g); g = NULL; }
        }
        if (counts != few) free(counts);
        if (!g) return NULL;
    } else {
        if (!enough(b, count, 9 - 4 * (count == 0))) return NULL;
        Bag bag = { 0 };
        for (uint32_t i = 0; i < count; i++) {
            Geom *child = read_wkb(b, depth + 1);
            bool fits = child && (type >= 7 || child->type == (int)(type == 4 ? POINT : type == 5 ? LINE : POLYGON));
            if (child && !fits) { fail(b->h, "ParseException: Bad geometry type encountered in collection"); geom_free(child); }
            if (!fits) { bag_drop(&bag); return NULL; }
            bag_add(&bag, child);
        }
        if (type > 8 && !parts_are_right(b->h, (int)type, &bag)) return NULL;
        g = bag_close_as(&bag, type == 4 ? MULTIPOINT : type == 5 ? MULTILINE : type == 6 ? MULTIPOLYGON : type == 7 ? COLLECTION : (int)type);
        if (count) g->has_z |= has_z;
        g->has_m |= has_m;
    }
    g->srid = srid;
    return g;
}

typedef struct { bool fix; } WKBReader, WKTReader;
typedef struct { int dims, order, flavor; bool srid; } WKBWriter;

API WKBReader *GEOSWKBReader_create_r(H h) { (void)h; WKBReader *r = room(sizeof *r); r->fix = false; return r; }
API void GEOSWKBReader_destroy_r(H h, WKBReader *r) { (void)h; free(r); }
API void GEOSWKBReader_setFixStructure_r(H h, WKBReader *r, char fix) { (void)h; r->fix = fix; }
API Geom *GEOSWKBReader_read_r(H h, WKBReader *r, const unsigned char *wkb, size_t size) {
    Bytes b = { wkb, wkb + size, h, r->fix, false };
    return read_wkb(&b, 0);
}
static int hex_value(unsigned char c) {
    if (c >= '0' && c <= '9') return c - '0';
    c |= 32;
    return c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
}
API Geom *GEOSWKBReader_readHEX_r(H h, WKBReader *r, const unsigned char *hex, size_t size) {
    if (size % 2) { fail(h, "ParseException: Premature end of HEX string"); return NULL; }
    uint8_t *bytes = room(size / 2);
    for (size_t i = 0; i < size / 2; i++) {
        int high = hex_value(hex[2 * i]), low = hex_value(hex[2 * i + 1]);
        if (high < 0 || low < 0) { fail(h, "ParseException: Invalid HEX char"); free(bytes); return NULL; }
        bytes[i] = (uint8_t)(high << 4 | low);
    }
    Geom *g = GEOSWKBReader_read_r(h, r, bytes, size / 2);
    free(bytes);
    return g;
}

/// A curve polygon always has a shell, but an empty one is written without.
static uint32_t parts_written(const Geom *g) { return g->type == CURVEPOLYGON && is_empty(g) ? 0 : g->parts; }

static size_t wkb_size(const Geom *g, int point) {
    if (is_collection(g)) {
        size_t size = 13;
        for (uint32_t i = 0; i < parts_written(g); i++) size += wkb_size(g->children[i], point);
        return size;
    }
    if (g->type == POINT) return 9 + (size_t)point;
    return 13 + (g->type == POLYGON ? 4 * (size_t)g->parts : 0) + g->count * (size_t)point;
}

static uint8_t *give_u32(uint8_t *to, uint32_t value, bool swap) {
    if (swap) value = __builtin_bswap32(value);
    memcpy(to, &value, 4);
    return to + 4;
}

static uint8_t *give_points(uint8_t *to, const Geom *g, bool z, bool m, bool swap) {
    if (!z && !m && !swap) { memcpy(to, g->xy, (size_t)g->count * 16); return to + (size_t)g->count * 16; }
    for (uint32_t i = 0; i < g->count; i++) {
        double values[4] = { g->xy[2 * i], g->xy[2 * i + 1] };
        int dims = 2;
        if (z) values[dims++] = g->z ? g->z[i] : NAN;
        if (m) values[dims++] = g->m ? g->m[i] : NAN;
        for (int d = 0; d < dims; d++, to += 8) {
            uint64_t bits;
            memcpy(&bits, &values[d], 8);
            if (swap) bits = __builtin_bswap64(bits);
            memcpy(to, &bits, 8);
        }
    }
    return to;
}

static uint8_t *write_wkb(uint8_t *to, const Geom *g, const WKBWriter *w, bool srid) {
    static const uint32_t CODES[] = { 1, 2, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12 };
    bool swap = w->order != 1, z = any_z(g) && w->dims >= 3, m = any_m(g) && w->dims >= (z ? 4 : 3);
    uint32_t code = CODES[g->type];
    if (w->flavor == 2) code += 1000u * z + 2000u * m;
    else code |= (z ? 0x80000000u : 0) | (m ? 0x40000000u : 0) | (srid ? 0x20000000u : 0);
    *to++ = (uint8_t)w->order;
    to = give_u32(to, code, swap);
    if (srid && w->flavor != 2) to = give_u32(to, (uint32_t)g->srid, swap);
    if (g->type == POINT) {
        if (g->count) return give_points(to, g, z, m, swap);
        double none[4] = { NAN, NAN, NAN, NAN };
        Geom empty = { .xy = none, .z = none + 2, .m = none + 3, .count = 1 };
        return give_points(to, &empty, z, m, swap);
    }
    if (is_collection(g)) {
        uint32_t parts = parts_written(g);
        to = give_u32(to, parts, swap);
        for (uint32_t i = 0; i < parts; i++) to = write_wkb(to, g->children[i], w, false);
        return to;
    }
    if (g->type != POLYGON) return give_points(give_u32(to, g->count, swap), g, z, m, swap);
    if (g->count == 0) return give_u32(to, 0, swap);
    to = give_u32(to, g->parts, swap);
    for (uint32_t r = 0; r < g->parts; r++) to = give_points(give_u32(to, g->rings[r].count, swap), &g->rings[r], z, m, swap);
    return to;
}

API WKBWriter *GEOSWKBWriter_create_r(H h) {
    (void)h;
    WKBWriter *w = room(sizeof *w);
    *w = (WKBWriter){ 4, 1, 1, false };
    return w;
}
API void GEOSWKBWriter_destroy_r(H h, WKBWriter *w) { (void)h; free(w); }
API void GEOSWKBWriter_setOutputDimension_r(H h, WKBWriter *w, int dims) {
    if (dims < 2 || dims > 4) fail(h, "IllegalArgumentException: WKB output dimension must be 2, 3, or 4"); else w->dims = dims;
}
API int GEOSWKBWriter_getOutputDimension_r(H h, const WKBWriter *w) { (void)h; return w->dims; }
API void GEOSWKBWriter_setByteOrder_r(H h, WKBWriter *w, int order) {
    if (order != 0 && order != 1) fail(h, "IllegalArgumentException: WKB output byte order out of range"); else w->order = order;
}
API int GEOSWKBWriter_getByteOrder_r(H h, const WKBWriter *w) { (void)h; return w->order; }
API void GEOSWKBWriter_setFlavor_r(H h, WKBWriter *w, int flavor) {
    if (flavor != 1 && flavor != 2) fail(h, "IllegalArgumentException: Invalid WKB output flavour"); else w->flavor = flavor;
}
API int GEOSWKBWriter_getFlavor_r(H h, const WKBWriter *w) { (void)h; return w->flavor; }
API void GEOSWKBWriter_setIncludeSRID_r(H h, WKBWriter *w, const char srid) { (void)h; w->srid = srid; }
API char GEOSWKBWriter_getIncludeSRID_r(H h, const WKBWriter *w) { (void)h; return w->srid; }
API unsigned char *GEOSWKBWriter_write_r(H h, WKBWriter *w, const Geom *g, size_t *size) {
    (void)h;
    uint8_t *bytes = room(wkb_size(g, 32) + 4);
    *size = (size_t)(write_wkb(bytes, g, w, w->srid && g->srid != 0) - bytes);
    return bytes;
}
API unsigned char *GEOSWKBWriter_writeHEX_r(H h, WKBWriter *w, const Geom *g, size_t *size) {
    size_t count;
    uint8_t *bytes = GEOSWKBWriter_write_r(h, w, g, &count), *hex = room(2 * count + 1);
    for (size_t i = 0; i < count; i++) {
        hex[2 * i] = (uint8_t)"0123456789ABCDEF"[bytes[i] >> 4];
        hex[2 * i + 1] = (uint8_t)"0123456789ABCDEF"[bytes[i] & 15];
    }
    hex[2 * count] = 0;
    free(bytes);
    *size = 2 * count;
    return hex;
}
API int GEOS_getWKBOutputDims_r(H h) { return h->wkb_dims; }
API int GEOS_setWKBOutputDims_r(H h, int dims) { int old = h->wkb_dims; h->wkb_dims = dims; return old; }
API int GEOS_getWKBByteOrder_r(H h) { return h->wkb_order; }
API int GEOS_setWKBByteOrder_r(H h, int order) { int old = h->wkb_order; h->wkb_order = order; return old; }
API Geom *GEOSGeomFromWKB_buf_r(H h, const unsigned char *wkb, size_t size) { WKBReader r = { false }; return GEOSWKBReader_read_r(h, &r, wkb, size); }
API Geom *GEOSGeomFromHEX_buf_r(H h, const unsigned char *hex, size_t size) { WKBReader r = { false }; return GEOSWKBReader_readHEX_r(h, &r, hex, size); }
API unsigned char *GEOSGeomToWKB_buf_r(H h, const Geom *g, size_t *size) {
    WKBWriter w = { h->wkb_dims, h->wkb_order, 1, false };
    return GEOSWKBWriter_write_r(h, &w, g, size);
}
API unsigned char *GEOSGeomToHEX_buf_r(H h, const Geom *g, size_t *size) {
    WKBWriter w = { h->wkb_dims, h->wkb_order, 1, false };
    return GEOSWKBWriter_writeHEX_r(h, &w, g, size);
}

// WKT.

typedef struct { const char *at; H h; bool fix; int depth; } Reader;

static void skip(Reader *r) { while (*r->at == ' ' || *r->at == '\n' || *r->at == '\t' || *r->at == '\r') r->at++; }
static bool is_letter(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }

/// Say what stands here instead of what was `expected`.
static void complain(Reader *r, const char *expected) {
    skip(r);
    const char *p = r->at;
    double value;
    if (!*p) fail(r->h, "ParseException: Expected %s but encountered end of stream", expected);
    else if (*p == '(' || *p == ')' || *p == ',') fail(r->h, "ParseException: Expected %s but encountered '%c'", expected, *p);
    else if (read_number(&p, &value)) fail(r->h, "ParseException: Expected %s but encountered number: '%.*s'", expected, (int)(p - r->at), r->at);
    else {
        int length = 0;
        while (r->at[length] && !strchr(" \n\t\r(),", r->at[length])) length++;
        fail(r->h, "ParseException: Expected %s but encountered word: '%.*s'", expected, length, r->at);
    }
}

/// The next word in capitals, without reading past it. Answers its length.
static int word(Reader *r, char *into, int size) {
    skip(r);
    int length = 0;
    while (is_letter(r->at[length]) && length < size - 1) { into[length] = r->at[length] & ~32; length++; }
    into[length] = 0;
    return length;
}
static bool take_word(Reader *r, const char *wanted) {
    char text[24];
    int length = word(r, text, sizeof text);
    if (strcmp(text, wanted) != 0) return false;
    r->at += length;
    return true;
}
static bool take_char(Reader *r, char c) {
    skip(r);
    if (*r->at != c) return false;
    r->at++;
    return true;
}

typedef struct { double *values; uint32_t count, room; int dims; bool z, m, known; } Points;

/// Whether this geometry has Z and M, as words before it said or as its first point shows.
static bool read_point(Reader *r, Points *p) {
    double values[4];
    int dims = 0;
    while (dims < 4) {
        skip(r);
        const char *before = r->at;
        if (*before == ',' || *before == ')' || *before == '(' || !*before) break;
        if (!read_number(&r->at, &values[dims])) break;
        dims++;
    }
    if (dims < 2) { complain(r, "number"); return false; }
    if (!p->known) { p->known = true; p->z = dims >= 3; p->m = dims == 4; p->dims = dims; }
    if (dims != p->dims) {
        if (dims < p->dims) complain(r, "number"); else complain(r, ", or )");
        return false;
    }
    if (p->count == p->room) {
        p->room = 2 * p->room + 16;
        p->values = realloc(p->values, p->room * sizeof(double[4]));
        if (!p->values) abort();
    }
    memcpy(p->values + 4 * (size_t)p->count++, values, sizeof values);
    return true;
}
/// Either EMPTY or points in parentheses.
static bool read_points(Reader *r, Points *p) {
    if (take_word(r, "EMPTY")) return true;
    if (!take_char(r, '(')) { complain(r, "word"); return false; }
    do { if (!read_point(r, p)) return false; } while (take_char(r, ','));
    if (take_char(r, ')')) return true;
    complain(r, "word");
    return false;
}
static void store(Geom *g, const Points *p, uint32_t from, uint32_t to_start, uint32_t count) {
    for (uint32_t i = 0; i < count; i++) {
        const double *values = p->values + 4 * (size_t)(from + i);
        uint32_t at = to_start + i;
        g->xy[2 * (size_t)at] = values[0];
        g->xy[2 * (size_t)at + 1] = values[1];
        if (g->has_z) g->z[at] = values[2];
        if (g->has_m) g->m[at] = values[g->has_z ? 3 : 2];
    }
}

API Geom *GEOSGeom_createPoint_r(H h, Geom *s);
API Geom *GEOSGeom_createLineString_r(H h, Geom *s);
API Geom *GEOSGeom_createLinearRing_r(H h, Geom *s);

static Geom *read_leaf(Reader *r, int type, Points p) {
    Geom *g = NULL;
    uint32_t few[8], *counts = few, rings = 0, room_for = 8;
    if (type == POLYGON) {
        if (take_word(r, "EMPTY")) { few[0] = 0; rings = 1; }
        else if (!take_char(r, '(')) { complain(r, "word"); goto done; }
        else {
            do {
                uint32_t before = p.count;
                if (!read_points(r, &p)) goto done;
                if (rings == room_for) {
                    uint32_t *more = room(2 * room_for * sizeof *more);
                    memcpy(more, counts, rings * sizeof *more);
                    if (counts != few) free(counts);
                    counts = more;
                    room_for *= 2;
                }
                counts[rings++] = p.count - before;
            } while (take_char(r, ','));
            if (!take_char(r, ')')) { complain(r, "word"); goto done; }
        }
        g = polygon_new(rings, counts, p.z, p.m);
        store(g, &p, 0, 0, p.count);
        if (r->fix) { Geom *right = polygon_repaired(g); geom_free(g); g = right; }
        if (!rings_are_right(r->h, g)) { geom_free(g); g = NULL; }
    } else if (read_points(r, &p)) {
        if (type == RING && r->fix && p.count) {
            const double *first = p.values, *last = p.values + 4 * (size_t)(p.count - 1);
            bool open = first[0] != last[0] || first[1] != last[1];
            uint32_t want = p.count + open;
            Geom *s = sequence_new(want, p.z, p.m);
            store(s, &p, 0, 0, p.count);
            for (uint32_t i = p.count; i < want; i++) store(s, &p, 0, i, 1);
            g = GEOSGeom_createLinearRing_r(r->h, s);
        } else {
            Geom *s = sequence_new(p.count, p.z, p.m);
            store(s, &p, 0, 0, p.count);
            g = type == POINT ? GEOSGeom_createPoint_r(r->h, s) : type == RING ? GEOSGeom_createLinearRing_r(r->h, s) : type == ARCS ? GEOSGeom_createCircularString_r(r->h, s) : GEOSGeom_createLineString_r(r->h, s);
        }
    }
done:
    if (counts != few) free(counts);
    free(p.values);
    return g;
}

static Geom *read_tagged(Reader *r);

static bool next_is_name(Reader *r) {
    char text[24];
    return word(r, text, sizeof text) && strcmp(text, "EMPTY") != 0;
}

static Geom *read_body(Reader *r, int type, Points form) {
    if (!is_collection_type(type)) return read_leaf(r, type, form);
    Bag bag = { 0 };
    if (!take_word(r, "EMPTY")) {
        if (!take_char(r, '(')) { complain(r, "word"); return NULL; }
        bool bare = false;
        skip(r);
        if (type == MULTIPOINT) bare = *r->at != '(' && !is_letter(*r->at);
        do {
            Geom *child = NULL;
            if (type == COLLECTION) {
                child = read_tagged(r);
                if (child && form.known && !is_empty(child) && (any_z(child) != form.z || any_m(child) != form.m)) {
                    fail(r->h, "ParseException: Cannot mix dimensionality in a geometry.");
                    geom_free(child);
                    child = NULL;
                }
            } else if (type > COLLECTION && next_is_name(r)) {
                child = read_tagged(r);
            } else if (bare) {
                Points one = form;
                if (read_point(r, &one)) { child = leaf_new(POINT, 1, one.z, one.m); store(child, &one, 0, 0, 1); }
                free(one.values);
            } else {
                child = read_leaf(r, type == MULTIPOINT ? POINT : type == MULTIPOLYGON || type == MULTISURFACE ? POLYGON : LINE, form);
            }
            if (!child) { bag_drop(&bag); return NULL; }
            if (type != COLLECTION && !form.known && child->count) { form.known = true; form.z = child->has_z; form.m = child->has_m; form.dims = 2 + form.z + form.m; }
            bag_add(&bag, child);
        } while (take_char(r, ','));
        if (!take_char(r, ')')) { complain(r, "word"); bag_drop(&bag); return NULL; }
    }
    if (type > COLLECTION && !parts_are_right(r->h, type, &bag)) return NULL;
    Geom *g = bag_close_as(&bag, type);
    if (g->parts) g->has_z |= form.z;
    g->has_m |= form.m;
    return g;
}

static Geom *read_tagged(Reader *r) {
    static const char *const NAMES[] = { "POINT", "LINESTRING", "LINEARRING", "POLYGON", "MULTIPOINT", "MULTILINESTRING", "MULTIPOLYGON",
                                         "GEOMETRYCOLLECTION", "CIRCULARSTRING", "COMPOUNDCURVE", "CURVEPOLYGON", "MULTICURVE", "MULTISURFACE" };
    char name[24];
    int length = word(r, name, sizeof name);
    if (length == 0) { complain(r, "word"); return NULL; }
    if (r->depth > DEPTH_MAX) { fail(r->h, "ParseException: Geometries are nested too deep"); return NULL; }
    Points form = { .dims = 2 };
    int type = -1;
    for (int t = 0; t < 13 && type < 0; t++) {
        size_t own = strlen(NAMES[t]);
        if (strncmp(name, NAMES[t], own) != 0) continue;
        const char *rest = name + own;
        // Z and M may stand right after the name.
        if (*rest && strcmp(rest, "Z") != 0 && strcmp(rest, "M") != 0 && strcmp(rest, "ZM") != 0) continue;
        type = t;
        form.z = *rest == 'Z';
        form.m = *rest && rest[strlen(rest) - 1] == 'M';
        form.known = *rest != 0;
    }
    if (type < 0) { fail(r->h, "ParseException: Unknown type: '%s'", name); return NULL; }
    r->at += length;
    if (!form.known) {
        if (take_word(r, "ZM")) form.z = form.m = form.known = true;
        else if (take_word(r, "Z")) form.z = form.known = true;
        else if (take_word(r, "M")) form.m = form.known = true;
    }
    form.dims = 2 + form.z + form.m;
    r->depth++;
    Geom *g = read_body(r, type, form);
    r->depth--;
    return g;
}

typedef struct { int precision, dims; bool trim, old_3d; } WKTWriter;

API WKTReader *GEOSWKTReader_create_r(H h) { return GEOSWKBReader_create_r(h); }
API void GEOSWKTReader_destroy_r(H h, WKTReader *r) { (void)h; free(r); }
API void GEOSWKTReader_setFixStructure_r(H h, WKTReader *r, char fix) { (void)h; r->fix = fix; }
API Geom *GEOSWKTReader_read_r(H h, WKTReader *reader, const char *wkt) {
    Reader r = { wkt, h, reader->fix, 0 };
    Geom *g = read_tagged(&r);
    if (!g) return NULL;
    skip(&r);
    if (!*r.at) return g;
    fail(h, "ParseException: Unexpected text after end of geometry");
    geom_free(g);
    return NULL;
}

static void say_points(Text *t, const Geom *g, const WKTWriter *w, bool z, bool m, bool each) {
    if (g->count == 0) { say(t, "EMPTY"); return; }
    say(t, "(");
    for (uint32_t i = 0; i < g->count; i++) {
        if (i) say(t, ", ");
        if (each) say(t, "(");
        double values[4] = { g->xy[2 * (size_t)i], g->xy[2 * (size_t)i + 1] };
        int dims = 2;
        if (z) values[dims++] = g->z ? g->z[i] : NAN;
        if (m) values[dims++] = g->m ? g->m[i] : NAN;
        for (int d = 0; d < dims; d++) {
            if (d) say(t, " ");
            if (w->trim) say_trimmed(t, values[d], w->precision < 0 ? 16 : w->precision);
            else say_padded(t, values[d], w->precision < 0 ? 16 : w->precision);
        }
        if (each) say(t, ")");
    }
    say(t, ")");
}
static void say_body(Text *t, const Geom *g, const WKTWriter *w, bool z, bool m);
static void say_tagged(Text *t, const Geom *g, const WKTWriter *w) {
    static const char *const NAMES[] = { "POINT", "LINESTRING", "LINEARRING", "POLYGON", "MULTIPOINT", "MULTILINESTRING", "MULTIPOLYGON", "GEOMETRYCOLLECTION",
                                         "CIRCULARSTRING", "COMPOUNDCURVE", "CURVEPOLYGON", "MULTICURVE", "MULTISURFACE" };
    bool z = any_z(g) && w->dims >= 3, m = any_m(g) && w->dims >= (z ? 4 : 3);
    say(t, NAMES[g->type]);
    if (w->old_3d) say(t, m && !z ? " M " : " ");
    else say(t, z && m ? " ZM " : z ? " Z " : m ? " M " : " ");
    say_body(t, g, w, z, m);
}
static void say_body(Text *t, const Geom *g, const WKTWriter *w, bool z, bool m) {
    if (g->type == POLYGON && g->count) {
        say(t, "(");
        for (uint32_t r = 0; r < g->parts; r++) { if (r) say(t, ", "); say_points(t, &g->rings[r], w, z, m, false); }
        say(t, ")");
    } else if (is_collection(g) && parts_written(g)) {
        say(t, "(");
        for (uint32_t i = 0; i < g->parts; i++) {
            if (i) say(t, ", ");
            if (g->type == COLLECTION || g->children[i]->type > COLLECTION) say_tagged(t, g->children[i], w); else say_body(t, g->children[i], w, z, m);
        }
        say(t, ")");
    } else if (!is_collection(g) && g->type != POLYGON) {
        say_points(t, g, w, z, m, false);
    } else {
        say(t, "EMPTY");
    }
}

API WKTWriter *GEOSWKTWriter_create_r(H h) {
    (void)h;
    WKTWriter *w = room(sizeof *w);
    *w = (WKTWriter){ .precision = -1, .dims = 4, .trim = true };
    return w;
}
API void GEOSWKTWriter_destroy_r(H h, WKTWriter *w) { (void)h; free(w); }
API void GEOSWKTWriter_setTrim_r(H h, WKTWriter *w, char trim) { (void)h; w->trim = trim; }
API void GEOSWKTWriter_setRoundingPrecision_r(H h, WKTWriter *w, int precision) { (void)h; w->precision = precision; }
API void GEOSWKTWriter_setOutputDimension_r(H h, WKTWriter *w, int dims) {
    if (dims < 2 || dims > 4) fail(h, "IllegalArgumentException: WKT output dimension must be 2, 3, or 4"); else w->dims = dims;
}
API int GEOSWKTWriter_getOutputDimension_r(H h, WKTWriter *w) { (void)h; return w->dims; }
API void GEOSWKTWriter_setOld3D_r(H h, WKTWriter *w, int old) { (void)h; w->old_3d = old; }
API char *GEOSWKTWriter_write_r(H h, WKTWriter *w, const Geom *g) {
    (void)h;
    Text t = { 0 };
    say_tagged(&t, g, w);
    return finish(&t);
}
API Geom *GEOSGeomFromWKT_r(H h, const char *wkt) { WKTReader r = { false }; return GEOSWKTReader_read_r(h, &r, wkt); }
API char *GEOSGeomToWKT_r(H h, const Geom *g) {
    WKTWriter w = { .precision = 16, .dims = 2, .trim = false };
    return GEOSWKTWriter_write_r(h, &w, g);
}

// GeoJSON. Parsed to a small tree first, for the names can come in any order.

enum { NOTHING, BOOLEAN, NUMBER, STRING, ARRAY, OBJECT };
typedef struct Value { int kind; double number; const char *text; int length; struct Value *items; uint32_t count, room; } Value;
typedef struct { const char *start, *at; H h; } Json;

static void value_free(Value *v) { for (uint32_t i = 0; i < v->count; i++) value_free(&v->items[i]); free(v->items); }
static const char *kind_name(const Value *v) { return (const char *[]){ "null", "boolean", "number", "string", "array", "object" }[v->kind]; }

static bool json_wrong(Json *j, const char *what) {
    int line = 1, column = 1;
    for (const char *p = j->start; p < j->at; p++) { if (*p == '\n') { line++; column = 1; } else column++; }
    fail(j->h, "ParseException: Error parsing JSON: '[json.exception.parse_error.101] parse error at line %d, column %d: syntax error while parsing value - %s'",
         line, column, *j->at ? what : "unexpected end of input");
    return false;
}
static void json_skip(Json *j) { while (*j->at == ' ' || *j->at == '\n' || *j->at == '\t' || *j->at == '\r') j->at++; }
static bool json_string(Json *j, Value *v) {
    v->kind = STRING;
    v->text = ++j->at;
    while (*j->at && *j->at != '"') j->at += j->at[0] == '\\' && j->at[1] ? 2 : 1;
    if (!*j->at) return json_wrong(j, "invalid string");
    v->length = (int)(j->at++ - v->text);
    return true;
}
static Value *item_new(Value *v) {
    if (v->count == v->room) {
        v->room = 2 * v->room + 2;
        v->items = realloc(v->items, v->room * sizeof(Value));
        if (!v->items) abort();
    }
    memset(&v->items[v->count], 0, sizeof(Value));
    return &v->items[v->count++];
}
static bool json_value(Json *j, Value *v, int depth) {
    json_skip(j);
    char c = *j->at;
    if (depth > DEPTH_MAX) return json_wrong(j, "nested too deep");
    if (c == '"') return json_string(j, v);
    if (c == '{' || c == '[') {
        char end = c == '{' ? '}' : ']';
        v->kind = c == '{' ? OBJECT : ARRAY;
        j->at++;
        json_skip(j);
        if (*j->at == end) { j->at++; return true; }
        while (true) {
            if (c == '{') {
                // Names and values take turns in `items`.
                json_skip(j);
                if (*j->at != '"') return json_wrong(j, "expected string literal");
                if (!json_string(j, item_new(v))) return false;
                json_skip(j);
                if (*j->at++ != ':') { j->at--; return json_wrong(j, "expected ':'"); }
            }
            if (!json_value(j, item_new(v), depth + 1)) return false;
            json_skip(j);
            if (*j->at == ',') { j->at++; continue; }
            if (*j->at != end) return json_wrong(j, "unexpected character");
            j->at++;
            return true;
        }
    }
    if (strncmp(j->at, "true", 4) == 0) { v->kind = BOOLEAN; v->number = 1; j->at += 4; return true; }
    if (strncmp(j->at, "false", 5) == 0) { v->kind = BOOLEAN; j->at += 5; return true; }
    if (strncmp(j->at, "null", 4) == 0) { j->at += 4; return true; }
    v->kind = NUMBER;
    if ((c == '-' || (c >= '0' && c <= '9')) && read_number(&j->at, &v->number)) return true;
    return json_wrong(j, "invalid literal");
}

static const Value *member(H h, const Value *v, const char *name, bool say_so) {
    if (v->kind != OBJECT) {
        fail(h, "ParseException: Error parsing JSON: '[json.exception.type_error.304] cannot use at() with %s'", kind_name(v));
        return NULL;
    }
    for (uint32_t i = 0; i < v->count; i += 2)
        if ((size_t)v->items[i].length == strlen(name) && memcmp(v->items[i].text, name, strlen(name)) == 0) return &v->items[i + 1];
    if (say_so) fail(h, "ParseException: Error parsing JSON: '[json.exception.out_of_range.403] key '%s' not found'", name);
    return NULL;
}
static bool want_array(H h, const Value *v) {
    if (v->kind == ARRAY) return true;
    fail(h, "ParseException: Error parsing JSON: '[json.exception.type_error.302] type must be array, but is %s'", kind_name(v));
    return false;
}
static bool json_position(H h, const Value *v, double *values, int *dims) {
    if (!want_array(h, v)) return false;
    for (uint32_t i = 0; i < v->count; i++) {
        if (v->items[i].kind != NUMBER) {
            fail(h, "ParseException: Error parsing JSON: '[json.exception.type_error.302] type must be number, but is %s'", kind_name(&v->items[i]));
            return false;
        }
        if (i < 3) values[i] = v->items[i].number;
    }
    if (v->count < 2) { fail(h, "ParseException: Expected two or three coordinates found one"); return false; }
    if (v->count > 3) { fail(h, "ParseException: Expected two or three coordinates found more than three"); return false; }
    *dims = (int)v->count;
    return true;
}
static bool json_has_z(const Value *v) {
    for (uint32_t i = 0; i < v->count; i++) if (v->items[i].kind == ARRAY && v->items[i].count == 3) return true;
    return false;
}
static bool json_points(H h, const Value *v, Geom *g, uint32_t from) {
    for (uint32_t i = 0; i < v->count; i++) {
        double values[3];
        int dims;
        if (!json_position(h, &v->items[i], values, &dims)) return false;
        g->xy[2 * (size_t)(from + i)] = values[0];
        g->xy[2 * (size_t)(from + i) + 1] = values[1];
        if (g->has_z) g->z[from + i] = dims == 3 ? values[2] : NAN;
    }
    return true;
}
static Geom *json_leaf(H h, const Value *v, int type) {
    if (!want_array(h, v)) return NULL;
    if (type == POINT) {
        if (v->count == 0) return empty_new(POINT);
        double values[3];
        int dims;
        if (!json_position(h, v, values, &dims)) return NULL;
        Geom *g = leaf_new(POINT, 1, dims == 3, false);
        memcpy(g->xy, values, 16);
        if (dims == 3) g->z[0] = values[2];
        return g;
    }
    if (type == LINE) {
        Geom *s = sequence_new(v->count, json_has_z(v), false);
        if (json_points(h, v, s, 0)) return GEOSGeom_createLineString_r(h, s);
        geom_free(s);
        return NULL;
    }
    if (v->count == 0) return empty_new(POLYGON);
    bool z = false;
    uint32_t *counts = room(v->count * sizeof *counts);
    for (uint32_t r = 0; r < v->count; r++) {
        if (!want_array(h, &v->items[r])) { free(counts); return NULL; }
        counts[r] = v->items[r].count;
        z |= json_has_z(&v->items[r]);
    }
    Geom *g = polygon_new(v->count, counts, z, false);
    free(counts);
    bool ok = true;
    for (uint32_t r = 0; r < v->count && ok; r++) ok = json_points(h, &v->items[r], g, (uint32_t)g->offsets[r]);
    if (ok && rings_are_right(h, g)) return g;
    geom_free(g);
    return NULL;
}
static Geom *json_geometry(H h, const Value *v) {
    const Value *type = member(h, v, "type", true);
    if (!type) return NULL;
    if (type->kind != STRING) {
        fail(h, "ParseException: Error parsing JSON: '[json.exception.type_error.302] type must be string, but is %s'", kind_name(type));
        return NULL;
    }
#define IS(name) ((size_t)type->length == strlen(name) && memcmp(type->text, name, strlen(name)) == 0)
    if (IS("Feature")) {
        const Value *inner = member(h, v, "geometry", true);
        return inner ? json_geometry(h, inner) : NULL;
    }
    bool features = IS("FeatureCollection");
    if (features || IS("GeometryCollection")) {
        const Value *list = member(h, v, features ? "features" : "geometries", true);
        if (!list || !want_array(h, list)) return NULL;
        Bag bag = { 0 };
        for (uint32_t i = 0; i < list->count; i++) {
            Geom *child = json_geometry(h, &list->items[i]);
            if (!child) { bag_drop(&bag); return NULL; }
            bag_add(&bag, child);
        }
        return bag_close_as(&bag, COLLECTION);
    }
    int own = IS("Point") ? POINT : IS("LineString") ? LINE : IS("Polygon") ? POLYGON : IS("MultiPoint") ? MULTIPOINT
        : IS("MultiLineString") ? MULTILINE : IS("MultiPolygon") ? MULTIPOLYGON : -1;
#undef IS
    if (own < 0) { fail(h, "ParseException: Unknown geometry type!"); return NULL; }
    const Value *coordinates = member(h, v, "coordinates", true);
    if (!coordinates || !want_array(h, coordinates)) return NULL;
    if (own < MULTIPOINT) return json_leaf(h, coordinates, own);
    Bag bag = { 0 };
    for (uint32_t i = 0; i < coordinates->count; i++) {
        Geom *child = json_leaf(h, &coordinates->items[i], own == MULTIPOINT ? POINT : own == MULTILINE ? LINE : POLYGON);
        if (!child) { bag_drop(&bag); return NULL; }
        bag_add(&bag, child);
    }
    return bag_close_as(&bag, own);
}

API void *GEOSGeoJSONReader_create_r(H h) { return GEOSWKBReader_create_r(h); }
API void GEOSGeoJSONReader_destroy_r(H h, void *r) { (void)h; free(r); }
API Geom *GEOSGeoJSONReader_readGeometry_r(H h, void *reader, const char *text) {
    (void)reader;
    Json j = { text, text, h };
    Value v = { 0 };
    Geom *g = NULL;
    if (json_value(&j, &v, 0)) {
        json_skip(&j);
        if (*j.at) json_wrong(&j, "expected end of input"); else g = json_geometry(h, &v);
    }
    value_free(&v);
    return g;
}

/// As the JSON library that GEOS uses writes a number.
static void say_json_number(Text *t, double value) {
    if (!isfinite(value)) { say(t, "null"); return; }
    if (value == 0) { say(t, signbit(value) ? "-0.0" : "0.0"); return; }
    uint8_t digits[20];
    int32_t exponent;
    int count = shortest_digits(value, digits, &exponent);
    char text[64];
    int at = 0;
    if (value < 0) text[at++] = '-';
    if (exponent >= -4 && exponent < 15) {
        if (exponent < 0) { text[at++] = '0'; text[at++] = '.'; for (int i = -1; i > exponent; i--) text[at++] = '0'; }
        for (int i = 0; i < count || i <= exponent; i++) {
            if (i == exponent + 1 && exponent >= 0) text[at++] = '.';
            text[at++] = i < count ? (char)('0' + digits[i]) : '0';
        }
        if (exponent >= 0 && count <= exponent + 1) { text[at++] = '.'; text[at++] = '0'; }
    } else {
        text[at++] = (char)('0' + digits[0]);
        if (count > 1) text[at++] = '.';
        for (int i = 1; i < count; i++) text[at++] = (char)('0' + digits[i]);
        at += snprintf(text + at, 16, "e%c%02d", exponent < 0 ? '-' : '+', abs(exponent));
    }
    put(t, text, (size_t)at);
}

typedef struct { Text t; int indent, level, dims; } JsonWriter;
static void json_line(JsonWriter *w) {
    if (w->indent < 0) return;
    say(&w->t, "\n");
    for (int i = 0; i < w->indent * w->level; i++) say(&w->t, " ");
}
static void json_open(JsonWriter *w, char c) { put(&w->t, &c, 1); w->level++; }
static void json_next(JsonWriter *w, bool first) { if (!first) say(&w->t, ","); json_line(w); }
static void json_close(JsonWriter *w, char c, bool any) { w->level--; if (any) json_line(w); put(&w->t, &c, 1); }
static void json_name(JsonWriter *w, const char *name) { say(&w->t, "\""); say(&w->t, name); say(&w->t, w->indent < 0 ? "\":" : "\": "); }

static void json_point(JsonWriter *w, const Geom *g, uint32_t i) {
    json_open(w, '[');
    json_next(w, true); say_json_number(&w->t, g->xy[2 * (size_t)i]);
    json_next(w, false); say_json_number(&w->t, g->xy[2 * (size_t)i + 1]);
    if (g->z && w->dims >= 3 && !isnan(g->z[i])) { json_next(w, false); say_json_number(&w->t, g->z[i]); }
    json_close(w, ']', true);
}
static void json_line_of(JsonWriter *w, const Geom *g) {
    json_open(w, '[');
    for (uint32_t i = 0; i < g->count; i++) { json_next(w, i == 0); json_point(w, g, i); }
    json_close(w, ']', g->count > 0);
}
static void json_coordinates(JsonWriter *w, const Geom *g) {
    if (g->type == POINT) {
        if (g->count) json_point(w, g, 0); else say(&w->t, "[]");
    } else if (g->type == LINE || g->type == RING) {
        json_line_of(w, g);
    } else {
        json_open(w, '[');
        for (uint32_t i = 0; i < g->parts; i++) {
            json_next(w, i == 0);
            if (g->type == POLYGON) json_line_of(w, &g->rings[i]); else json_coordinates(w, g->children[i]);
        }
        json_close(w, ']', g->parts > 0);
    }
}
static void json_write(JsonWriter *w, const Geom *g) {
    static const char *const NAMES[] = { "Point", "LineString", "LineString", "Polygon", "MultiPoint", "MultiLineString", "MultiPolygon", "GeometryCollection" };
    json_open(w, '{');
    json_next(w, true); json_name(w, "type"); say(&w->t, "\""); say(&w->t, NAMES[g->type]); say(&w->t, "\"");
    json_next(w, false);
    if (g->type == COLLECTION) {
        json_name(w, "geometries");
        json_open(w, '[');
        for (uint32_t i = 0; i < g->parts; i++) { json_next(w, i == 0); json_write(w, g->children[i]); }
        json_close(w, ']', g->parts > 0);
    } else {
        json_name(w, "coordinates");
        json_coordinates(w, g);
    }
    json_close(w, '}', true);
}

typedef struct { int dims; } GeoJSONWriter;
API GeoJSONWriter *GEOSGeoJSONWriter_create_r(H h) { (void)h; GeoJSONWriter *w = room(sizeof *w); w->dims = 3; return w; }
API void GEOSGeoJSONWriter_destroy_r(H h, GeoJSONWriter *w) { (void)h; free(w); }
API void GEOSGeoJSONWriter_setOutputDimension_r(H h, GeoJSONWriter *w, int dims) { (void)h; w->dims = dims; }
API int GEOSGeoJSONWriter_getOutputDimension_r(H h, GeoJSONWriter *w) { (void)h; return w->dims; }
API char *GEOSGeoJSONWriter_writeGeometry_r(H h, GeoJSONWriter *writer, const Geom *g, int indent) {
    (void)h;
    JsonWriter w = { .indent = indent, .dims = writer->dims };
    json_write(&w, g);
    return finish(&w.t);
}
