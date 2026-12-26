"""Time Shapely's functions with whichever GEOS it runs on. Prints `group|name|microseconds` for each.

Arguments are words that a name or group must contain one of.
"""

import sys
import time

import numpy as np
import shapely

random = np.random.default_rng(1)


def blob(count, x=0.0, y=0.0, size=1.0, rough=0.2, waves=5):
    """A closed outline of `count` points that is not convex."""
    turn = np.linspace(0, 2 * np.pi, count, endpoint=False)
    radius = size * (1 + rough * np.sin(waves * turn) + 0.03 * random.random(count) / max(1, count / 200))
    return shapely.polygons(np.column_stack([x + radius * np.cos(turn), y + radius * np.sin(turn)]))


def walk(count, x=0.0, y=0.0, step=1.0):
    return shapely.linestrings(np.cumsum(random.normal(0, step, (count, 2)), axis=0) + [x, y])


def field(count, points, size):
    """Many outlines spread over 100 by 100."""
    return np.array([blob(points, *(100 * random.random(2)), size) for _ in range(count)])


SQUARES = shapely.box(*(lambda p: (p[0], p[1], p[0] + 1, p[1] + 1))(100 * random.random((2, 1000))))
SMALL = field(1000, 12, 1.0)
SMALL_TWO = field(1000, 12, 1.0)
NEAR = shapely.transform(SMALL, lambda p: p + [0.4, 0.3])
POINTS = shapely.points(100 * random.random((1000, 2)))
SHORT_LINES = np.array([walk(8, *(100 * random.random(2))) for _ in range(1000)])
NEAR_LINES = shapely.transform(SHORT_LINES, lambda p: p[:, ::-1] * 0.99 + 0.5)
COUNTRY, COUNTRY_TWO = blob(1000, 0, 0, 10), blob(1000, 4, 3, 10)
COAST, COAST_TWO = blob(50_000, 0, 0, 10), blob(50_000, 4, 3, 10)
TRACK, TRACK_TWO = walk(1000), walk(1000)
LONG_TRACK = shapely.linestrings(np.column_stack([np.arange(20_000), 50 * np.sin(np.arange(20_000) / 300) + random.random(20_000)]))
MANY_POINTS = shapely.multipoints(100 * random.random((20_000, 2)))
SPREAD = shapely.points(20 * random.random((1000, 2)) - 10)
DISCS = shapely.buffer(shapely.points(20 * random.random((400, 2))), 1.0)
CELLS = shapely.box(*(lambda x, y: (x, y, x + 1, y + 1))(*(np.indices((40, 40)).reshape(2, -1).astype(float))))
PARCELS = shapely.get_parts(shapely.voronoi_polygons(shapely.multipoints(100 * random.random((2000, 2)))))
STREETS = np.concatenate([[shapely.LineString([(0, i), (40, i + 0.5)]), shapely.LineString([(i, 0), (i + 0.5, 40)])] for i in range(40)])
STREETS_NODED = shapely.node(shapely.multilinestrings(STREETS))
STAR = shapely.Polygon([(np.cos(2 * np.pi * i * 50 / 101), np.sin(2 * np.pi * i * 50 / 101)) for i in range(101)])
WKB_SMALL, WKT_SMALL = shapely.to_wkb(SMALL), shapely.to_wkt(SMALL)
WKB_COAST, WKT_COAST, JSON_COAST = shapely.to_wkb(COAST), shapely.to_wkt(COAST), shapely.to_geojson(COAST)
TREE = shapely.STRtree(SMALL)
TREE_POINTS = shapely.STRtree(POINTS)


def prepared(geometry):
    copy = shapely.transform(geometry, lambda p: p)
    shapely.prepare(copy)
    return copy


COUNTRY_READY, COAST_READY = prepared(COUNTRY), prepared(COAST)

