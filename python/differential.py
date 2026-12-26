"""Compare the Blood library with Shapely on seeded synthetic geometry. Any unexplained difference fails.

    PYTHONDONTWRITEBYTECODE=1 PYTHONPATH=python <python with shapely> python/differential.py --rounds 20

Where the two differ, exact.py decides in rational arithmetic; only a proven GEOS error is let through.
"""

from __future__ import annotations

import argparse
import sys
import time
from collections import Counter

import numpy as np
import shapely
from shapely import affinity
from shapely.geometry import MultiPolygon, Polygon, box

import exact
from blood_geometry import VALIDITY, BoxTree, Collection, orientation, relate, relate_one, to_shapely

EXACT_SAMPLE = 40  # Pairs per batch that rational arithmetic checks whether or not anyone disagrees.
EXACT_EDGES_MAX = 400
GRID_QUERIES_MIN = 64  # As in library.blood.
GRID_REPEATS = 16
CLIP_TOLERANCE = 2.0**-48  # Of the largest coordinate squared, for areas and symmetric differences.


class Report:
    def __init__(self):
        self.compared, self.geos_errors, self.failures = Counter(), Counter(), []

    def fail(self, check: str, detail: str):
        self.failures.append(f"{check}: {detail}")


def polygonal(geometry):
    """The polygon parts of what an overlay left, without lines and points."""
    parts = [p for p in shapely.get_parts(shapely.get_parts(geometry)) if p.geom_type == "Polygon" and not p.is_empty]
    return parts[0] if len(parts) == 1 else MultiPolygon(parts)


# Fixtures. Each answers valid polygons or multipolygons, many of them degenerate on purpose.

def grid_cells(rng, size=5):
    """A union of unit squares: shared edges, holes, parts and holes that meet at corners."""
    chosen = rng.random((size, size)) < rng.uniform(0.3, 0.8)
    return polygonal(shapely.union_all([box(x, y, x + 1, y + 1) for x, y in np.argwhere(chosen).tolist()]))


def grid_triangles(rng, size=4):
    """A union of half squares, which adds diagonals through grid points."""
    triangles = []
    for x in range(size):
        for y in range(size):
            corners = [(x, y), (x + 1, y), (x + 1, y + 1), (x, y + 1)]
            turn = int(rng.integers(2))
            for half in range(2):
                if rng.random() < 0.5:
                    triangles.append(Polygon([corners[(turn + 2 * half + i) % 4] for i in range(3)]))
    return polygonal(shapely.union_all(triangles))


def small_ring(rng, size=6):
    """A valid ring of a few integer points, often with collinear runs and vertices on lines of others."""
    for _ in range(200):
        ring = Polygon(rng.integers(0, size, (int(rng.integers(3, 8)), 2)).astype(float))
        if ring.is_valid and ring.area > 0:
            return ring
    return box(0, 0, 1, 1)


def star(rng, points=None, centre=(3.0, 3.0), radius=3.0):
    points = points or int(rng.integers(4, 40))
    angles = np.sort(rng.uniform(0, 2 * np.pi, points))
    radii = radius * rng.uniform(0.3, 1, points)
    shape = Polygon(np.c_[centre[0] + radii * np.cos(angles), centre[1] + radii * np.sin(angles)])
    return shape if shape.is_valid and shape.area > 0 else box(1, 1, 4, 4)


def holed(rng):
    """A star with holes, some with an island inside, some touching the shell at a point."""
    shape = star(rng, 24)
    for _ in range(int(rng.integers(1, 6))):
        centre = rng.uniform(1.5, 4.5, 2)
        shape = polygonal(shape.difference(star(rng, 6, centre, 0.5)))
        shape = polygonal(shape.union(star(rng, 4, centre, 0.1)))
    return shape


def nested(rng):
    """Squares within squares, alternately land and water, with corners on the edges around them."""
    parts, low, high = [], 0.0, 8.0
    while high - low >= 2 and len(parts) < 4:
        middle = (low + high) / 2
        diamond = [(middle, low), (high, middle), (middle, high), (low, middle)]
        parts.append(Polygon([(low, low), (high, low), (high, high), (low, high)], [diamond]) if rng.random() < 0.5
                     else Polygon([(low, low), (high, low), (high, high), (low, high)],
                                  [[(low + 1, low + 1), (high - 1, low + 1), (high - 1, high - 1), (low + 1, high - 1)]]))
        low, high = low + 2, high - 2
    return MultiPolygon(parts)


def needles(rng):
    """Wedges and cracks so thin that both sides cross a line within an ulp or so."""
    tip, end = rng.uniform(0, 1, 2), rng.uniform(5, 8, 2)
    ulps = rng.integers(1, 6, 3) * 2.0**-50
    crack = [tuple(tip), (end[0], end[1]), (end[0], end[1] + ulps[0])]
    if rng.random() < 0.5:
        return Polygon(crack)
    # The crack comes in from a corner of a square.
    return Polygon([crack[1], tuple(tip), crack[2], (end[0], 9), (-1, 9), (-1, -1), (end[0], -1)])


