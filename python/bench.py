"""Time the Blood library against Shapely's vectorised and prepared calls, one thread each. A run of every case
ends with a few of them on several threads.

    PYTHONDONTWRITEBYTECODE=1 PYTHONPATH=python <python with shapely> python/bench.py [part of a case name | threads]

Each figure is the best of several runs, the two libraries taking turns. Both answer the same question from
data already in their own form, and the answers are compared. What it costs to get there (flat arrays and an
index here, `prepare` there) has rows of its own.
"""

from __future__ import annotations

import sys
import time
from concurrent.futures import ThreadPoolExecutor

import numpy as np
import shapely

from blood_geometry import BoxTree, Collection, call, relate, relate_one, to_shapely

THREADS = 4  # For the table of its own; everything else is on one.
RUNS = 7
SECONDS_MAX = 1.5  # Per case and library; at least three runs whatever they take.


def coast(rng, count: int, centre=(0.0, 0.0), radius=1.0) -> np.ndarray:
    """A ring as rough as a coastline: a circle with noise at every scale."""
    angles = np.arange(count) * (2 * np.pi / count)
    radii = np.ones(count)
    octave = 2
    while octave < count / 4:
        radii += 0.35 / octave**0.9 * np.sin(octave * angles + rng.uniform(0, 7)) * rng.uniform(0.5, 1)
        octave *= 2
    return np.c_[centre[0] + radius * radii * np.cos(angles), centre[1] + radius * radii * np.sin(angles)]


def coasts(rng, number: int, count: int, spread: float, radius=1.0) -> np.ndarray:
    centres = rng.uniform(-spread, spread, (number, 2))
    return shapely.polygons([coast(rng, count, c, radius) for c in centres])


def hexagons(rng, number: int, spread: float, radius: float) -> np.ndarray:
    angles = np.arange(6) * (np.pi / 3) + 0.2
    ring = radius * np.c_[np.cos(angles), np.sin(angles)]
    return shapely.polygons(rng.uniform(-spread, spread, (number, 1, 2)) + ring)


