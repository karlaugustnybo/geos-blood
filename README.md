# geos-blood

The whole of [GEOS](https://libgeos.org), the geometry library under Shapely, PostGIS and QGIS, written anew in
[Blood](https://github.com/anomalyco/blood). It has GEOS's own C interface, all 597 functions of version 3.14, so programs
made for GEOS run on it unchanged. [Shapely](https://github.com/shapely/shapely) 2.2.0 does, and comes out
**4.3x faster on average**.

The geometry is in Blood. Objects, reading and writing, and a few short paths are in C, in `c/`. Shapely's Python and its C
extension are Shapely's own, built from its source as it is. GEOS's C++ interface, which it does not promise to keep stable,
is not here.

This is an independent implementation, not affiliated with or endorsed by the GEOS project. No code of GEOS was read or copied.
Some rules follow JTS, which GEOS descends from; [NOTICE](NOTICE) says where.

## Speed

Shapely on geos-blood against the same Shapely on GEOS 3.14.1. Over 102 benchmarks the speedup is 4.3x on average (geometric
mean; the median is 3.4x), and the lowest is a tie.

| Task | GEOS | geos-blood | Speedup |
| --- | ---: | ---: | ---: |
| Distance between two outlines of 50,000 points | 873 ms | 502 µs | **1738x** |
| Are 1,000 points in a polygon of 1,000? | 2.6 ms | 40.3 µs | **63x** |
| Union of 1,000 small polygons | 49.9 ms | 1.7 ms | **30x** |
| Intersection of two 50,000-point polygons | 16.4 ms | 1.1 ms | **15.1x** |
| Simplify 50,000 points | 20.5 ms | 1.2 ms | **16.7x** |
| Is a 50,000-point polygon valid? | 3.2 ms | 379 µs | **8.4x** |
| Merge 2,000 parcels | 34.7 ms | 6.0 ms | **5.7x** |
| Intersection of 1,000 small pairs | 11.8 ms | 2.3 ms | **5.2x** |
| Write 50,000 points as WKT | 5.7 ms | 1.3 ms | **4.2x** |
| Do 1,000 small pairs intersect? | 421 µs | 110 µs | **3.8x** |
| Buffer around 50,000 points | 107 ms | 49.4 ms | **2.2x** |
| Area of 1,000 small polygons | 10.9 µs | 11.0 µs | **0.99x** |

One thread on an Apple M1. The times include Shapely's own share, which is the same on both sides and most of the last row.
[BENCHMARKS.md](BENCHMARKS.md) has every case.

## Download

[Releases](https://github.com/karlaugustnybo/geos-blood/releases) have the built library for macOS arm64, Linux x86-64 and Linux
arm64, with the C headers and the wrapper for batches. For Shapely, run
`./shapely_wheel.sh` in the unpacked folder and install the wheel it makes. macOS blocks libraries that a browser
downloaded; `xattr -dr com.apple.quarantine <folder>` lets this one through.

## Build

Needs Blood 0.0.25, a C compiler and, for Shapely, pkg-config and [uv](https://docs.astral.sh/uv/). On Linux, Blood also needs
Clang 16 or later and lld.

    ./build.sh          # bin/libgeos_c.1.dylib, or bin/libgeos_c.so.1 on Linux
    ./shapely_wheel.sh  # bin/shapely-2.2.0-*.whl, with the library in it
    tests/run.sh        # Shapely's own tests on it, then the same questions to it and to GEOS
    blood check && blood test && blood lint

Then `uv pip install bin/shapely-2.2.0-*.whl` and use Shapely as always. The wheel is for the machine it was built on. A C
program needs `include/geos_c.h` and `-lgeos_c`.

| Platform | |
| --- | --- |
| macOS arm64, Linux arm64, Linux x86-64 | supported |
| Windows, Intel Macs | not supported |

A build for x86-64 needs a processor with AVX2 and FMA, as Blood's compiler itself does. Build with `BLOOD_CPU=generic` for
older ones.

## Is it correct?

- Shapely's own tests: 6,808 pass and 7 fail, which are the Voronoi cells and the equally near items below.
- `tests/answers.py` asks both libraries 76 questions, most about 3,000 seeded cases each. Predicates, relations, reading,
  writing and index results are all the same, and so are measures to rounding. Up to 3 in 3,000 buffers or offset curves differ,
  by strips about 1e-7 wide where a border crosses itself.
- Predicates and validity are decided exactly. Over 60,000 random pairs of valid input, 69 relations differ from GEOS, and
  exact arithmetic sides with this library in all. One gap is known: a collection that mixes lines and areas can get a wrong
  relation where a line passes through a corner that rounding put beside it.
- Of 60,000 random polygons and lines clipped to boxes, this library got none wrong. GEOS got 3 wrong and made about 200 invalid.

### Where it differs from GEOS

- **Voronoi cells with a tolerance** are made for ordinary input where GEOS fails with an error. Five of Shapely's tests expect
  the error.
- **Fréchet distance and the boundary of several lines** are right where GEOS is not: against brute force, GEOS was wrong in 42 of
  545 distances, and this library in none.
- **Disjoint** is true in GEOS for a line without length and a line that it touches, though the two also intersect. Not here.
- **Curves** are read, written, counted and measured. For anything more this library answers with an error, where GEOS
  crashed in 38 of the calls tried.
- **Contested slivers**: when a coverage is cleaned, an overlap or a gap goes to the neighbour the chosen rule names. If several
  touch, the outcome depends on which is given out first, and GEOS does not document its order. About 3% of outcomes differ with
  ordinary overlaps, 20% with heavy ones. The pieces and the total area are the same.
- **Repair by the structure method** gives valid polygons in all of 24,000 random cases, where 465 from GEOS were not valid.
- **Simplifying** leaves out spikes without width that GEOS keeps when topology is not kept. When it is, 11 of 60,000 random pairs of
  rings, most of which cross, come out with other points.
- **Single-sided buffers, NaN coordinates and hulls of polygons** differ in some odd cases, on purpose.
- **Written numbers** differ from GEOS in the last digit for 0.7% of random numbers. All read back to the same number.
- **Interrupting** a call takes effect when the running algorithm is done, not in the middle of it.
- **Equally near items** of an index can come in another order. Two of Shapely's tests expect GEOS's.

## The batch interface

The library also has `geometry_*` functions, which take many polygons at once in flat arrays (`include/geometry.h`), and
`python/blood_geometry.py` wraps them for NumPy. They do less, only polygons, their predicates, validity, clipping to rectangles
and a box tree, but skip the objects: **11x faster than Shapely on GEOS** on average over 78 benchmarks. Single small calls from
Python are slower, so pass batches.

    import numpy as np, shapely
    from blood_geometry import BoxTree, Collection, relate, relate_one, to_shapely

    islands, cells = Collection(island_polygons), Collection(cell_polygons)  # Arrays of Shapely polygons.
    relate("intersects", islands, cells, [0, 0, 1], [5, 6, 7])               # One answer for each pair.
    relate_one("intersects", island, cell)                                   # Two Shapely geometries, no Collection.
    islands.locate(0, np.array([[0.5, 0.5]]))                                # 0 outside, 1 boundary, 2 inside.
    parts, failed = islands.clip([0, 1], [[0, 0, 1, 1], [2, 2, 3, 3]])       # min_x, min_y, max_x, max_y.
    to_shapely(*parts)
    islands.validity()                                                       # Positions in VALIDITY; 0 is valid.

The wrapper looks for the library in `bin/`, or where `GEOS_BLOOD_LIBRARY` says. Its calls go through ctypes, which lets go of
the interpreter, and the library keeps nothing between calls. So several threads can read the same collection, and
`relate`, `locate` and `validity` take a number of `threads` to divide a batch over.

From C, call `geometry_index` first, or only `geometry_relate_shells` for a single pair of polygons without holes. The
comments in `library.blood` say what each function takes. A call that traps returns 0 or nothing, and
`blood_last_trap_code()` tells it apart.

### Input

Rings are closed, and their direction and starting point do not matter. The layout is that of `shapely.to_ragged_array`; see
the top of `area.blood`. `geometry_index` checks the offsets and must pass before any other call. A collection has at most
2^32 - 1 points and 2^30 - 2 rings.

Everything except validity assumes a valid geometry (OGC rules, as `shapely.is_valid`). For an invalid one the predicates
return some answer, and clipping returns something or a failure code. Validity takes any offsets that pass the check, and
non-finite coordinates. It applies the full rules: closed rings of three distinct points or more, no self-intersection or
self-touch, holes in their shell and not in each other, shells apart, and a connected interior.

### What is exact

- **Orientation and segment contact** are exact for all finite doubles, subnormals and the largest included. A
  floating-point filter decides most calls; the rest are summed exactly, with no overflow or underflow.
- **`locate`, `intersects`, `covers`, `contains` and validity** use nothing else and never build a rounded point, so they
  are exact too. Sets are closed: a shared edge or a single shared vertex intersects, a polygon that fills a hole touches
  the polygon around it, and parts of a multipolygon cover together. An empty geometry has no relation to anything. For
  two areas `contains` equals `covers`; for points, `contains` is "inside" and `covers` is not "outside".
- **The grid**, used from 64 queries of one geometry in a row, only answers what is certain. The rest goes on to the
  exact predicates, so it changes no answer.
- **Bounds** are exact. **Area** is a rounded sum, off by a few ulps of the sum of its terms. It overflows once a ring's
  extent passes about 1e154, and loses its value to underflow below about 1e-154.
- **Clipping** decides exactly which edges enter, through which side, and in what order. Only cut points are rounded:
  exactly on their side, and a few ulps off along it.

A rounded cut can pass a vertex on the wrong side. So the surroundings of the rounded edges are checked, and if a vertex or
another cut is that near, the validity of the whole result. If it is not valid, sides are moved in by at most 2, then 8,
then 32 units of 2^-52 of the rectangle's largest coordinate, onto a vertex that lies that close. If that does not help either,
cut edges are led through the vertices that their rounding may have moved them across, and all polygons are traced together:
where rounding leaves no gap two polygons are joined, and where it leaves no land one is parted. Consequences:

- what comes back is valid, or empty with failure code 2 if no attempt was;
- code 2 has not been seen for valid input with a largest coordinate between 1e-140 and 1e140. Outside that range the last
  attempt cannot measure its distances. There, 13 of 2,714 clips made to be as hard as possible got code 2;
- a strip, bridge or crack a few ulps wide may vanish, and with it what joins or parts two polygons;
- contact along a side or at a point leaves nothing, where GEOS may return a line or a point;
- coordinate differences must not overflow, so stay below 2^1022.

### Its checks

    export PYTHONPATH=python
    alias py='uv run --no-project --python 3.13 --with numpy==2.5.5 --with shapely==2.2.0 python'
    py python/fingerprint.py              # The results are the same to the last bit on every platform.
    py python/differential.py --rounds 4  # Compares with Shapely on GEOS; exact rational arithmetic decides.
    py python/bench.py

26 rounds gave no failures over 73,647 clips, 60,688 validity checks, 283,064 located points and 345,042 pairs for each of three
predicates. In those, GEOS was the one in error for 62 points, 28 pairs and one clip.

## Licence

[0BSD](LICENSE), except for what [NOTICE](NOTICE) lists. A wheel from `shapely_wheel.sh` contains Shapely, which is BSD 3-Clause.