def pinched_cracks(rng):
    """Two holes, or a hole and the shell, that touch at a point, with a crack of an ulp or so on either side of it."""
    x, y = rng.integers(0, 4, 2).tolist()
    ulps = rng.integers(0, 4, 4) * 2.0**-51
    below = [(x, y), (9, y - ulps[0]), (9, y - 2), (-9, y - 2), (-9, y - ulps[1])]
    above = [(x, y), (9, y + ulps[2]), (9, y + 2), (-9, y + 2), (-9, y + ulps[3])]
    if rng.random() < 0.5:
        return Polygon([(-20, -20), (20, -20), (20, 20), (-20, 20)], [below, above])
    return MultiPolygon([Polygon(below), Polygon(above)])


def near_cuts(rng):
    """Land above a long edge, with inlets that reach down to an ulp or two from it, near lines that cut it. Rounding a
    cut can put the edge on the other side of the tip of an inlet."""
    start, end = (-3.0, float(rng.uniform(0, 4))), (9.0, float(rng.uniform(0, 4)))
    tips = np.sort(rng.integers(0, 6, 3) + rng.choice([0, 2.0**-50, 2.0**-30, 0.01], 3) * rng.uniform(0, 1, 3))
    ring = [start, end, (9.0, 7.0)]
    for x in np.unique(tips)[::-1].tolist():
        y = start[1] + (x - start[0]) / 12 * (end[1] - start[1]) + int(rng.integers(0, 3)) * 2.0**-52
        ring += [(x + 0.1, 7.0), (x, y), (x - 0.1, 7.0)]
    ring.append((-3.0, 7.0))
    if rng.random() < 0.3:
        # Legs beside it, which are pieces of their own in most rectangles.
        ring[2:3] = [(9.0, -1.0), (10.0, -1.0), (10.0, 6.0), (10.5, 6.0), (10.5, -1.0), (11.0, -1.0), (11.0, 7.0)]
    shape, kind = Polygon(ring), rng.integers(6)
    if kind == 0:
        shape = Polygon([(-20, -20), (20, -20), (20, 20), (-20, 20)], [ring])
    elif kind == 1:
        gap = int(rng.integers(0, 4)) * 2.0**-50
        shape = MultiPolygon([shape, shapely.transform(shape, lambda p: np.c_[p[:, 0], -p[:, 1] - gap])])
    elif kind == 2:
        shape = affinity.rotate(shape, float(rng.uniform(0, 360)))
    return shape if shape.is_valid else needles(rng)


FAMILIES = (grid_cells, grid_triangles, small_ring, star, holed, nested, needles, pinched_cracks, near_cuts)


def turn_rings(rng, geometry):
    """The same geometry with each ring reversed at random and started elsewhere."""
    polygons = []
    for polygon in shapely.get_parts(geometry):
        rings = []
        for ring in shapely.get_rings(polygon):
            points = np.roll(shapely.get_coordinates(ring)[:-1], int(rng.integers(50)), axis=0)
            rings.append(points[::-1] if rng.random() < 0.5 else points)
        polygons.append(Polygon(rings[0], rings[1:]))
    return polygons[0] if len(polygons) == 1 else MultiPolygon(polygons)


def nudge(rng, geometry):
    """Move some coordinates by one ulp."""
    def move(points):
        towards = np.where(rng.random(points.shape) < 0.5, -np.inf, np.inf)
        return np.where(rng.random(points.shape) < 0.3, np.nextafter(points, towards), points)
    # Rings must stay closed, so move each distinct point once.
    distinct, inverse = np.unique(shapely.get_coordinates(geometry), axis=0, return_inverse=True)
    return shapely.set_coordinates(shapely.transform(geometry, lambda p: p), move(distinct)[inverse.reshape(-1)])


def variants(rng, geometry):
    """The geometry moved, scaled, turned or nudged; not always valid."""
    kind = int(rng.integers(6))
    if kind == 0:
        return affinity.translate(geometry, *rng.integers(-3, 4, 2).tolist())
    if kind == 1:
        return shapely.transform(geometry, lambda p: p * 0.1 + 0.7)
    if kind == 2:
        return affinity.rotate(geometry, float(rng.uniform(0, 360)))
    if kind == 3:
        return nudge(rng, geometry)
    if kind == 4:
        return nudge(rng, shapely.transform(geometry, lambda p: p * 0.1 + 0.7))
    return geometry


def related(rng, geometry):
    """Geometry made from another: its parts, filled shells, filled holes, or an edge's own triangle."""
    parts = shapely.get_parts(geometry)
    polygon = parts[int(rng.integers(len(parts)))]
    kind = int(rng.integers(5))
    if kind == 0:
        return polygon
    if kind == 1:
        return Polygon(polygon.exterior)
    if kind == 2 and len(polygon.interiors):
        return Polygon(polygon.interiors[int(rng.integers(len(polygon.interiors)))])
    if kind == 3:
        points = shapely.get_coordinates(geometry)
        return Polygon(points[rng.integers(len(points), size=3)])
    return MultiPolygon(list(parts[rng.random(len(parts)) < 0.6]))


