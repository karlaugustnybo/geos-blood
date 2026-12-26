# geos-blood

Planar polygon geometry in [Blood](https://github.com/anomalyco/blood), with a C interface and a small Python wrapper:
exact predicates between polygons, clipping to rectangles, validity and a box tree.

This is an independent implementation. It is not affiliated with or endorsed by the GEOS project, no code in it comes
from GEOS or JTS, and it covers only part of what GEOS does.

| File | What it has |
| --- | --- |
| `exact.blood` | orientation and segment contact, exact for every finite input |
| `box_tree.blood` | a static box tree |
| `area.blood` | polygons and multipolygons in flat arrays, their index, bounds and area |
| `grid.blood` | a raster of one area, for asking it many things |
| `relate.blood` | `locate`, `intersects`, `covers`, `contains` |
| `validity.blood` | validity, with the reason |
| `clip.blood` | clipping to an axis-aligned rectangle |
| `library.blood` | the C functions, `geometry_*`, which take batches |
| `include/geometry.h` | their C header, written by the compiler |
| `c/` | a benchmark of single pairs against GEOS, with no Python on either side |
| `python/` | the wrapper, an exact oracle, the comparison with Shapely, the benchmark |

## Build and test

Needs Blood 0.0.23. On Linux, Blood also needs Clang 16 or later and lld. The library itself needs no Python; the wrapper,
the comparison with Shapely and the main benchmark do, and they run with [uv](https://docs.astral.sh/uv/).

    # The library is libgeometry.dylib on macOS and libgeometry.so on Linux.
    blood build geometry --emit cdylib --lto thin --emit-header include/geometry.h -o bin/libgeometry.dylib
    blood check && blood test && blood lint

    export PYTHONPATH=python
    alias py='uv run --no-project --python 3.13 --with numpy==2.5.5 --with shapely==2.2.0 python'
    py python/fingerprint.py
    py python/differential.py --rounds 4
    py python/bench.py

Every fixture is synthetic and seeded. `differential.py --first 4` starts at another seed, to split a long run.

| Platform | |
| --- | --- |
| macOS arm64, Linux arm64, Linux x86-64 | supported |
| Windows, Intel Macs | not supported |

A build for x86-64 needs a processor with AVX2 and FMA, as Blood's compiler itself does. Build with `BLOOD_CPU=generic` for
older ones; the results are the same. They are the same to the last bit on every platform, which `fingerprint.py` checks:
nothing depends on the system's maths library, and the only fused operations are two that the code asks for by name.

## Use from Python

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

## Input

Rings are closed, and their direction and starting point do not matter. The layout is that of `shapely.to_ragged_array`; see
the top of `area.blood`. `geometry_index` checks the offsets and must pass before any other call. A collection has at most
2^32 - 1 points and 2^30 - 2 rings.

Everything except validity assumes a valid geometry (OGC rules, as `shapely.is_valid`). For an invalid one the predicates
return some answer, and clipping returns something or a failure code. Validity takes any offsets that pass the check, and
non-finite coordinates. It applies the full rules: closed rings of three distinct points or more, no self-intersection or
self-touch, holes in their shell and not in each other, shells apart, and a connected interior.

## What is exact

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

## Checked against Shapely

`python/differential.py` compares every answer with Shapely 2.2.0 (GEOS 3.14.1) on seeded random and hand-built shapes, many
of them an ulp from touching. Where the two differ, exact rational arithmetic decides. Clips must be valid, and their area
must be within 2^-48 of the largest coordinate squared of the exact one, and so must the symmetric difference with Shapely's.

26 rounds gave no failures over 73,647 clips, 60,688 validity checks, 283,064 located points and 345,042 batched pairs for
each of the three predicates. In those, GEOS was the one in error for 62 points, 28 pairs under `covers` and `contains`, and
one clip.

## Speed

Measured on 26 December 2026 on an Apple M1 with 8 GB, in ordinary desktop use, against Shapely 2.2.0 (GEOS 3.14.1) and its
vectorised or prepared calls. Times are per item, the best of several runs in which the libraries took turns, and their
answers were compared. `python/bench.py` makes the fixtures. One thread unless it says otherwise.

| Summary | Times as fast as Shapely |
| --- | --- |
| Many pairs, 6 to 30,000 points | 5.9 to 8.5 |
| One prepared polygon, many cells | 6.6 to 149.5 |
| One prepared polygon, many points | 5.7 to 14.9 |
| Clip, against `intersection` | 19.4 to 438.3 |
| Clip, against `clip_by_rect` | 5.8 to 127.8 |
| Validity | 3.9 to 32 |
| Bounds and area | 2.4 to 2.8 |
| Box tree, build and query | 6 to 7.5 |
| Index and first query, batches | 2.9 to 6.2 |
| One polygon of 10,000 or 300,000 points, any way | 1.3 to 6.1 |
| One polygon of 100 points, `relate_one`, against preparing and asking | 1.0 |
| One polygon of 100 points, as a `Collection` | 0.1 to 0.2, so slower |

It is slower than GEOS in these places:

- **A `Collection` for one small polygon.** Nearly all of the time is NumPy and ctypes: a `relate` call costs about 6 µs before
  it does any work. Pass batches, or use `relate_one` for a single pair.
- **A plain `shapely.intersects` of one pair from Python.** At 100 points it takes 0.9 µs and `relate_one` about 3 µs. Anything
  that goes through ctypes loses here. The tables below compare `relate_one` with preparing and asking.
- **From C, a pair whose boxes do not meet.** GEOS has kept their bounds, and `geometry_relate_shells` has to find them. This
  case is not in the tables.
- **From C, a plain question at 10,000 points where the first crossing is found early** ("on the edge" below).

### Many pairs of polygons, nothing prepared

| Question | Items | Blood | Shapely | Times as fast |
| --- | ---: | ---: | ---: | ---: |
| intersects, 6 points | 20,000 | 141 ns | 1.2 µs | 8.5 |
| covers, 6 points | 20,000 | 112 ns | 723 ns | 6.5 |
| intersects, 30 points | 10,000 | 242 ns | 1.7 µs | 6.9 |
| covers, 30 points | 10,000 | 206 ns | 1.6 µs | 7.6 |
| intersects, 300 points | 2,000 | 881 ns | 5.6 µs | 6.4 |
| covers, 300 points | 2,000 | 845 ns | 6.6 µs | 7.9 |
| intersects, 3,000 points | 200 | 5.2 µs | 38.4 µs | 7.3 |
| covers, 3,000 points | 200 | 5.3 µs | 41.3 µs | 7.8 |
| intersects, 30,000 points | 20 | 47.9 µs | 281 µs | 5.9 |
| covers, 30,000 points | 20 | 49.2 µs | 387 µs | 7.9 |

### One prepared polygon against many cells or points

| Question | Items | Blood | Shapely | Times as fast |
| --- | ---: | ---: | ---: | ---: |
| intersects, coast of 100, small cells | 20,000 | 24 ns | 160 ns | 6.8 |
| covers, coast of 100, small cells | 20,000 | 28 ns | 300 ns | 10.9 |
| contains, coast of 100, small cells | 20,000 | 28 ns | 312 ns | 11.1 |
| intersects, coast of 100, large cells | 20,000 | 46 ns | 314 ns | 6.8 |
| covers, coast of 100, large cells | 20,000 | 49 ns | 340 ns | 6.9 |
| contains, coast of 100, large cells | 20,000 | 49 ns | 345 ns | 7.1 |
| points inside, coast of 100 | 100,000 | 10 ns | 60 ns | 5.7 |
| intersects, coast of 10,000, small cells | 20,000 | 31 ns | 407 ns | 13.2 |
| covers, coast of 10,000, small cells | 20,000 | 31 ns | 529 ns | 16.8 |
| contains, coast of 10,000, small cells | 20,000 | 33 ns | 535 ns | 16.4 |
| intersects, coast of 10,000, large cells | 20,000 | 60 ns | 799 ns | 13.3 |
| covers, coast of 10,000, large cells | 20,000 | 67 ns | 1.3 µs | 19.1 |
| contains, coast of 10,000, large cells | 20,000 | 64 ns | 1.2 µs | 18.2 |
| points inside, coast of 10,000 | 100,000 | 10 ns | 148 ns | 14.4 |
| intersects, coast of 300,000, small cells | 20,000 | 50 ns | 595 ns | 11.8 |
| covers, coast of 300,000, small cells | 20,000 | 50 ns | 804 ns | 16.2 |
| contains, coast of 300,000, small cells | 20,000 | 50 ns | 852 ns | 17.0 |
| intersects, coast of 300,000, large cells | 20,000 | 82 ns | 5.6 µs | 68.1 |
| covers, coast of 300,000, large cells | 20,000 | 87 ns | 12.8 µs | 147.2 |
| contains, coast of 300,000, large cells | 20,000 | 84 ns | 12.5 µs | 149.5 |
| points inside, coast of 300,000 | 100,000 | 15 ns | 219 ns | 14.9 |
| intersects, 400 islands with lakes, small cells | 20,000 | 194 ns | 2.8 µs | 14.2 |
| covers, 400 islands with lakes, small cells | 20,000 | 183 ns | 1.3 µs | 7.0 |
| contains, 400 islands with lakes, small cells | 20,000 | 184 ns | 1.3 µs | 7.2 |
| intersects, 400 islands with lakes, large cells | 20,000 | 410 ns | 2.7 µs | 6.6 |
| covers, 400 islands with lakes, large cells | 20,000 | 82 ns | 2.4 µs | 28.8 |
| contains, 400 islands with lakes, large cells | 20,000 | 82 ns | 2.4 µs | 28.9 |
| points inside, 400 islands with lakes | 100,000 | 56 ns | 478 ns | 8.5 |

### Clipping to rectangles

| Against | Items | Blood | Shapely | Times as fast |
| --- | ---: | ---: | ---: | ---: |
| intersection, coast of 100, small rectangles | 2,000 | 535 ns | 11.1 µs | 20.8 |
| clip_by_rect, coast of 100, small rectangles | 2,000 | 527 ns | 3.4 µs | 6.5 |
| intersection, coast of 100, large rectangles | 2,000 | 637 ns | 12.4 µs | 19.4 |
| clip_by_rect, coast of 100, large rectangles | 2,000 | 625 ns | 3.6 µs | 5.8 |
| intersection, coast of 10,000, small rectangles | 200 | 1.1 µs | 152 µs | 132.7 |
| clip_by_rect, coast of 10,000, small rectangles | 200 | 1.0 µs | 34.2 µs | 33.1 |
| intersection, coast of 10,000, large rectangles | 200 | 5.3 µs | 278 µs | 52.3 |
| clip_by_rect, coast of 10,000, large rectangles | 200 | 5.1 µs | 42.3 µs | 8.3 |
| intersection, coast of 300,000, small rectangles | 10 | 9.4 µs | 4.1 ms | 438.3 |
| clip_by_rect, coast of 300,000, small rectangles | 10 | 7.5 µs | 959 µs | 127.8 |
| intersection, coast of 300,000, large rectangles | 10 | 52.1 µs | 7.6 ms | 145.6 |
| clip_by_rect, coast of 300,000, large rectangles | 10 | 50.8 µs | 1.2 ms | 23.3 |
| intersection, 400 islands with lakes, small rectangles | 50 | 1.6 µs | 176 µs | 113.2 |
| clip_by_rect, 400 islands with lakes, small rectangles | 50 | 1.3 µs | 145 µs | 108.3 |
| intersection, 400 islands with lakes, large rectangles | 50 | 16.6 µs | 875 µs | 52.7 |
| clip_by_rect, 400 islands with lakes, large rectangles | 50 | 14.7 µs | 153 µs | 10.4 |
| intersection, many of 30 points, one each | 5,000 | 346 ns | 7.9 µs | 23.0 |
| clip_by_rect, many of 30 points, one each | 5,000 | 342 ns | 3.2 µs | 9.2 |

### From a polygon to the first answer

| Case | Items | Blood | Shapely | Times as fast |
| --- | ---: | ---: | ---: | ---: |
| index and first query from arrays, 100 points | 1 | 12.6 µs | 2.9 µs | 0.2 |
| index and first query from Shapely, 100 points | 1 | 20.8 µs | 3.0 µs | 0.1 |
| one pair in one call from Shapely, 100 points | 1 | 2.8 µs | 2.8 µs | 1.0 |
| index and first query from arrays, 10,000 points | 1 | 19.5 µs | 47.3 µs | 2.4 |
| index and first query from Shapely, 10,000 points | 1 | 37.0 µs | 47.4 µs | 1.3 |
| one pair in one call from Shapely, 10,000 points | 1 | 28.0 µs | 47.2 µs | 1.7 |
| index and first query from arrays, 300,000 points | 1 | 221 µs | 1.4 ms | 6.1 |
| index and first query from Shapely, 300,000 points | 1 | 514 µs | 1.4 ms | 2.6 |
| one pair in one call from Shapely, 300,000 points | 1 | 770 µs | 1.4 ms | 1.8 |
| index and first query, batch of 5,000 with 100 points | 5,000 | 250 ns | 718 ns | 2.9 |
| index and first query, batch of 50 with 10,000 points | 50 | 7.4 µs | 45.3 µs | 6.2 |

### Validity, bounds and area

| Case | Items | Blood | Shapely | Times as fast |
| --- | ---: | ---: | ---: | ---: |
| validity, 6 points | 20,000 | 20 ns | 651 ns | 32.0 |
| bounds and area, 6 points | 20,000 | 7 ns | 19 ns | 2.6 |
| validity, 100 points | 3,000 | 838 ns | 3.3 µs | 3.9 |
| bounds and area, 100 points | 3,000 | 40 ns | 94 ns | 2.4 |
| validity, 10,000 points | 30 | 77.6 µs | 592 µs | 7.6 |
| bounds and area, 10,000 points | 30 | 3.6 µs | 10.0 µs | 2.8 |
| validity, 300,000 points | 1 | 2.6 ms | 24.7 ms | 9.5 |
| bounds and area, 300,000 points | 1 | 105 µs | 298 µs | 2.8 |
| validity, 400 islands with lakes | 1 | 881 µs | 4.1 ms | 4.7 |

### Box tree, 100,000 boxes

| Case | Items | Blood | Shapely | Times as fast |
| --- | ---: | ---: | ---: | ---: |
| box tree build | 100,000 | 19 ns | 141 ns | 7.5 |
| box tree query | 20,000 | 121 ns | 726 ns | 6.0 |

### Four threads, both libraries threaded

| Case | Items | Blood | Shapely | Times as fast | Blood against its own single thread |
| --- | ---: | ---: | ---: | ---: | ---: |
| prepared intersects, 400 islands, large cells | 200,000 | 84 ns | 874 ns | 10.4 | 2.7 |
| prepared points inside, 400 islands | 1,000,000 | 11 ns | 136 ns | 12.2 | 2.2 |
| pairs intersects, 3,000 points | 400 | 3.2 µs | 12.9 µs | 4.1 | 1.6 |
| validity, 10,000 points | 64 | 33.8 µs | 175 µs | 5.2 | 2.3 |

### One pair in one call from C, no Python

`c/bench_one_pair.c`, against GEOS 3.14.1. "Prepared" makes and destroys GEOS's index around the question.

| Points | The second is | Blood | GEOS, prepared | GEOS, plain | Times as fast as the quicker |
| --- | --- | ---: | ---: | ---: | ---: |
| 6 and 6 | inside | 88 ns | 187 ns | 345 ns | 2.1 |
| 6 and 6 | on the edge | 109 ns | 1.7 µs | 422 ns | 3.9 |
| 6 and 6 | only boxes meet | 143 ns | 1.1 µs | 1.3 µs | 7.6 |
| 50 and 6 | inside | 170 ns | 362 ns | 432 ns | 2.1 |
| 50 and 6 | on the edge | 207 ns | 2.3 µs | 508 ns | 2.5 |
| 50 and 6 | only boxes meet | 165 ns | 1.5 µs | 1.8 µs | 9.2 |
| 100 and 4 | inside | 307 ns | 572 ns | 538 ns | 1.8 |
| 100 and 4 | on the edge | 397 ns | 3.1 µs | 585 ns | 1.5 |
| 100 and 4 | only boxes meet | 350 ns | 2.1 µs | 2.2 µs | 6.0 |
| 100 and 30 | inside | 321 ns | 574 ns | 538 ns | 1.7 |
| 100 and 30 | on the edge | 436 ns | 3.5 µs | 635 ns | 1.5 |
| 100 and 30 | only boxes meet | 437 ns | 2.4 µs | 2.6 µs | 5.5 |
| 100 and 100 | inside | 500 ns | 574 ns | 543 ns | 1.1 |
| 100 and 100 | on the edge | 597 ns | 4.7 µs | 732 ns | 1.2 |
| 100 and 100 | only boxes meet | 570 ns | 3.2 µs | 3.4 µs | 5.6 |
| 1,000 and 4 | inside | 1.5 µs | 4.5 µs | 2.5 µs | 1.6 |
| 1,000 and 4 | on the edge | 1.6 µs | 10.1 µs | 1.8 µs | 1.1 |
| 1,000 and 4 | only boxes meet | 1.5 µs | 6.1 µs | 9.2 µs | 4.1 |
| 1,000 and 100 | inside | 1.7 µs | 4.4 µs | 2.5 µs | 1.4 |
| 1,000 and 100 | on the edge | 1.9 µs | 11.2 µs | 1.9 µs | 1.0 |
| 1,000 and 100 | only boxes meet | 1.8 µs | 7.3 µs | 10.4 µs | 4.2 |
| 10,000 and 4 | inside | 16.8 µs | 42.3 µs | 21.4 µs | 1.3 |
| 10,000 and 4 | on the edge | 17.2 µs | 73.9 µs | 13.7 µs | 0.8 |
| 10,000 and 4 | only boxes meet | 17.1 µs | 39.9 µs | 75.7 µs | 2.3 |
| 10,000 and 100 | inside | 17.3 µs | 42.1 µs | 21.3 µs | 1.2 |
| 10,000 and 100 | on the edge | 17.4 µs | 68.6 µs | 13.8 µs | 0.8 |
| 10,000 and 100 | only boxes meet | 17.3 µs | 41.2 µs | 77.0 µs | 2.4 |

## Not here

`make_valid`, general overlay, buffers, lines, geodesics, and reading or writing formats. Clipping is to rectangles only.
The index of a large geometry is built again inside a call that needs it, unless the caller built it first and passes it in.

The methods are published ones: Shewchuk's idea of a filter before an exact predicate, with a wide integer sum as the exact
part; Knuth's two-sum; Cohen and Sutherland's outcodes; a tree packed in the order of a Hilbert curve.

## Licence

[0BSD](LICENSE).
