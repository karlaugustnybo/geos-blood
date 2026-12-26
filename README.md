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

Best of several runs on an Apple M1 with Shapely 2.2.0's vectorised or prepared calls, on fixtures that `python/bench.py`
makes. Another program kept one core busy at the time.

| Single thread | Times as fast as Shapely |
| --- | --- |
| One pair of polygons, 6 to 30,000 points | 5.9 to 8.6 |
| One prepared polygon, many cells | 6.6 to 150 |
| One prepared polygon, many points | 6.2 to 16.2 |
| Clip, against `intersection` | 19.4 to 512 |
| Clip, against `clip_by_rect` | 5.8 to 123 |
| Validity | 3.9 to 30.8 |
| Bounds and area | 2.3 to 3.0 |
| Box tree, build and query | 5.8 to 7.4 |
| Index and first query, batches | 2.8 to 6.1 |
| Index and first query, one polygon of 10,000 points or more | 1.3 to 6.2 |
| Index and first query, one polygon of 100 points | 0.2, so slower |

The last row is a `Collection` for a single small polygon: 13 to 21 µs against 3 µs, nearly all of it NumPy and ctypes. A
call with arrays costs about 7 µs before it does any work. So pass batches, or for a single pair use `relate_one`: about 3 µs
at 100 points, level with preparing and asking in Shapely. A plain `shapely.intersects` of one such pair takes 0.9 µs and is
quicker than anything that goes through ctypes.

Without Python, one pair of polygons in one call (`c/bench_one_pair.c`, GEOS 3.14.1, their boxes meet):

| Points | Blood | GEOS, prepared | GEOS, plain |
| --- | --- | --- | --- |
| 6 and 6 | 0.11 to 0.14 µs | 0.2 to 1.6 µs | 0.4 to 1.3 µs |
| 100 and 4 to 100 | 0.3 to 0.6 µs | 0.6 to 4.6 µs | 0.5 to 3.3 µs |
| 1,000 and 4 to 100 | 1.5 to 1.9 µs | 4.4 to 10.9 µs | 1.8 to 10.3 µs |
| 10,000 and 4 to 100 | 17 µs | 39 to 74 µs | 14 to 77 µs |

GEOS is ahead in two places: a plain question at 10,000 points where the first crossing is found early, by a fifth, and
polygons whose boxes do not meet, because it has kept their bounds and `geometry_relate_shells` has to find them.

On four threads, both libraries threaded, it is 5 to 10 times as fast as Shapely.

## Not here

`make_valid`, general overlay, buffers, lines, geodesics, and reading or writing formats. Clipping is to rectangles only.
The index of a large geometry is built again inside a call that needs it, unless the caller built it first and passes it in.

The methods are published ones: Shewchuk's idea of a filter before an exact predicate, with a wide integer sum as the exact
part; Knuth's two-sum; Cohen and Sutherland's outcodes; a tree packed in the order of a Hilbert curve.

## Licence

[0BSD](LICENSE).