def valid_only(geometries) -> np.ndarray:
    geometries = np.asarray(geometries, dtype=object)
    return geometries[shapely.is_valid(geometries) & ~shapely.is_empty(geometries)]


def maybe_invalid(rng):
    """Rings put together without asking whether they fit, on a grid small enough that they often nearly do."""
    def ring(size):
        if rng.random() < 0.6:
            return shapely.get_coordinates(small_ring(rng, size)) + rng.integers(0, 3, 2)
        points = rng.integers(0, size, (int(rng.integers(3, 7)), 2)).astype(float)
        return np.concatenate([points, points[:1]])
    kind = int(rng.integers(5))
    if kind == 4:
        # Diamond holes that touch at corners, in chains and circles, with the shell too; at times in a hole.
        centres = [(x, y) for x in (1, 3, 5, 7) for y in (1, 3, 5, 7) if rng.random() < 0.5]
        holes = [[(x - 1, y), (x, y - 1), (x + 1, y), (x, y + 1)] for x, y in centres]
        if rng.random() < 0.2:
            holes.append([(2, 2), (6, 2), (6, 6), (2, 6)])
        return Polygon([(0, 0), (8, 0), (8, 8), (0, 8)], holes)
    if kind == 0:
        return Polygon(ring(5))
    if kind == 1:
        square = [(0, 0), (8, 0), (8, 8), (0, 8)]
        return Polygon(square, [ring(5) + rng.integers(0, 3, 2) for _ in range(int(rng.integers(1, 5)))])
    if kind == 2:
        return MultiPolygon([Polygon(ring(4) * 2.0, [ring(3)] if rng.random() < 0.4 else []) for _ in range(int(rng.integers(2, 4)))])
    # Valid parts that may overlap.
    family = FAMILIES[int(rng.integers(len(FAMILIES)))]
    parts = [p for g in (family(rng), grid_cells(rng)) for p in shapely.get_parts(g) if not p.is_empty]
    return MultiPolygon(parts)


def fixtures(rng, count: int) -> tuple[np.ndarray, np.ndarray]:
    """Pairs of valid geometries that share a neighbourhood."""
    left, right = [], []
    while len(left) < count:
        family = FAMILIES[int(rng.integers(len(FAMILIES)))]
        other = FAMILIES[int(rng.integers(len(FAMILIES)))]
        a = family(rng)
        if a.is_empty:
            continue
        b = related(rng, a) if rng.random() < 0.4 else other(rng)
        a, b = variants(rng, a) if rng.random() < 0.3 else a, variants(rng, b)
        if a.is_empty or b.is_empty or not a.is_valid or not b.is_valid:
            continue
        left.append(a)
        right.append(b)
    return np.asarray(left, dtype=object), np.asarray(right, dtype=object)


def hand_built() -> tuple[np.ndarray, np.ndarray]:
    """Every pair of some shapes that touch, fill or nearly miss each other."""
    ulp = 2.0**-52
    ring = Polygon(box(0, 0, 8, 8).exterior, [box(2, 2, 6, 6).exterior])
    diamond = Polygon([(4, 2), (6, 4), (4, 6), (2, 4)])
    shapes = [ring, box(2, 2, 6, 6), diamond, MultiPolygon([ring, diamond]), box(3, 3, 5, 5), box(1, 1, 7, 7), box(8, 8, 9, 9), box(8, 2, 9, 6),
              box(8 + 8 * ulp, 0, 9, 8), box(2 + 2 * ulp, 2 + 2 * ulp, 6 - 4 * ulp, 6 - 4 * ulp), box(0, 0, 8, 2), box(0, 0, 4, 8),
              MultiPolygon([box(0, 0, 2, 8), box(6, 0, 8, 8)]), Polygon([(0, 0), (8, 0), (4, 2 - ulp)]), Polygon([(0, 0), (8, 0), (4, 2)]),
              Polygon([(0, 0), (8, 0), (4, 2 + 2 * ulp)]), Polygon([(4, 1), (5, 2), (4, 3), (3, 2)]),
              Polygon(box(0, 0, 8, 8).exterior, [diamond.exterior, Polygon([(4, 2), (5, 0.5), (3, 0.5)]).exterior])]
    assert shapely.is_valid(shapes).all()
    left, right = np.divmod(np.arange(len(shapes) ** 2), len(shapes))
    shapes = np.asarray(shapes, dtype=object)
    return shapes[left], shapes[right]


