"""ctypes binding to the library in bin/. Geometries go in as flat arrays; see area.blood."""

from __future__ import annotations

import ctypes
import os
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import numpy as np
import shapely

LIBRARY_PATH = os.environ.get("GEOS_BLOOD_LIBRARY") or (
    Path(__file__).parents[1] / "bin" / ("libgeos_c.1.dylib" if sys.platform == "darwin" else "libgeos_c.so.1"))
LIBRARY = ctypes.CDLL(str(LIBRARY_PATH))
LIBRARY.geometry_index.restype = ctypes.c_bool
LIBRARY.geometry_relate_shells.restype = ctypes.c_uint8
LIBRARY.geometry_tree_size.restype = ctypes.c_uint64
LIBRARY.geometry_tree_query.restype = ctypes.c_uint64
LIBRARY.blood_rt_last_trap_msg.restype = ctypes.c_char_p
# A slice is a pointer and a length, and everything else is a u64 too: all words that are passed alike. Plain
# ints are taken fastest as pointers.
for _name, _slices, _numbers in (("index", 8, 1), ("area", 5, 0), ("locate", 10, 1), ("relate", 19, 1), ("tree_size", 0, 1),
                                 ("tree_build", 3, 0), ("tree_query", 6, 1), ("relate_shells", 1, 2),
                                 ("orientation", 2, 0), ("validity", 5, 0), ("clip", 16, 0)):
    getattr(LIBRARY, f"geometry_{_name}").argtypes = [ctypes.c_void_p] * (2 * _slices + _numbers)

INDEXED_EDGES_MIN = 65  # As in area.blood.
RELATIONS = {"intersects": 0, "covers": 1, "contains": 2}
VALIDITY = ("valid", "not finite", "ring not closed", "ring too short", "self-intersection", "ring self-touch",
            "hole outside shell", "holes nested", "shells nested", "interior disconnected")


def address(array: np.ndarray) -> int:
    if array.size > 0 and array.flags.writeable:  # Several times faster, but only possible then.
        return ctypes.addressof(ctypes.c_char.from_buffer(array))
    return array.ctypes.data


def call(name: str, *arguments):
    """Pass each array as (pointer, rows) and each int as it is; raise if the library trapped."""
    passed = []
    for argument in arguments:
        if isinstance(argument, np.ndarray):
            assert argument.flags.c_contiguous
            passed += (address(argument), len(argument))
        elif isinstance(argument, tuple):
            passed += argument
        else:
            passed.append(argument)
    answer = getattr(LIBRARY, name)(*passed)
    code = LIBRARY.blood_rt_last_trap_code()
    if code != 0:
        raise RuntimeError(f"{name} trapped with code {code}: {LIBRARY.blood_rt_last_trap_msg() or b''!r}")
    return answer


