"""Check that results are the same to the last bit on every platform.

    PYTHONPATH=python <python with numpy and shapely> python/fingerprint.py

Prints a hash of the raw bytes of every kind of result and fails if it is not the one below. The input comes from
seeded integers and single arithmetic operations, because sines and the like differ between platforms.
"""

import hashlib
import sys

import numpy as np

from blood_geometry import BoxTree, Collection, orientation, relate

EXPECTED = "ddb0ff2eb8c3d94a4a6f1639bef1e84679c293d0ac868bf6e5a0abe8910dc879"


def band(rng, count: int, scale: float, centre) -> np.ndarray:
    """A closed ring that runs right along a rough lower side and back along a rough upper one."""
    x = np.sort(rng.choice(2**20, count, replace=False)) / 2.0**19 - 1.0
    x[0], x[-1] = -1.0, 1.0  # Wide enough for the hole.
    low, high = (rng.integers(2**30, 2**31, count) / 2.0**31 for _ in range(2))
    ring = np.concatenate([np.stack([x, -low], axis=1), np.stack([x, high], axis=1)[::-1]])
    return np.concatenate([ring, ring[:1]]) * scale + centre


def collection(rng, sizes) -> Collection:
    """For each size a band with a hole, and beside it one without."""
    rings = [ring for size in sizes for ring in (band(rng, size, 1.0, (0.1, 0.2)), band(rng, size, 0.3, (0.1, 0.2)),
                                                 band(rng, size, 0.7, (3.1, 0.3)))]
    count = len(sizes)
    polygons = np.stack([3 * np.arange(count), 3 * np.arange(count) + 2], axis=1).reshape(-1)
    return Collection.from_arrays(np.concatenate(rings), np.cumsum([0, *map(len, rings)]), [*polygons, 3 * count], 2 * np.arange(count + 1))


def results(rng):
    a, b = (collection(rng, [3, 5, 20, 80, 300, 2000]) for _ in range(2))
    boxes = (np.sort(rng.integers(0, 2**31, (500, 2, 2)), axis=1) / 2.0**29 - 1.0).reshape(-1, 4)
    points = rng.integers(-(2**31), 2**32, (4000, 2)) / 2.0**30
    corners = a.points[rng.integers(len(a.points), size=(4000, 3))]
    corners[:, 2] = (corners[:, 0] + corners[:, 1]) / 2
    left, right = np.divmod(np.arange(36), 6)
    cells = Collection.from_arrays(boxes[:, [0, 1, 2, 1, 2, 3, 0, 3, 0, 1]].reshape(-1, 2), 5 * np.arange(501), np.arange(501), np.arange(501))
    tree = BoxTree(boxes)
    yield from (a.room[:4 * len(a)], a.measure()[1], a.validity(), b.validity(), orientation(corners), tree.boxes, tree.items, *tree.query(boxes))
    for relation in ("intersects", "covers"):
        yield relate(relation, a, b, left, right)
        yield from (relate(relation, a, cells, np.full(500, i), np.arange(500)) for i in range(6))
    for i in range(6):
        yield a.locate(i, points)
        yield a.locate(i, a.points)
        (cut, *offsets), failed = a.clip(np.full(500, i), boxes)
        yield from (cut, *offsets, failed, Collection.from_arrays(cut, *offsets).measure()[1])


def main() -> int:
    digest, count = hashlib.sha256(), 0
    for seed in range(20):
        for array in results(np.random.default_rng(seed)):
            digest.update(np.ascontiguousarray(array).tobytes())
            count += array.size
    same = digest.hexdigest() == EXPECTED
    print(f"{count:,} numbers, {digest.hexdigest()}, {'as expected' if same else 'NOT ' + EXPECTED}")
    return 0 if same else 1


if __name__ == "__main__":
    sys.exit(main())