def large_shapes(rng) -> tuple[np.ndarray, np.ndarray]:
    """Shapes big enough to be searched by index, one with hundreds of holes that touch, among small cells."""
    side = 18
    centres = [(2 * x + 1.5, 2 * y + 1.5) for x in range(side) for y in range(side) if (x + y) % 2 or x % 4 == 0]
    pierced = Polygon(box(0, 0, 2 * side + 1, 2 * side + 1).exterior, [box(x - 0.5, y - 0.5, x + 0.5, y + 0.5).exterior for x, y in centres]
                      + [Polygon([(0, 2 * y + 1), (0.5, 2 * y + 0.5), (0.5, 2 * y + 1.2)]).exterior for y in range(1, side)])
    points = 3000
    angles = np.arange(points) * (2 * np.pi / points)
    radii = 12 + 0.5 * rng.random(points) + 3 * np.sin(5 * angles)
    rough = Polygon(np.c_[18 + radii * np.cos(angles), 18 + radii * np.sin(angles)])
    # The small ones stand on the grid, on vertices of the shape, or anywhere.
    left, right = [], []
    for shape in (pierced, rough):
        corners = shapely.get_coordinates(shape)
        for number in range(60):
            corner = (rng.integers(0, 36, 2), corners[rng.integers(len(corners))], rng.uniform(0, 36, 2))[number % 3]
            left.append(shape)
            right.append(affinity.translate(small_ring(rng, int(rng.integers(3, 8))), *map(float, corner)))
    return np.asarray(left, dtype=object), np.asarray(right, dtype=object)


# Checks.

def check_orientation(rng, report: Report):
    grids = [rng.integers(0, 4, (4000, 3, 2)).astype(float), rng.uniform(-1, 1, (1000, 3, 2))]
    line = rng.uniform(-1, 1, (4000, 3, 2))
    share = rng.uniform(-2, 2, (4000, 1))
    line[:, 2] = line[:, 0] + share * (line[:, 1] - line[:, 0])
    raw = rng.integers(0, 2**64, (4000, 3, 2), dtype=np.uint64).view(np.float64)
    raw = raw[np.isfinite(raw).all(axis=(1, 2))]
    mixed = np.where(rng.random(raw.shape) < 0.5, rng.choice(raw.reshape(-1), raw.shape), raw)
    collinear = rng.integers(-9, 9, (2000, 1, 2)) * rng.integers(-9, 9, (2000, 3, 1)).astype(float)
    scales = 2.0 ** rng.integers(-1070, 1015, (2000, 1, 1))
    triples = np.concatenate([*grids, line, np.nextafter(line, 2), raw, mixed, collinear * scales])
    signs = orientation(triples)
    for triple, sign in zip(triples.tolist(), signs.tolist()):
        want = exact.orientation(*[(exact.Fraction(x), exact.Fraction(y)) for x, y in triple])
        report.compared["orientation"] += 1
        if sign != want:
            report.fail("orientation", f"{triple} gave {sign}, exactly {want}")


def settle(report: Report, check: str, blood, geos, prove, describe, always=()):
    """Count a batch; ask for a proof where the answers differ, and for `always`."""
    report.compared[check] += len(blood)
    for i in sorted({*np.flatnonzero(blood != geos).tolist(), *always}):
        truth = prove(i)
        report.compared[f"{check} (exact)"] += 1
        if blood[i] != truth:
            report.fail(check, f"Blood {blood[i]}, exactly {truth}, GEOS {geos[i]}: {describe(i)}")
        elif geos[i] != truth:
            report.geos_errors[check] += 1


def check_relations(rng, report: Report, a, b, scale=""):
    pairs = np.arange(len(a))
    indexed, plain = Collection(a, 1), Collection(a, 2**40)
    others, plain_others = Collection(b, 1), Collection(b, 2**40)
    turned = Collection([turn_rings(rng, g) for g in a])
    edges = shapely.get_num_coordinates(a) + shapely.get_num_coordinates(b)
    sample = [i for i in rng.integers(len(a), size=EXACT_SAMPLE).tolist() if edges[i] < EXACT_EDGES_MAX]
    describe = lambda i: f"{shapely.to_wkb(a[i], hex=True)} {shapely.to_wkb(b[i], hex=True)}"
    prepared = a.copy()
    shapely.prepare(prepared)
    for relation in ("intersects", "covers", "contains"):
        answers = relate(relation, indexed, others, pairs, pairs)
        prove = lambda i: getattr(exact, "intersects" if relation == "intersects" else "covers")(
            exact.rings_of(a[i]), exact.rings_of(b[i]))
        settle(report, relation + scale, answers, getattr(shapely, relation)(a, b), prove, describe, sample)
        settle(report, relation + " prepared" + scale, answers, getattr(shapely, relation)(prepared, b), prove, describe)
        for name, same in (("plain", relate(relation, plain, plain_others, pairs, pairs)),
                           ("half indexed", relate(relation, plain, others, pairs, pairs)),
                           ("turned rings", relate(relation, turned, others, pairs, pairs)),
                           ("one pair a call", np.array([relate_one(relation, *pair) for pair in zip(a, b)], bool))):
            report.compared[f"{relation} {name}"] += len(pairs)
            for i in np.flatnonzero(same != answers):
                report.fail(f"{relation} {name}", describe(i))
    swapped = relate("intersects", others, indexed, pairs, pairs)
    for i in np.flatnonzero(swapped != relate("intersects", indexed, others, pairs, pairs)):
        report.fail("intersects is symmetric", describe(i))