def archipelago(rng, islands: int, count: int) -> shapely.MultiPolygon:
    """Islands on a grid, each with a lake."""
    side = int(np.ceil(np.sqrt(islands)))
    parts = []
    for i in range(islands):
        centre = (2 * (i % side + 0.5) / side - 1, 2 * (i // side + 0.5) / side - 1)
        parts.append(shapely.Polygon(coast(rng, count, centre, 0.55 / side), [coast(rng, count // 2, centre, 0.2 / side)]))
    return shapely.MultiPolygon(parts)


def best_times(*calls) -> list[float]:
    times = [[] for _ in calls]
    start = time.perf_counter()
    for number in range(RUNS):
        if number >= 3 and time.perf_counter() - start > SECONDS_MAX * len(calls):
            break
        for call_times, function in zip(times, calls):
            begin = time.perf_counter()
            function()
            call_times.append(time.perf_counter() - begin)
    return [min(t) for t in times]


class Bench:
    def __init__(self, wanted: str):
        self.wanted, self.slower = wanted, []
        print(f"{'case':54} {'items':>8} {'Blood':>11} {'Shapely':>11} {'ratio':>7}   per item")

    def compare(self, name: str, items: int, blood, geos, same=np.array_equal):
        if self.wanted not in name:
            return
        assert same(blood(), geos()), f"{name}: answers differ"
        blood_time, geos_time = (1e9 * t / items for t in best_times(blood, geos))
        if blood_time > geos_time:
            self.slower.append(name)
        print(f"{name:54} {items:>8,} {blood_time:>8,.0f} ns {geos_time:>8,.0f} ns {geos_time / blood_time:>6.1f}x", flush=True)


def bench_pairs(bench: Bench, rng):
    """Many different pairs, once each: neither side has anything prepared."""
    for count, number in ((6, 20000), (30, 10000), (300, 2000), (3000, 200), (30000, 20)):
        a, b = coasts(rng, number, count, 1.0), coasts(rng, number, count, 1.0)
        inner = coasts(rng, number, count, 0.2, 0.3)
        pairs = np.arange(number)
        left, right, small = Collection(a, 2**40), Collection(b, 2**40), Collection(inner, 2**40)
        bench.compare(f"pairs intersects, {count} points", number,
                      lambda: relate("intersects", left, right, pairs, pairs), lambda: shapely.intersects(a, b))
        bench.compare(f"pairs covers, {count} points", number,
                      lambda: relate("covers", left, small, pairs, pairs), lambda: shapely.covers(a, inner))


def bench_prepared(bench: Bench, rng):
    """One geometry against many cells, as in polygon coverage."""
    shapes = {"coast of 100": shapely.Polygon(coast(rng, 100)), "coast of 10,000": shapely.Polygon(coast(rng, 10_000)),
              "coast of 300,000": shapely.Polygon(coast(rng, 300_000)), "400 islands with lakes": archipelago(rng, 400, 100)}
    for shape_name, shape in shapes.items():
        for size_name, radius in (("small", 0.003), ("large", 0.1)):
            cells = hexagons(rng, 20000, 1.2, radius)
            shapely.prepare(shape)
            one, many = Collection(shape), Collection(cells)
            zeros, order = np.zeros(len(cells), np.uint64), np.arange(len(cells))
            for relation in ("intersects", "covers", "contains"):
                bench.compare(f"prepared {relation}, {shape_name}, {size_name} cells", len(cells),
                              lambda: relate(relation, one, many, zeros, order),
                              lambda: getattr(shapely, relation)(shape, cells))
        points = rng.uniform(-1.2, 1.2, (100_000, 2))
        bench.compare(f"prepared points inside, {shape_name}", len(points),
                      lambda: one.locate(0, points) == 2, lambda: shapely.contains_xy(shape, points[:, 0], points[:, 1]))


def bench_clip(bench: Bench, rng):
    """Rectangles across one geometry, and one rectangle each for many. `clip_by_rect` is the faster and
    looser of the two in GEOS: it takes one rectangle at a time and may answer invalid polygons."""
    shapes = {"coast of 100": (shapely.Polygon(coast(rng, 100)), 2000),
              "coast of 10,000": (shapely.Polygon(coast(rng, 10_000)), 200),
              "coast of 300,000": (shapely.Polygon(coast(rng, 300_000)), 10),
              "400 islands with lakes": (archipelago(rng, 400, 100), 50)}
    for shape_name, (shape, number) in shapes.items():
        for size_name, size in (("small", 0.01), ("large", 0.3)):
            # Around vertices, so that every one has something to cut.
            corners = shapely.get_coordinates(shape)[rng.integers(shapely.get_num_coordinates(shape), size=number)]
            corners = corners - size * rng.uniform(0, 1, corners.shape)
            compare_clips(bench, f"{shape_name}, {size_name} rectangles", np.full(number, shape), Collection(shape),
                          np.zeros(number, np.uint64), np.c_[corners, corners + size])
    many = coasts(rng, 5000, 30, 1.0)
    corners = rng.uniform(-1, 1, (5000, 2))
    compare_clips(bench, "many of 30 points, one each", many, Collection(many), np.arange(5000), np.c_[corners, corners + 0.7])


def compare_clips(bench: Bench, name: str, shapes, collection, which, rectangles):
    boxes = shapely.box(*rectangles.T)
    sides = rectangles.tolist()

    def same(clips, others):
        return not clips[1].any() and np.allclose(shapely.area(to_shapely(*clips[0])), shapely.area(others), rtol=1e-9, atol=1e-13)

    clip = lambda: collection.clip(which, rectangles)
    bench.compare(f"clip v intersection, {name}", len(which), clip, lambda: shapely.intersection(shapes, boxes), same)
    bench.compare(f"clip v clip_by_rect, {name}", len(which), clip,
                  lambda: [shapely.clip_by_rect(shape, *side) for shape, side in zip(shapes, sides)], same)


def bench_preparation(bench: Bench, rng):
    """From a Shapely geometry to the first answer, index included."""
    cell = hexagons(rng, 1, 0.0, 0.003)
    one_cell = Collection(cell)
    for count in (100, 10_000, 300_000):
        points = coast(rng, count)
        rings = np.array([0, count + 1], np.uint64)
        single = np.array([0, 1], np.uint64)
        shape = shapely.Polygon(points)
        flat = shapely.get_coordinates(shape)

        def blood_first():
            return relate("intersects", Collection.from_arrays(flat, rings, single, single), one_cell, [0], [0])

        def geos_first():
            shapely.destroy_prepared(shape)
            shapely.prepare(shape)
            return shapely.intersects(shape, cell)

        bench.compare(f"index and first query from arrays, {count:,} points", 1, blood_first, geos_first)
        bench.compare(f"index and first query from Shapely, {count:,} points", 1,
                      lambda: relate("intersects", Collection(shape), one_cell, [0], [0]), geos_first)
        bench.compare(f"one pair in one call from Shapely, {count:,} points", 1,
                      lambda: relate_one("intersects", shape, cell[0]), lambda: geos_first()[0])
    # In a batch, the cost of Python calls is shared.
    for count, number in ((100, 5000), (10_000, 50)):
        shapes, order = coasts(rng, number, count, 0.5), np.arange(number)
        cells = np.full(number, cell[0])
        flat_all = Collection(shapes, 2**40).layout

        def blood_all():
            return relate("intersects", Collection.from_arrays(*flat_all), one_cell, order, np.zeros(number, np.uint64))

        def geos_all():
            shapely.destroy_prepared(shapes)
            shapely.prepare(shapes)
            return shapely.intersects(shapes, cells)

        bench.compare(f"index and first query, batch of {number:,} with {count:,} points", number, blood_all, geos_all)


def bench_single(bench: Bench, rng):
    """One geometry at a time."""
    for count, number in ((6, 20000), (100, 3000), (10_000, 30), (300_000, 1)):
        shapes = coasts(rng, number, count, 1.0)
        flat = Collection(shapes, 2**40)
        bench.compare(f"validity, {count:,} points", number, lambda: flat.validity() == 0, lambda: shapely.is_valid(shapes))
        bench.compare(f"bounds and area, {count:,} points", number, flat.measure,
                      lambda: (shapely.bounds(shapes), shapely.area(shapes)),
                      lambda x, y: np.array_equal(x[0], y[0]) and np.allclose(x[1], y[1], rtol=1e-12))
    islands = np.array([archipelago(rng, 400, 100)])
    flat_islands = Collection(islands)
    bench.compare("validity, 400 islands with lakes", 1, lambda: flat_islands.validity() == 0, lambda: shapely.is_valid(islands))


def bench_tree(bench: Bench, rng):
    low = rng.uniform(0, 1, (100_000, 2))
    leaves = np.c_[low, low + rng.uniform(0, 0.005, low.shape)]
    boxes = shapely.box(*leaves.T)
    bench.compare("box tree build", len(leaves), lambda: len(BoxTree(leaves).items), lambda: len(built(boxes)))
    corner = rng.uniform(0, 1, (20_000, 2))
    queries = np.c_[corner, corner + 0.005]
    query_boxes = shapely.box(*queries.T)
    tree, strtree = BoxTree(leaves), built(boxes)

    def ordered(pairs):
        return np.unique(pairs[0].astype(np.int64) * len(leaves) + pairs[1].astype(np.int64))

    bench.compare("box tree query", len(queries), lambda: tree.query(queries), lambda: strtree.query(query_boxes),
                  lambda x, y: np.array_equal(ordered(x), ordered(y)))


def built(boxes) -> shapely.STRtree:
    """GEOS builds its tree at the first query."""
    tree = shapely.STRtree(boxes)
    tree.query(shapely.box(-9, -9, -8, -8))
    return tree


def report_threads(rng):
    """How much faster several threads are than one, here and in Shapely, which also frees the interpreter."""
    print(f"\n{'on ' + str(THREADS) + ' threads':54} {'items':>8} {'Blood':>11} {'Shapely':>11} {'ratio':>7}   {'Blood v 1 thread':>17}")
    islands = archipelago(rng, 400, 100)
    # GEOS crashes when threads share a prepared geometry, so every one of its threads gets its own copy.
    copies = [shapely.from_wkb(shapely.to_wkb(islands)) for _ in range(THREADS)]
    shapely.prepare(copies)
    cells = hexagons(rng, 200_000, 1.2, 0.1)
    one, many = Collection(islands), Collection(cells)
    zeros, order = np.zeros(len(cells), np.uint64), np.arange(len(cells))
    points = rng.uniform(-1.2, 1.2, (1_000_000, 2))
    shapes = coasts(rng, 64, 10_000, 1.0)
    flat = Collection(shapes, 2**40)
    a, b = coasts(rng, 400, 3000, 1.0), coasts(rng, 400, 3000, 1.0)
    left, right, pairs = Collection(a, 2**40), Collection(b, 2**40), np.arange(400)
    cases = (
        ("prepared intersects, 400 islands, large cells", len(cells), lambda n: relate("intersects", one, many, zeros, order, n),
         lambda part, start, end: shapely.intersects(copies[part], cells[start:end])),
        ("prepared points inside, 400 islands", len(points), lambda n: one.locate(0, points, n) == 2,
         lambda part, start, end: shapely.contains_xy(copies[part], points[start:end, 0], points[start:end, 1])),
        ("pairs intersects, 3000 points", len(a), lambda n: relate("intersects", left, right, pairs, pairs, n),
         lambda part, start, end: shapely.intersects(a[start:end], b[start:end])),
        ("validity, 10,000 points", len(shapes), lambda n: flat.validity(n) == 0, lambda part, start, end: shapely.is_valid(shapes[start:end])),
    )
    for name, items, blood, geos in cases:
        edges = [items * i // THREADS for i in range(THREADS + 1)]
        with ThreadPoolExecutor(THREADS) as pool:
            geos_all = lambda: np.concatenate(list(pool.map(geos, range(THREADS), edges[:-1], edges[1:])))
            assert np.array_equal(blood(THREADS), geos_all()) and np.array_equal(blood(1), blood(THREADS)), name
            single, several, others = (1e9 * t / items for t in best_times(lambda: blood(1), lambda: blood(THREADS), geos_all))
        print(f"{name:54} {items:>8,} {several:>8,.0f} ns {others:>8,.0f} ns {others / several:>6.1f}x   {single / several:>16.1f}x", flush=True)


def report_call_overhead(rng):
    """What Python and ctypes add to each batch, whatever its size: a relate call over no pairs."""
    one = Collection(hexagons(rng, 1, 0.0, 1.0))
    none = np.zeros(0, np.uint64)
    calls = 2000
    (whole, bare) = best_times(lambda: [relate("intersects", one, one, none, none) for _ in range(calls)],
                               lambda: [call("geometry_tree_size", 0) for _ in range(calls)])
    print(f"\noverhead per batch call: {1e6 * whole / calls:.1f} us for relate, {1e6 * bare / calls:.1f} us for a call without arrays")


def main():
    if sys.argv[1:] == ["threads"]:
        return report_threads(np.random.default_rng(20261225))
    rng = np.random.default_rng(20261225)
    bench = Bench(sys.argv[1] if len(sys.argv) > 1 else "")
    for part in (bench_pairs, bench_prepared, bench_clip, bench_preparation, bench_single, bench_tree):
        part(bench, rng)
    report_call_overhead(rng)
    if not bench.wanted:
        report_threads(rng)
    print(f"slower than Shapely: {', '.join(bench.slower) or 'none'}")


if __name__ == "__main__":
    main()
