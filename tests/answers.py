"""Ask one Shapely installation many seeded questions, or compare what two of them answered.

    python answers.py ask FILE        # once with Shapely from PyPI, once with the wheel from shapely_wheel.sh
    python answers.py compare THEIRS OURS

Predicates must agree on all valid input. Measures of what is built must agree to a relative 1e-9, since rounding differs.
"""
import pickle
import sys
from math import pi

import numpy as np

CASES = 3000
# What may differ, in how many of the cases, and why.
ALLOWED = {
    "buffer area": 2,           # Strips about 1e-7 wide, where a border crosses itself.
    "buffer mitre area": 2,
    "buffer inward area": 2,
    "buffer line area": 1,
    "offset curve length": 3,
}

# A line that covers its two crossings with corners of polygons, which rounding puts beside them.
LINE_OVER_CORNERS = "LINESTRING (5 5, 2 8)"
CORNERS = "MULTIPOLYGON (((2 8, 2 7, 4 6, 2 8)), ((5 5, 5 7, 3 5, 5 3, 5 5)))"
# Repair makes a hole here that meets its shell in one point, off by rounding.
HOLE_ON_SHELL = """MULTIPOLYGON (((1 0, 2 1, 3 2, 2 2, 1 0), (1 -2, -2 0, -3 0, -2 -3, 0 -3, 2 3, -1 -1, 0 -3, 1 -2)),
    ((0 3, -2 1, -3 0, -2 -1, 0 -2, 2 -2, 1 0, 1 0, 1 0, 0 3), (0 3, -2 -1, -1 1, 0 3)))"""


def star(random, whole):
    count = random.integers(3, 25)
    angle = np.sort(random.random(count)) * 2 * pi
    reach = 4 + 16 * random.random(count)
    points = np.c_[random.random() * 30 + reach * np.cos(angle), random.random() * 30 + reach * np.sin(angle)]
    return np.round(points) if whole else points


def questions(shapely):
    random = np.random.default_rng(20)
    polygons, others, invalid, lines, paths = [], [], [], [], []
    while len(polygons) < CASES:
        whole = len(polygons) % 2 == 0
        one, two = shapely.polygons(star(random, whole)), shapely.polygons(star(random, whole))
        if len(invalid) < CASES:
            bow = random.integers(0, 12, (7, 2)) * 1.0 if whole else random.random((7, 2)) * 12
            invalid.append(shapely.polygons(bow))
        # Asked of the coordinates, so that both installations take the same ones.
        if not (shapely.is_valid(one) and shapely.is_valid(two)):
            continue
        polygons.append(one)
        others.append(two)
        lines.append(shapely.linestrings(star(random, whole)))
        paths.append(shapely.linestrings(np.cumsum(random.random((12, 2)) * 4 - 1.5, axis=0)))
    return tuple(np.array(x) for x in (polygons, others, invalid, lines, paths))


def ask(path):
    import shapely

    one, two, invalid, line, walk = questions(shapely)
    area, length, count = shapely.area, shapely.length, shapely.get_num_coordinates
    point = shapely.points(shapely.get_coordinates(two)[: len(one)])
    exact = {"input": shapely.to_wkb(one), "is valid": shapely.is_valid(invalid), "is simple": shapely.is_simple(line)}
    for name in ("intersects", "contains", "covers", "touches", "crosses", "overlaps", "within", "equals", "disjoint", "relate"):
        ask_pair = getattr(shapely, name)
        exact[f"{name} polygons"] = ask_pair(one, two)
        exact[f"{name} line"] = ask_pair(one, line)
        exact[f"{name} lines"] = ask_pair(walk, line)
        exact[f"{name} point"] = ask_pair(one, point)
    exact["relate at corners"] = [shapely.relate(shapely.from_wkt(LINE_OVER_CORNERS), shapely.from_wkt(CORNERS))]
    exact["wkt"] = shapely.to_wkt(one, rounding_precision=16)
    exact["wkt short"] = shapely.to_wkt(one)
    exact["wkb"] = shapely.to_wkb(shapely.from_wkt(shapely.to_wkt(walk, rounding_precision=17)))
    left, right = shapely.STRtree(one).query(two, predicate="intersects")
    exact["index"] = sorted(zip(left.tolist(), right.tolist()))

    close = {"distance": shapely.distance(one, line), "hausdorff": shapely.hausdorff_distance(walk, line)}
    for name in ("intersection", "union", "difference", "symmetric_difference"):
        build = getattr(shapely, name)
        close[f"{name} area"] = area(build(one, two))
        close[f"{name} line length"] = length(build(walk, one)) if name != "union" else length(build(walk, line))
    close["union of all"] = area(shapely.union_all(one[:500]))
    close["buffer area"] = area(shapely.buffer(one, 1.3))
    close["buffer mitre area"] = area(shapely.buffer(one, 1.3, join_style="mitre"))
    close["buffer inward area"] = area(shapely.buffer(one, -0.7))
    close["buffer line area"] = area(shapely.buffer(walk, 0.8))
    close["offset curve length"] = length(shapely.offset_curve(walk, 0.4))
    close["hull area"] = area(shapely.convex_hull(line))
    close["rotated rectangle area"] = area(shapely.minimum_rotated_rectangle(one))
    close["circle"] = shapely.minimum_bounding_radius(one)
    close["triangles area"] = area(shapely.constrained_delaunay_triangles(one))
    close["voronoi length"] = length(shapely.voronoi_polygons(one[::5], only_edges=True))
    close["repaired area"] = area(shapely.make_valid(invalid))
    close["structure area"] = area(shapely.make_valid(invalid, method="structure", keep_collapsed=False))
    hole_on_shell = shapely.from_wkt(HOLE_ON_SHELL)
    close["hole on shell area"] = area(shapely.make_valid(hole_on_shell, method="structure", keep_collapsed=False))
    close["simplify points"] = count(shapely.simplify(one, 0.8)).astype(float)
    both = shapely.multipolygons(np.c_[one, two])
    close["simplify together points"] = count(shapely.simplify(both, 0.8)).astype(float)
    close["centroid"] = shapely.get_coordinates(shapely.centroid(one)).ravel()
    close["line merge length"] = length(shapely.line_merge(shapely.node(line)))
    with open(path, "wb") as file:
        pickle.dump((shapely.__version__, shapely.geos_version, exact, close), file)


def compare(theirs, ours):
    # Both files are made by this script a moment before.
    (*_, exact, close), (*_, our_exact, our_close) = (pickle.load(open(path, "rb")) for path in (theirs, ours))
    is_good = True
    for name, expected in [*exact.items(), *close.items()]:
        if name in exact:
            differing = np.flatnonzero(np.asarray(expected) != np.asarray(our_exact[name]))
        else:
            got = np.atleast_1d(our_close[name])
            differing = np.flatnonzero(~np.isclose(np.atleast_1d(expected), got, rtol=1e-9, atol=1e-9, equal_nan=True))
        if len(differing):
            fits = len(differing) <= ALLOWED.get(name, 0)
            is_good &= fits
            print(f"{'may ' if fits else 'WRONG'} {name}: {len(differing)} differ, first {differing[:4].tolist()}")
    print(f"{len(exact) + len(close)} questions, {'agree' if is_good else 'disagree'}")
    return is_good


if __name__ == "__main__":
    if sys.argv[1] == "ask":
        ask(sys.argv[2])
    elif not compare(*sys.argv[2:]):
        sys.exit(1)