def check_batches(rng, report: Report, a, b, sources: int):
    """Many shapes against one. Batches make a grid of that one, so they are compared with single questions too."""
    one, corners = Collection(a), [shapely.get_coordinates(g) for g in a]
    for i in rng.choice(len(a), min(sources, len(a)), replace=False).tolist():
        low, high = corners[i].min(axis=0), corners[i].max(axis=0)
        # Small shapes at the geometry's own vertices, or anywhere over it, and others as they are.
        at = np.concatenate([corners[i][rng.integers(len(corners[i]), size=60)], rng.uniform(low, high, (100, 2))])
        size = (high - low).max() * rng.choice([0.3, 0.03, 2.0**-40], len(at))
        turn = np.array([(0.0, 0.0), (1.0, 0.0), (0.7, 0.9), (0.0, 0.0)])[None] * rng.choice([-1.0, 1.0], (len(at), 1, 2))
        many = valid_only([*shapely.polygons(at[:, None] + size[:, None, None] * turn), *b[rng.integers(len(b), size=100)], a[i]])
        others, tiled = Collection(many), np.tile(np.arange(len(many)), GRID_REPEATS)
        prepared = shapely.from_wkb(shapely.to_wkb(a[i]))
        shapely.prepare(prepared)
        for relation in ("intersects", "covers", "contains"):
            answers = relate(relation, one, others, np.full(len(many), i), np.arange(len(many)))
            fine = relate(relation, one, others, np.full(len(tiled), i), tiled, 3).reshape(GRID_REPEATS, -1)
            single = np.array([relate(relation, one, others, [i], [j])[0] for j in range(len(many))])
            for name, same in (("fine grid", fine), ("one by one", single)):
                report.compared[f"{relation} batch, {name}"] += len(many)
                if (same != answers).any():
                    report.fail(f"{relation} batch, {name}", shapely.to_wkb(a[i], hex=True))
            prove = lambda j: getattr(exact, "intersects" if relation == "intersects" else "covers")(
                exact.rings_of(a[i]), exact.rings_of(many[j]))
            settle(report, f"{relation} batch", answers, getattr(shapely, relation)(prepared, many), prove,
                   lambda j: f"{shapely.to_wkb(a[i], hex=True)} {shapely.to_wkb(many[j], hex=True)}")


def query_points(rng, a, b) -> np.ndarray:
    """Vertices, rounded edge midpoints and their neighbours, and points of the other geometry."""
    points = shapely.get_coordinates(a)
    middles = (points[1:] + points[:-1]) / 2
    chosen = np.concatenate([points, middles, shapely.get_coordinates(b), rng.uniform(-1, 9, (20, 2))])
    return np.concatenate([chosen, np.nextafter(chosen, rng.choice([-np.inf, np.inf], chosen.shape))])