def _in_parts(threads: int, count: int, work) -> None:
    """Call work(start, end) for as many even parts of 0..count as there are threads. ctypes lets go of the
    interpreter during a call, and the library shares nothing between calls."""
    if threads <= 1:
        work(0, count)
        return
    edges = [count * i // threads for i in range(threads + 1)]
    with ThreadPoolExecutor(threads) as pool:
        for _ in pool.map(work, edges[:-1], edges[1:]):  # Raises what a part raised.
            pass


def _offsets(counts: np.ndarray) -> np.ndarray:
    offsets = np.zeros(len(counts) + 1, np.uint64)
    np.cumsum(counts, dtype=np.uint64, out=offsets[1:])
    return offsets


def _layout(geometries: np.ndarray) -> tuple[np.ndarray, ...]:
    """Points and the offsets of rings, polygons and geometries, without the empty polygons."""
    count = len(geometries)
    points_of = shapely.get_num_coordinates(geometries)
    if (np.count_nonzero(shapely.get_type_id(geometries) == shapely.GeometryType.POLYGON) == count
            and np.count_nonzero(points_of) == count and not np.count_nonzero(shapely.get_num_interior_rings(geometries))):
        one_each = np.arange(count + 1, dtype=np.uint64)
        return shapely.get_coordinates(geometries), _offsets(points_of), one_each, one_each
    polygons, geometry_of = shapely.get_parts(geometries, return_index=True)
    kept = ~shapely.is_empty(polygons)
    polygons, geometry_of = polygons[kept], geometry_of[kept]
    rings = shapely.get_rings(polygons)
    return (shapely.get_coordinates(rings), _offsets(shapely.get_num_coordinates(rings)),
            _offsets(shapely.get_num_interior_rings(polygons) + 1), _offsets(np.bincount(geometry_of, minlength=count)))


class Collection:
    """Polygons and multipolygons, indexed unless `edges_min` says otherwise."""

    def __init__(self, geometries, edges_min: int = INDEXED_EDGES_MIN):
        geometries = np.asarray(geometries, dtype=object)
        self._set(*_layout(geometries.reshape(-1)), edges_min)

    @classmethod
    def from_arrays(cls, points, rings, polygons, geometries, edges_min: int = INDEXED_EDGES_MIN):
        self = cls.__new__(cls)
        self._set(points, rings, polygons, geometries, edges_min)
        return self

    def _set(self, points, rings, polygons, geometries, edges_min):
        self.points = np.ascontiguousarray(points, np.float64).reshape(-1, 2)
        self.layout = (self.points, *(np.ascontiguousarray(a, np.uint64) for a in (rings, polygons, geometries)))
        count, items = len(self), len(self.points) // 8 + len(self.layout[1])
        # One room for bounds, spans, boxes and items. Pages that are not written cost nothing.
        starts = (0, 4 * count, 6 * count + 2, 6 * count + 2 + 8 * items)
        self.room = np.empty(starts[3] + items)
        self.bounds = self.room[:starts[1]].reshape(-1, 4)
        base = address(self.room)
        lengths = (count, 2 * count + 2, 2 * items, items)
        index = [value for start, length in zip(starts, lengths) for value in (base + 8 * start, length)]
        layout = [value for array in self.layout for value in (address(array), len(array))]
        if not call("geometry_index", (*layout, edges_min, *index)):
            raise ValueError("offsets out of order or out of range")
        # Whoever passes these must keep the arrays, which are all attributes of this.
        self.passed = (*layout, *index)

    def __len__(self) -> int:
        return len(self.layout[3]) - 1

    def measure(self) -> tuple[np.ndarray, np.ndarray]:
        """The bounds, which were found when this was made (GEOS keeps them too), and the areas."""
        areas = np.zeros(len(self))
        call("geometry_area", *self.layout, areas)
        return self.bounds, areas

    def validity(self, threads: int = 1) -> np.ndarray:
        """Positions in VALIDITY; 0 is valid."""
        faults = np.zeros(len(self), np.uint8)
        _in_parts(threads, len(self), lambda start, end: call(
            "geometry_validity", *self.layout[:3], self.layout[3][start:end + 1], faults[start:end]))
        return faults

    def locate(self, which: int, points: np.ndarray, threads: int = 1) -> np.ndarray:
        """0 outside, 1 boundary, 2 inside."""
        points = np.ascontiguousarray(points, dtype=np.float64).reshape(-1, 2)
        locations = np.zeros(len(points), np.uint8)
        _in_parts(threads, len(points), lambda start, end: call(
            "geometry_locate", self.passed, which, points[start:end], locations[start:end]))
        return locations

    def clip(self, which, rectangles) -> tuple[tuple, np.ndarray]:
        """The parts in each rectangle, as (points, rings, polygons, geometries), and a failure code each (0: none)."""
        which = np.ascontiguousarray(which, dtype=np.uint64)
        rectangles = np.ascontiguousarray(rectangles, dtype=np.float64).reshape(-1, 4)
        failed, counts = np.zeros(len(which), np.uint8), np.zeros(3, np.uint64)
        geometries = np.zeros(len(which) + 1, np.uint64)
        room = [64 * len(which) + 2 * len(self.points) + 1024] * 3  # Pages that are not written cost nothing.
        while True:
            out = (np.empty((room[0], 2)), np.empty(room[1], np.uint64), np.empty(room[2], np.uint64))
            call("geometry_clip", self.passed, which, rectangles, *out, geometries, failed, counts)
            if all(count <= size for count, size in zip(counts.tolist(), room)):
                return (*(array[:count] for array, count in zip(out, counts.tolist())), geometries), failed
            room = counts.tolist()


def to_shapely(points, rings, polygons, geometries) -> np.ndarray:
    """Multipolygons, empty where there is nothing."""
    return shapely.from_ragged_array(shapely.GeometryType.MULTIPOLYGON, points, (rings, polygons, geometries))


def relate(relation: str, a: Collection, b: Collection, left, right, threads: int = 1) -> np.ndarray:
    left, right = np.ascontiguousarray(left, np.uint64), np.ascontiguousarray(right, np.uint64)
    answers = np.zeros(len(left), np.uint8)
    _in_parts(threads, len(left), lambda start, end: call(
        "geometry_relate", a.passed, b.passed, RELATIONS[relation], left[start:end], right[start:end], answers[start:end]))
    return answers.astype(bool)


def relate_one(relation: str, a, b) -> bool:
    """One Shapely geometry against one other, with no Collection made. For more than a few, `relate` costs less each."""
    if type(a) is type(b) is shapely.Polygon:
        # Each step costs about as much as the answer. So there are few, and these two skip Shapely's Python layer.
        pair = np.empty(2, object)
        pair[0], pair[1] = a, b
        first, second = shapely.lib.get_num_coordinates(pair).tolist()
        if first == 0 or second == 0:
            return False
        points = shapely.lib.get_coordinates(pair, False, False, False)
        answer = _relate_shells(_byref(_first_byte(points)), first + second, first, RELATIONS[relation])
        if answer == 1 or answer == 2:
            return answer == 2
        if answer == 0:
            raise RuntimeError(f"geometry_relate_shells trapped: {LIBRARY.blood_rt_last_trap_msg() or b''!r}")
    return bool(relate(relation, Collection(a), Collection(b), [0], [0])[0])  # One of them has a hole or parts.


_relate_shells, _byref, _first_byte = LIBRARY.geometry_relate_shells, ctypes.byref, ctypes.c_char.from_buffer


def orientation(triples: np.ndarray) -> np.ndarray:
    triples = np.ascontiguousarray(triples, dtype=np.float64).reshape(-1, 2)
    signs = np.zeros(len(triples) // 3, np.int32)
    call("geometry_orientation", triples, signs)
    return signs


class BoxTree:
    def __init__(self, leaves: np.ndarray):
        leaves = np.ascontiguousarray(leaves, dtype=np.float64).reshape(-1, 4)
        self.boxes = np.zeros((call("geometry_tree_size", len(leaves)), 4))
        self.items = np.zeros(len(leaves), np.uint64)
        call("geometry_tree_build", leaves, self.boxes, self.items)

    def query(self, queries: np.ndarray, room: int = 0) -> tuple[np.ndarray, np.ndarray]:
        """The (query, leaf) pairs whose closed boxes meet, fetched `room` at a time if that is given."""
        queries = np.ascontiguousarray(queries, dtype=np.float64).reshape(-1, 4)
        room, first, parts = room or 16 * len(queries) + 64, 0, []
        while True:
            pairs, found = (np.empty(room, np.uint64), np.empty(room, np.uint64)), np.zeros(1, np.uint64)
            reached = call("geometry_tree_query", self.boxes, self.items, queries, first, *pairs, found)
            count = int(found[0])
            if reached == first < len(queries):
                room = count
                continue
            parts.append([part[:count] for part in pairs])
            first = reached
            if first == len(queries):
                return tuple(parts[0]) if len(parts) == 1 else tuple(np.concatenate(p) for p in zip(*parts))