CASES = {
    "overlay": {
        "intersection, 1,000 small pairs": lambda: shapely.intersection(SMALL, NEAR),
        "intersection, 1,000 pairs of squares": lambda: shapely.intersection(SQUARES, np.roll(SQUARES, 1)),
        "union, 1,000 small pairs": lambda: shapely.union(SMALL, NEAR),
        "difference, 1,000 small pairs": lambda: shapely.difference(SMALL, NEAR),
        "intersection, 1,000 points each": lambda: shapely.intersection(COUNTRY, COUNTRY_TWO),
        "symmetric difference, 1,000 points each": lambda: shapely.symmetric_difference(COUNTRY, COUNTRY_TWO),
        "intersection, 50,000 points each": lambda: shapely.intersection(COAST, COAST_TWO),
        "union, 50,000 points each": lambda: shapely.union(COAST, COAST_TWO),
        "large polygon cut by 1,000 squares": lambda: shapely.intersection(COUNTRY, SQUARES),
        "line cut by polygon": lambda: shapely.intersection(TRACK, COUNTRY),
        "line over line, 1,000 points each": lambda: shapely.intersection(TRACK, TRACK_TWO),
        "intersection on a grid": lambda: shapely.intersection(COUNTRY, COUNTRY_TWO, grid_size=0.01),
        "clip by box, 1,000 small": lambda: shapely.clip_by_rect(SMALL, 20, 20, 80, 80),
        "clip by box, 50,000 points": lambda: shapely.clip_by_rect(COAST, 0, 0, 20, 20),
    },
    "union of many": {
        "400 discs": lambda: shapely.union_all(DISCS),
        "1,000 small polygons": lambda: shapely.union_all(SMALL),
        "1,600 grid cells": lambda: shapely.union_all(CELLS),
        "2,000 parcels": lambda: shapely.union_all(PARCELS),
        "2,000 parcels, as coverage": lambda: shapely.coverage_union_all(PARCELS),
        "80 crossing streets": lambda: shapely.union_all(STREETS),
    },
    "predicates": {
        "intersects, 1,000 small pairs": lambda: shapely.intersects(SMALL, NEAR),
        "intersects, 1,000 far pairs": lambda: shapely.intersects(SMALL, SMALL_TWO),
        "contains, 1,000 points in a polygon of 1,000": lambda: shapely.contains(COUNTRY, SPREAD),
        "contains, same, prepared": lambda: shapely.contains(COUNTRY_READY, SPREAD),
        "contains, 1,000 points in a polygon of 50,000, prepared": lambda: shapely.contains(COAST_READY, SPREAD),
        "contains_xy, 1,000 points, prepared": lambda: shapely.contains_xy(COUNTRY_READY, shapely.get_coordinates(SPREAD)),
        "touches, 1,000 small pairs": lambda: shapely.touches(SMALL, NEAR),
        "overlaps, 1,000 small pairs": lambda: shapely.overlaps(SMALL, NEAR),
        "crosses, 1,000 line pairs": lambda: shapely.crosses(SHORT_LINES, NEAR_LINES),
        "within, 1,000 small in a large, prepared": lambda: shapely.covers(COUNTRY_READY, SMALL),
        "relate, 1,000 small pairs": lambda: shapely.relate(SMALL, NEAR),
        "relate, 1,000 points each": lambda: shapely.relate(COUNTRY, COUNTRY_TWO),
        "equals, 50,000 points": lambda: shapely.equals(COAST, COAST),
        "is_valid, 1,000 small": lambda: shapely.is_valid(SMALL),
        "is_valid, 50,000 points": lambda: shapely.is_valid(COAST),
        "is_simple, 1,000 lines": lambda: shapely.is_simple(SHORT_LINES),
        "is_simple, 20,000 points": lambda: shapely.is_simple(LONG_TRACK),
    },
    "distance": {
        "1,000 small pairs": lambda: shapely.distance(SMALL, SMALL_TWO),
        "1,000 point pairs": lambda: shapely.distance(POINTS, POINTS[::-1]),
        "1,000 points to a polygon of 1,000": lambda: shapely.distance(COUNTRY, POINTS),
        "same, prepared": lambda: shapely.distance(COUNTRY_READY, POINTS),
        "50,000 points to 50,000": lambda: shapely.distance(COAST, shapely.transform(COAST, lambda p: p + 40)),
        "Hausdorff, 1,000 points each": lambda: shapely.hausdorff_distance(TRACK, TRACK_TWO),
        "Fréchet, 1,000 points each": lambda: shapely.frechet_distance(TRACK, TRACK_TWO),
        "dwithin, 1,000 small pairs": lambda: shapely.dwithin(SMALL, SMALL_TWO, 5.0),
        "shortest line, 1,000 small pairs": lambda: shapely.shortest_line(SMALL, SMALL_TWO),
    },
    "buffer": {
        "1,000 points": lambda: shapely.buffer(POINTS, 1.0),
        "1,000 small polygons": lambda: shapely.buffer(SMALL, 0.3),
        "1,000 short lines": lambda: shapely.buffer(SHORT_LINES, 0.3),
        "polygon of 1,000 points": lambda: shapely.buffer(COUNTRY, 0.5),
        "polygon of 50,000 points": lambda: shapely.buffer(COAST, 0.5),
        "polygon of 50,000 points, inward": lambda: shapely.buffer(COAST, -0.5),
        "line of 1,000 points": lambda: shapely.buffer(TRACK, 0.5),
        "offset curve, 1,000 short lines": lambda: shapely.offset_curve(SHORT_LINES, 0.3),
        "offset curve, 20,000 points": lambda: shapely.offset_curve(LONG_TRACK, 3.0),
    },
    "index": {
        "build, 1,000 polygons": lambda: shapely.STRtree(SMALL).query(SMALL[0]),
        "boxes, 1,000 queries": lambda: TREE.query(SMALL_TWO),
        "intersects, 1,000 queries": lambda: TREE.query(SMALL_TWO, predicate="intersects"),
        "intersects, 1,000 line queries": lambda: TREE.query(SHORT_LINES, predicate="intersects"),
        "contains, polygons with points": lambda: TREE_POINTS.query(SMALL, predicate="contains"),
        "nearest, 1,000 queries": lambda: TREE.query_nearest(SMALL_TWO),
        "nearest point, 1,000 queries": lambda: TREE_POINTS.nearest(SPREAD),
        "within distance, 1,000 queries": lambda: TREE.query(POINTS, predicate="dwithin", distance=2.0),
    },
    "shape": {
        "area, 1,000 small": lambda: shapely.area(SMALL),
        "length, 1,000 small": lambda: shapely.length(SMALL),
        "centroid, 1,000 small": lambda: shapely.centroid(SMALL),
        "centroid, 50,000 points": lambda: shapely.centroid(COAST),
        "bounds, 1,000 small": lambda: shapely.bounds(SMALL),
        "convex hull, 1,000 small": lambda: shapely.convex_hull(SMALL),
        "convex hull, 20,000 points": lambda: shapely.convex_hull(MANY_POINTS),
        "concave hull, 20,000 points": lambda: shapely.concave_hull(MANY_POINTS, ratio=0.1),
        "smallest rectangle, 1,000 small": lambda: shapely.minimum_rotated_rectangle(SMALL),
        "smallest circle, 1,000 small": lambda: shapely.minimum_bounding_circle(SMALL),
        "largest circle inside, 1,000 points": lambda: shapely.maximum_inscribed_circle(COUNTRY),
        "point on surface, 1,000 small": lambda: shapely.point_on_surface(SMALL),
        "Delaunay triangles, 20,000 points": lambda: shapely.delaunay_triangles(MANY_POINTS),
        "Voronoi cells, 20,000 points": lambda: shapely.voronoi_polygons(MANY_POINTS),
        "triangles in a polygon of 1,000": lambda: shapely.constrained_delaunay_triangles(COUNTRY),
        "simplify, 50,000 points": lambda: shapely.simplify(COAST, 0.01),
        "simplify, not keeping topology": lambda: shapely.simplify(COAST, 0.01, preserve_topology=False),
        "simplify coverage, 2,000 parcels": lambda: shapely.coverage_simplify(PARCELS, 0.5),
        "make valid, star of 101 points": lambda: shapely.make_valid(STAR),
        "make valid, 1,000 small": lambda: shapely.make_valid(SMALL),
        "round to a grid, 1,000 points": lambda: shapely.set_precision(COUNTRY, 0.01),
        "normalize, 1,000 small": lambda: shapely.normalize(SMALL),
    },
    "lines": {
        "node 80 crossing streets": lambda: shapely.node(shapely.multilinestrings(STREETS)),
        "polygonize the streets": lambda: shapely.polygonize(shapely.get_parts(STREETS_NODED)),
        "merge the streets": lambda: shapely.line_merge(STREETS_NODED),
        "point along, 1,000 lines": lambda: shapely.line_interpolate_point(SHORT_LINES, 0.5, normalized=True),
        "place along, 1,000 lines": lambda: shapely.line_locate_point(SHORT_LINES, POINTS),
        "snap, 1,000 small pairs": lambda: shapely.snap(SMALL, NEAR, 0.1),
        "segmentize, 1,000 small": lambda: shapely.segmentize(SMALL, 0.1),
        "shared paths, 1,000 points": lambda: shapely.shared_paths(TRACK, TRACK),
    },
    "reading and writing": {
        "from WKB, 1,000 small": lambda: shapely.from_wkb(WKB_SMALL),
        "from WKB, 50,000 points": lambda: shapely.from_wkb(WKB_COAST),
        "to WKB, 1,000 small": lambda: shapely.to_wkb(SMALL),
        "from WKT, 1,000 small": lambda: shapely.from_wkt(WKT_SMALL),
        "from WKT, 50,000 points": lambda: shapely.from_wkt(WKT_COAST),
        "to WKT, 1,000 small": lambda: shapely.to_wkt(SMALL),
        "to WKT, 50,000 points": lambda: shapely.to_wkt(COAST),
        "from GeoJSON, 50,000 points": lambda: shapely.from_geojson(JSON_COAST),
        "to GeoJSON, 50,000 points": lambda: shapely.to_geojson(COAST),
    },
}


def microseconds(function, least=0.06):
    """The best of several runs, for whatever else the machine does can only add to it."""
    function()
    best, start, runs = float("inf"), time.perf_counter(), 0
    while runs < 3 or (time.perf_counter() - start < least and runs < 2000):
        before = time.perf_counter()
        function()
        best = min(best, time.perf_counter() - before)
        runs += 1
        if best > 1.0:
            break
    return best * 1e6


for group, cases in CASES.items():
    for name, function in cases.items():
        if len(sys.argv) > 1 and not any(word in f"{group}|{name}" for word in sys.argv[1:]):
            continue
        print(f"{group}|{name}|{microseconds(function):.2f}", flush=True)