def check_points(rng, report: Report, a, b):
    indexed, plain = Collection(a, 1), Collection(a, 2**40)
    for i in range(len(a)):
        points = query_points(rng, a[i], b[i])
        locations = indexed.locate(i, points)
        if (plain.locate(i, points) != locations).any():
            report.fail("locate plain", shapely.to_wkb(a[i], hex=True))
        # More queries make a finer grid of the geometry, and few make none. Neither may change an answer.
        few = np.concatenate([plain.locate(i, part) for part in np.array_split(points, len(points) // GRID_QUERIES_MIN + 1)])
        for name, same in (("fine grid", indexed.locate(i, np.tile(points, (GRID_REPEATS, 1)), 3).reshape(GRID_REPEATS, -1)), ("no grid", few)):
            report.compared[f"locate {name}"] += len(points)
            if (same != locations).any():
                report.fail(f"locate {name}", shapely.to_wkb(a[i], hex=True))
        geos = (shapely.intersects_xy(a[i], points[:, 0], points[:, 1]).astype(np.uint8)
                + shapely.contains_xy(a[i], points[:, 0], points[:, 1]))
        rings = []
        def prove(j):
            if not rings:
                rings.append(exact.rings_of(a[i]))
            return exact.locate(rings[0], tuple(map(exact.Fraction, points[j].tolist())))
        settle(report, "locate", locations, geos, prove, lambda j: f"{points[j].tolist()} {shapely.to_wkb(a[i], hex=True)}")


def check_validity(rng, report: Report, valid, count: int):
    loose = np.empty(count, dtype=object)
    loose[:] = [variants(rng, maybe_invalid(rng)) for _ in range(count)]
    geometries = np.concatenate([valid, loose])
    faults = Collection(geometries).validity()
    geos = shapely.is_valid(geometries)
    report.compared["validity"] += len(geometries)
    for fault, number in Counter(faults.tolist()).items():
        report.compared[f"validity: {VALIDITY[fault]}"] += number
    for i in np.flatnonzero((faults == 0) != geos):
        if VALIDITY[faults[i]] == "self-intersection" and exact.edges_cross(exact.rings_of(geometries[i])):
            report.geos_errors["validity"] += 1
            continue
        if faults[i] == 0 and exact.is_simple_ring(exact.rings_of(geometries[i])):
            report.geos_errors["validity"] += 1
            continue
        report.fail("validity", f"Blood {VALIDITY[faults[i]]}, GEOS {shapely.is_valid_reason(geometries[i])}: "
                                f"{shapely.to_wkb(geometries[i], hex=True)}")
    if (Collection(geometries).validity(3) != faults).any():
        report.fail("validity on threads", "differs")
    turned = Collection([turn_rings(rng, g) for g in geometries]).validity()
    for i in np.flatnonzero((turned == 0) != (faults == 0)):
        report.fail("validity turned rings", shapely.to_wkb(geometries[i], hex=True))


def check_invalid(rng, report: Report, count: int):
    """On invalid geometry any answer will do, but no call may trap."""
    loose = [g for g in (variants(rng, maybe_invalid(rng)) for _ in range(count)) if not g.is_valid and not g.is_empty]
    collection, order = Collection(loose, 1), np.arange(len(loose))
    report.compared["invalid geometry"] += len(loose)
    for relation in ("intersects", "covers"):
        relate(relation, collection, collection, order, order[::-1])
        relate(relation, collection, collection, np.zeros_like(order), order)
    for i in order.tolist():
        rectangles = clip_rectangles(rng, loose[i])
        try:
            collection.locate(i, query_points(rng, loose[i], loose[i]))
            collection.clip(np.full(len(rectangles), i), rectangles)
        except RuntimeError as error:
            report.fail("invalid geometry", f"{error}: {rectangles.tolist()} {shapely.to_wkb(loose[i], hex=True)}")


def clip_rectangles(rng, geometry) -> np.ndarray:
    """Rectangles with sides on the grid, on vertices, one ulp from them, or anywhere."""
    points = shapely.get_coordinates(geometry)
    low, high = points.min(axis=0), points.max(axis=0)
    chosen = np.stack([rng.integers(-1, 9, (8, 2)).astype(float), rng.uniform(low, high, (8, 2)),
                       points[rng.integers(len(points), size=8)], points[rng.integers(len(points), size=8)]])
    chosen[3] = np.nextafter(chosen[3], rng.choice([-np.inf, np.inf], (8, 2)))
    x, y = (np.sort(chosen[rng.integers(4, size=(8, 2)), rng.integers(8, size=(8, 2)), axis], axis=1) for axis in (0, 1))
    rectangles = np.c_[x[:, 0], y[:, 0], x[:, 1], y[:, 1]]
    return rectangles[(x[:, 0] < x[:, 1]) & (y[:, 0] < y[:, 1])]


def tiles(low, high, count: int) -> np.ndarray:
    x, y = (np.linspace(low[axis], high[axis], count + 1) for axis in (0, 1))
    return np.asarray([(x[i], y[j], x[i + 1], y[j + 1]) for i in range(count) for j in range(count)])


def clip_size(rectangles, geometries) -> np.ndarray:
    """The largest coordinate of each pair: a cut point is off by a few ulps of it, an area by that times it."""
    return np.maximum(np.abs(rectangles).max(axis=1), np.abs(shapely.bounds(geometries)).max(axis=1))


def has_vertex_near(geometry, rectangle, distance: float) -> bool:
    """Whether a vertex is that close to the line of a side, but not on it."""
    points = shapely.get_coordinates(geometry)
    gaps = np.abs(np.concatenate([points - rectangle[:2], points - rectangle[2:]]))
    return bool(((gaps > 0) & (gaps <= distance)).any())


def is_narrow(geometry, distance: float) -> bool:
    """Whether a vertex is that close to an edge it is not on. GEOS rounds the smallest distances to 0, so those are
    told from contact exactly."""
    for ring in shapely.get_rings(shapely.get_parts(geometry)):
        points = shapely.get_coordinates(ring)
        edges = shapely.linestrings(np.stack([points[:-1], points[1:]], axis=1))
        gaps = shapely.distance(edges[:, None], shapely.points(shapely.get_coordinates(geometry))[None, :])
        if ((gaps > 0) & (gaps <= distance)).any():
            return True
        corners = shapely.get_coordinates(geometry).tolist()
        for i, j in np.argwhere(gaps == 0).tolist():
            if exact.orientation(*(tuple(map(exact.Fraction, p)) for p in (points[i], points[i + 1], corners[j]))) != 0:
                return True
    return False


def geos_clips(sources, rectangles) -> tuple[np.ndarray, int]:
    """The polygon parts of each intersection, None where GEOS raises, and how often it did."""
    clips = np.full(len(sources), None, dtype=object)
    for i, rectangle in enumerate(shapely.box(*rectangles.T)):
        try:
            clips[i] = polygonal(shapely.intersection(sources[i], rectangle))
        except shapely.errors.GEOSException:
            pass
    return clips, sum(clip is None for clip in clips)


def check_clips(rng, report: Report, a):
    collection, turned = Collection(a, 1), Collection([turn_rings(rng, g) for g in a], 2**40)
    per_geometry = [clip_rectangles(rng, g) for g in a]
    which = np.repeat(np.arange(len(a)), [len(r) for r in per_geometry])
    rectangles = np.concatenate(per_geometry)
    out, failed = collection.clip(which, rectangles)
    clips, sources = to_shapely(*out), a[which]
    geos, raised = geos_clips(sources, rectangles)
    report.geos_errors["clip: GEOS raised"] += raised
    report.compared["clip: GEOS raised"] += raised
    faults = Collection.from_arrays(*out).validity()
    tolerance = CLIP_TOLERANCE * clip_size(rectangles, sources) ** 2
    areas = shapely.area(clips)
    difference = np.full(len(clips), np.nan)
    sound = (faults == 0) & shapely.is_valid(geos)
    difference[sound] = shapely.area(shapely.symmetric_difference(clips[sound], geos[sound]))
    describe = lambda i: f"{rectangles[i].tolist()} {shapely.to_wkb(sources[i], hex=True)}"
    others, _ = turned.clip(which, rectangles)
    others = shapely.area(to_shapely(*others))
    parts = lambda g: (len(shapely.get_parts(g)), len(shapely.get_rings(shapely.get_parts(g))))
    exact_rings = [exact.rings_of(g) for g in a]
    for i in range(len(clips)):
        report.compared["clip"] += 1
        truth = exact.clipped_area(exact_rings[which[i]], rectangles[i].tolist())
        report.compared["clip: empty"] += truth == 0
        if failed[i]:
            report.fail("clip failed", f"{failed[i]}: {describe(i)}")
        elif faults[i]:
            report.fail("clip validity", f"{VALIDITY[faults[i]]}: {describe(i)}")
        elif abs(float(exact.Fraction(float(areas[i])) - truth)) > tolerance[i]:
            report.fail("clip area", f"{areas[i]} against {float(truth)}: {describe(i)}")
        elif truth == 0 and not clips[i].is_empty:
            report.fail("clip dimension", describe(i))
        elif abs(others[i] - areas[i]) > tolerance[i]:
            report.fail("clip turned rings", describe(i))
        elif geos[i] is None:
            continue
        elif np.isnan(difference[i]):
            report.geos_errors["clip"] += 1  # Its result is not valid, and this one is.
        elif abs(float(exact.Fraction(geos[i].area) - truth)) > tolerance[i]:
            report.geos_errors["clip"] += 1
        elif difference[i] > tolerance[i]:
            report.fail("clip difference", f"{difference[i]}: {describe(i)}")
        elif not clips[i].is_empty and not geos[i].is_empty and parts(clips[i]) != parts(geos[i]):
            # A strip or crack a few ulps wide may go, and with it what joins or parts two polygons.
            report.compared["clip: strip or crack of a few ulps"] += 1
            near = CLIP_TOLERANCE * clip_size(rectangles[i:i + 1], sources[i:i + 1])[0]
            if not has_vertex_near(sources[i], rectangles[i], near) and not is_narrow(sources[i], near):
                report.fail("clip rings", f"{parts(clips[i])}, GEOS {parts(geos[i])}: {describe(i)}")
    for i in range(0, len(a), 8):
        low, high = np.split(shapely.bounds(a[i]), 2)
        # Whole and many times over, which takes more room than is given at first if the geometry is large.
        out, failed = collection.clip(np.full(100, i), np.tile([*low, *high], (100, 1)))
        if failed.any() or not shapely.equals(to_shapely(*out), a[i]).all():
            report.fail("clip whole", shapely.to_wkb(a[i], hex=True))
        cells = tiles(low, high, int(rng.integers(1, 9)))
        out, failed = collection.clip(np.full(len(cells), i), cells)
        total = shapely.area(to_shapely(*out)).sum()
        report.compared["clip: tilings"] += 1
        if failed.any() or abs(total - a[i].area) > CLIP_TOLERANCE * len(cells) * max(abs(low).max(), abs(high).max()) ** 2:
            report.fail("clip tiling", f"{total} against {a[i].area}: {shapely.to_wkb(a[i], hex=True)}")


def check_scaled_clips(rng, report: Report, a, large, exponent: int):
    """Scaling by a power of two is exact, so it must change nothing in a clip but the exponents."""
    for i in range(len(a)):
        # Subnormal sides would not scale back.
        rectangles = np.where(np.abs(r := clip_rectangles(rng, a[i])) < 1e-100, 0.0, r)
        rectangles = rectangles[(rectangles[:, 0] < rectangles[:, 2]) & (rectangles[:, 1] < rectangles[:, 3])]
        which = np.zeros(len(rectangles), np.uint64)
        (points, *offsets), _ = Collection(a[i]).clip(which, rectangles)
        (scaled, *scaled_offsets), failed = Collection(large[i]).clip(which, rectangles * 2.0**exponent)
        report.compared[f"clip 2^{exponent}"] += len(rectangles)
        if failed.any() or not np.array_equal(points * 2.0**exponent, scaled) or not all(map(np.array_equal, offsets, scaled_offsets)):
            report.fail(f"clip 2^{exponent}", shapely.to_wkb(a[i], hex=True))


def check_measures(report: Report, a):
    bounds, areas = Collection(a).measure()
    report.compared["bounds"] += len(a)
    report.compared["area"] += len(a)
    if (bounds != shapely.bounds(a)).any():
        report.fail("bounds", "differ")
    size = np.maximum(np.prod(bounds[:, 2:] - bounds[:, :2], axis=1), 0)
    for i in np.flatnonzero(np.abs(areas - shapely.area(a)) > 1e-12 * size):
        report.fail("area", f"{areas[i]} against {a[i].area}: {shapely.to_wkb(a[i], hex=True)}")


def check_tree(rng, report: Report):
    for count in (0, 1, 7, 8, 9, 64, 65, 513, 3000):
        low = rng.integers(0, 60, (count, 2)) * rng.choice([1.0, 0.1, 1e300, 1e-310])
        leaves = np.c_[low, low + rng.integers(0, 5, (count, 2))]
        queries = np.concatenate([leaves[:200], np.c_[low[:50] - 1, low[:50] + 9]])
        got = set(zip(*(x.tolist() for x in BoxTree(leaves).query(queries))))
        meet = ((queries[:, None, :2] <= leaves[None, :, 2:]) & (leaves[None, :, :2] <= queries[:, None, 2:])).all(axis=2)
        want = set(map(tuple, np.argwhere(meet).tolist()))
        report.compared["box tree pairs"] += len(want)
        few = [x.tolist() for x in BoxTree(leaves).query(queries, int(rng.integers(1, 40)))]
        if len(few[0]) != len(want) or set(zip(*few)) != want:
            report.fail("box tree in parts", f"{count} boxes")
        if got != want:
            report.fail("box tree", f"{count} boxes: {len(got ^ want)} pairs differ")


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--rounds", type=int, default=5)
    parser.add_argument("--first", type=int, default=0, help="the first round, to split a run over processes")
    parser.add_argument("--seed", type=int, default=20261225)
    parser.add_argument("--pairs", type=int, default=400)
    options = parser.parse_args()
    report, start = Report(), time.monotonic()
    np.seterr(all="ignore")  # GEOS overflows on the largest fixtures, and NumPy reports it.
    if options.first == 0:
        rng = np.random.default_rng(options.seed)
        for (a, b), step in ((hand_built(), 17), (large_shapes(rng), 60)):  # The step to one pair for each shape.
            check_relations(rng, report, a, b)
            check_validity(rng, report, np.concatenate([a, b]), 0)
            check_batches(rng, report, a[::step], b, 20)
            check_points(rng, report, a[::step], b[::step])
            check_clips(rng, report, a[::step])
    for number in range(options.first, options.first + options.rounds):
        rng = np.random.default_rng([options.seed, number])
        check_orientation(rng, report)
        check_tree(rng, report)
        a, b = fixtures(rng, options.pairs)
        check_relations(rng, report, a, b)
        check_batches(rng, report, a, b, 40)
        check_points(rng, report, a[:60], b[:60])
        check_measures(report, a)
        check_clips(rng, report, a)
        check_validity(rng, report, np.concatenate([a, b]), 1500)
        check_invalid(rng, report, 1500)
        for exponent in (-400, 400):
            # A power of two moves every point exactly, far outside the range where products are safe.
            large, larger = (shapely.transform(g, lambda p: p * 2.0**exponent) for g in (a[:100], b[:100]))
            kept = shapely.is_valid(large) & shapely.is_valid(larger)
            check_relations(rng, report, large[kept], larger[kept], f" 2^{exponent}")
            check_batches(rng, report, large[kept], larger[kept], 5)
            # A cut point near a subnormal vertex is rounded there, and not once it is scaled up.
            normal = np.array([(np.abs(c[c != 0]) > 1e-100).all() for c in map(shapely.get_coordinates, a[:100])])
            check_scaled_clips(rng, report, a[:100][kept & normal], large[kept & normal], exponent)
        if len(report.failures) > 20:
            break
    for check, count in sorted(report.compared.items()):
        print(f"{check:36} {count:>10,} compared {report.geos_errors[check]:>6} proven GEOS errors")
    for failure in report.failures[:20]:
        print("FAIL", failure[:1500])
    print(f"{len(report.failures)} failures in {time.monotonic() - start:.0f} s, GEOS {shapely.geos_version_string}")
    return 1 if report.failures else 0


if __name__ == "__main__":
    sys.exit(main())
