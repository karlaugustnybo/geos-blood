"""The same predicates in rational arithmetic, written another way: slow, and right by construction.

Edges are cut at every meeting point and each piece is judged by its midpoint, so nothing here depends on
the angular reasoning in relate.blood. It settles every disagreement between Blood and GEOS.
"""

from __future__ import annotations

from fractions import Fraction

import shapely


def rings_of(geometry) -> list[list[list[tuple[Fraction, Fraction]]]]:
    """Polygons, each a list of closed rings of exact points without repeats."""
    polygons = []
    for polygon in shapely.get_parts(geometry):
        if polygon.is_empty:
            continue
        rings = []
        for ring in shapely.get_rings(polygon):
            points = [(Fraction(x), Fraction(y)) for x, y in shapely.get_coordinates(ring).tolist()]
            rings.append([p for i, p in enumerate(points) if i == 0 or p != points[i - 1]])
        polygons.append(rings)
    return polygons


def edges_of(polygons):
    return [edge for rings in polygons for ring in rings for edge in zip(ring, ring[1:])]


def orientation(a, b, c) -> int:
    value = (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0])
    return (value > 0) - (value < 0)


def on_segment(p, a, b) -> bool:
    return (min(a[0], b[0]) <= p[0] <= max(a[0], b[0]) and min(a[1], b[1]) <= p[1] <= max(a[1], b[1])
            and orientation(a, b, p) == 0)


def locate(polygons, p) -> int:
    inside = False
    for a, b in edges_of(polygons):
        if on_segment(p, a, b):
            return 1
        if (a[1] > p[1]) != (b[1] > p[1]) and a[0] + (p[1] - a[1]) * (b[0] - a[0]) / (b[1] - a[1]) > p[0]:
            inside = not inside
    return 2 if inside else 0


def meetings(a, b, c, d) -> list:
    """The points of ab that cd cuts it at: one, or the ends of the shared stretch."""
    ux, uy, vx, vy = b[0] - a[0], b[1] - a[1], d[0] - c[0], d[1] - c[1]
    cross = ux * vy - uy * vx
    if cross == 0:
        return [p for p in (c, d) if on_segment(p, a, b)] + [p for p in (a, b) if on_segment(p, c, d)]
    t = ((c[0] - a[0]) * vy - (c[1] - a[1]) * vx) / cross
    s = ((c[0] - a[0]) * uy - (c[1] - a[1]) * ux) / cross
    return [(a[0] + t * ux, a[1] + t * uy)] if 0 <= t <= 1 and 0 <= s <= 1 else []


def intersects(a, b) -> bool:
    if any(meetings(*e, *f) for e in edges_of(a) for f in edges_of(b)):
        return True
    return any(locate(b, rings[0][0]) for rings in a) or any(locate(a, rings[0][0]) for rings in b)


def interior_point(rings):
    """A point inside one polygon, half way along the widest gap of a level between two vertex heights."""
    heights = sorted({y for _, y in rings[0]})
    level = (heights[0] + heights[1]) / 2
    crossings = sorted(a[0] + (level - a[1]) * (b[0] - a[0]) / (b[1] - a[1])
                       for a, b in edges_of([rings]) if (a[1] > level) != (b[1] > level))
    return (crossings[0] + crossings[1]) / 2, level


def covers(a, b) -> bool:
    if not a or not b:
        return False
    b_edges = edges_of(b)
    for p, q in edges_of(a):
        cuts = sorted({p, q, *(m for edge in b_edges for m in meetings(p, q, *edge))})
        if any(locate(b, ((m[0] + n[0]) / 2, (m[1] + n[1]) / 2)) == 2 for m, n in zip(cuts, cuts[1:])):
            return False
    return all(locate(a, interior_point(rings)) != 0 for rings in b)


def edges_cross(polygons) -> bool:
    """Whether some two edges cross where neither ends, which no valid geometry has."""
    edges = edges_of(polygons)
    for i, (a, b) in enumerate(edges):
        for c, d in edges[:i]:
            if orientation(a, b, c) * orientation(a, b, d) < 0 and orientation(c, d, a) * orientation(c, d, b) < 0:
                return True
    return False


def is_simple_ring(polygons) -> bool:
    """Whether this is one ring whose edges meet only where one follows another, which is all it needs."""
    if len(polygons) != 1 or len(polygons[0]) != 1:
        return False
    edges = edges_of(polygons)
    for i, (a, b) in enumerate(edges):
        for j, (c, d) in enumerate(edges[:i]):
            shared = {a} if j == i - 1 else {b} if j == 0 and i == len(edges) - 1 else set()
            if len(edges) < 3 or not set(meetings(a, b, c, d)) <= shared:
                return False
    return len(edges) >= 3


def clipped_area(polygons, rectangle) -> Fraction:
    """The area of the part in a rectangle: each ring cut by one side after another. The rings may run along
    the sides more than once then, which leaves their signed area as it is."""
    x_low, y_low, x_high, y_high = (Fraction(value) for value in rectangle)
    total = Fraction(0)
    for rings in polygons:
        for number, ring in enumerate(rings):
            turn = 1 if _twice_area(ring) > 0 else -1
            for axis, limit, sign in ((0, x_low, 1), (0, x_high, -1), (1, y_low, 1), (1, y_high, -1)):
                ring = _cut(ring, axis, limit, sign)
            total += (turn if number == 0 else -turn) * _twice_area(ring)
    return total / 2


def _twice_area(ring) -> Fraction:
    return sum((a[0] * b[1] - a[1] * b[0] for a, b in zip(ring, ring[1:])), Fraction(0))


def _cut(ring, axis, limit, sign):
    kept = []
    for a, b in zip(ring, ring[1:]):
        a_depth, b_depth = sign * (a[axis] - limit), sign * (b[axis] - limit)
        if a_depth >= 0:
            kept.append(a)
        if a_depth * b_depth < 0:
            share = a_depth / (a_depth - b_depth)
            kept.append((a[0] + share * (b[0] - a[0]), a[1] + share * (b[1] - a[1])))
    return kept + kept[:1]
