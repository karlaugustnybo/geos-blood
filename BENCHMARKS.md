# Benchmarks

## Shapely on this library, against Shapely on GEOS

The same Shapely 2.2.0 called in the same way, once over this library and once over GEOS 3.14.1 as installed from PyPI. So
the times include what Shapely itself costs, which is the same for both. Measured on 26 December 2026 on an Apple M1 with
8 GB, one thread, the best of several runs. `bench/time_shapely.py` makes the input and takes the times.

| Average speedup | Cases | Geometric mean | Median | Lowest | Highest |
| --- | ---: | ---: | ---: | ---: | ---: |
| **All** | 102 | 4.2x | 3.2x | 1.01x | 1671x |
| Overlay | 14 | 4.2x | 4.6x | 1.38x | 14.2x |
| Union of many | 6 | 5.4x | 5.4x | 1.76x | 27x |
| Predicates | 17 | 6.1x | 3.4x | 1.34x | 1671x |
| Distance | 9 | 10.5x | 13.0x | 1.17x | 1636x |
| Buffer | 9 | 2.7x | 2.5x | 1.42x | 4.8x |
| Index | 8 | 2.2x | 2.1x | 1.04x | 5.5x |
| Shape | 22 | 3.1x | 2.9x | 1.01x | 13.6x |
| Lines | 8 | 4.0x | 2.8x | 1.12x | 70x |
| Reading and writing | 9 | 4.6x | 3.4x | 2.5x | 27x |

### Overlay

| Task | GEOS | geos-blood | Speedup |
| --- | ---: | ---: | ---: |
| intersection, 1,000 small pairs | 11.7 ms | 2.4 ms | 4.8x |
| intersection, 1,000 pairs of squares | 209 µs | 107 µs | 1.95x |
| union, 1,000 small pairs | 11.8 ms | 2.4 ms | 4.8x |
| difference, 1,000 small pairs | 12.3 ms | 2.5 ms | 4.9x |
| intersection, 1,000 points each | 275 µs | 26.9 µs | 10.2x |
| symmetric difference, 1,000 points each | 274 µs | 30.9 µs | 8.9x |
| intersection, 50,000 points each | 16.4 ms | 1.2 ms | 14.2x |
| union, 50,000 points each | 15.8 ms | 1.2 ms | 13.3x |
| large polygon cut by 1,000 squares | 375 µs | 205 µs | 1.83x |
| line cut by polygon | 709 µs | 514 µs | 1.38x |
| line over line, 1,000 points each | 1.9 ms | 879 µs | 2.1x |
| intersection on a grid | 973 µs | 348 µs | 2.8x |
| clip by box, 1,000 small | 406 µs | 221 µs | 1.84x |
| clip by box, 50,000 points | 376 µs | 86.4 µs | 4.4x |

### Union of many

| Task | GEOS | geos-blood | Speedup |
| --- | ---: | ---: | ---: |
| 400 discs | 9.6 ms | 2.9 ms | 3.3x |
| 1,000 small polygons | 49.1 ms | 1.8 ms | 27x |
| 1,600 grid cells | 19.3 ms | 3.5 ms | 5.5x |
| 2,000 parcels | 34.1 ms | 6.2 ms | 5.5x |
| 2,000 parcels, as coverage | 1.2 ms | 660 µs | 1.76x |
| 80 crossing streets | 3.0 ms | 576 µs | 5.3x |

### Predicates

| Task | GEOS | geos-blood | Speedup |
| --- | ---: | ---: | ---: |
| intersects, 1,000 small pairs | 414 µs | 123 µs | 3.4x |
| intersects, 1,000 far pairs | 15.3 µs | 11.4 µs | 1.34x |
| contains, 1,000 points in a polygon of 1,000 | 2.5 ms | 41.0 µs | 61x |
| contains, same, prepared | 82.0 µs | 40.2 µs | 2.0x |
| contains, 1,000 points in a polygon of 50,000, prepared | 145 µs | 48.6 µs | 3.0x |
| contains_xy, 1,000 points, prepared | 130 µs | 53.2 µs | 2.5x |
| touches, 1,000 small pairs | 407 µs | 256 µs | 1.59x |
| overlaps, 1,000 small pairs | 3.6 ms | 440 µs | 8.1x |
| crosses, 1,000 line pairs | 232 µs | 40.7 µs | 5.7x |
| within, 1,000 small in a large, prepared | 16.1 µs | 11.7 µs | 1.38x |
| relate, 1,000 small pairs | 4.8 ms | 743 µs | 6.5x |
| relate, 1,000 points each | 34.1 µs | 5.4 µs | 6.4x |
| equals, 50,000 points | 34.8 ms | 20.8 µs | 1671x |
| is_valid, 1,000 small | 815 µs | 270 µs | 3.0x |
| is_valid, 50,000 points | 3.1 ms | 436 µs | 7.2x |
| is_simple, 1,000 lines | 1.0 ms | 467 µs | 2.2x |
| is_simple, 20,000 points | 2.6 ms | 180 µs | 14.5x |

### Distance

| Task | GEOS | geos-blood | Speedup |
| --- | ---: | ---: | ---: |
| 1,000 small pairs | 790 µs | 588 µs | 1.34x |
| 1,000 point pairs | 20.0 µs | 16.7 µs | 1.20x |
| 1,000 points to a polygon of 1,000 | 4.4 ms | 333 µs | 13.1x |
| same, prepared | 4.3 ms | 333 µs | 13.0x |
| 50,000 points to 50,000 | 874 ms | 534 µs | 1636x |
| Hausdorff, 1,000 points each | 11.6 ms | 311 µs | 37x |
| Fréchet, 1,000 points each | 203 ms | 3.7 ms | 55x |
| dwithin, 1,000 small pairs | 21.2 µs | 18.2 µs | 1.17x |
| shortest line, 1,000 small pairs | 922 µs | 658 µs | 1.40x |

### Buffer

| Task | GEOS | geos-blood | Speedup |
| --- | ---: | ---: | ---: |
| 1,000 points | 4.0 ms | 1.7 ms | 2.3x |
| 1,000 small polygons | 7.2 ms | 3.0 ms | 2.4x |
| 1,000 short lines | 28.1 ms | 8.6 ms | 3.3x |
| polygon of 1,000 points | 2.2 ms | 459 µs | 4.8x |
| polygon of 50,000 points | 107 ms | 42.1 ms | 2.5x |
| polygon of 50,000 points, inward | 117 ms | 45.3 ms | 2.6x |
| line of 1,000 points | 23.0 ms | 6.5 ms | 3.5x |
| offset curve, 1,000 short lines | 39.4 ms | 16.5 ms | 2.4x |
| offset curve, 20,000 points | 65.5 ms | 46.2 ms | 1.42x |

### Index

| Task | GEOS | geos-blood | Speedup |
| --- | ---: | ---: | ---: |
| build, 1,000 polygons | 35.5 µs | 34.2 µs | 1.04x |
| boxes, 1,000 queries | 199 µs | 150 µs | 1.33x |
| intersects, 1,000 queries | 2.5 ms | 555 µs | 4.5x |
| intersects, 1,000 line queries | 3.3 ms | 1.4 ms | 2.4x |
| contains, polygons with points | 226 µs | 138 µs | 1.64x |
| nearest, 1,000 queries | 15.0 ms | 2.7 ms | 5.5x |
| nearest point, 1,000 queries | 668 µs | 369 µs | 1.81x |
| within distance, 1,000 queries | 1.4 ms | 549 µs | 2.5x |

### Shape

| Task | GEOS | geos-blood | Speedup |
| --- | ---: | ---: | ---: |
| area, 1,000 small | 10.9 µs | 10.8 µs | 1.01x |
| length, 1,000 small | 11.7 µs | 10.7 µs | 1.10x |
| centroid, 1,000 small | 265 µs | 171 µs | 1.55x |
| centroid, 50,000 points | 352 µs | 47.8 µs | 7.4x |
| bounds, 1,000 small | 11.0 µs | 8.2 µs | 1.34x |
| convex hull, 1,000 small | 1.3 ms | 466 µs | 2.9x |
| convex hull, 20,000 points | 854 µs | 410 µs | 2.1x |
| concave hull, 20,000 points | 28.3 ms | 8.9 ms | 3.2x |
| smallest rectangle, 1,000 small | 2.5 ms | 578 µs | 4.4x |
| smallest circle, 1,000 small | 5.9 ms | 834 µs | 7.0x |
| largest circle inside, 1,000 points | 130 µs | 28.8 µs | 4.5x |
| point on surface, 1,000 small | 218 µs | 103 µs | 2.1x |
| Delaunay triangles, 20,000 points | 24.7 ms | 11.3 ms | 2.2x |
| Voronoi cells, 20,000 points | 33.6 ms | 11.7 ms | 2.9x |
| triangles in a polygon of 1,000 | 1.5 ms | 434 µs | 3.4x |
| simplify, 50,000 points | 20.1 ms | 1.5 ms | 13.6x |
| simplify, not keeping topology | 1.3 ms | 961 µs | 1.39x |
| simplify coverage, 2,000 parcels | 9.1 ms | 1.3 ms | 7.1x |
| make valid, star of 101 points | 3.3 s | 253 ms | 13.0x |
| make valid, 1,000 small | 1.0 ms | 368 µs | 2.7x |
| round to a grid, 1,000 points | 672 µs | 182 µs | 3.7x |
| normalize, 1,000 small | 306 µs | 220 µs | 1.39x |

### Lines

| Task | GEOS | geos-blood | Speedup |
| --- | ---: | ---: | ---: |
| node 80 crossing streets | 3.6 ms | 567 µs | 6.3x |
| polygonize the streets | 3.9 ms | 2.1 ms | 1.80x |
| merge the streets | 1.9 ms | 489 µs | 3.8x |
| point along, 1,000 lines | 192 µs | 159 µs | 1.21x |
| place along, 1,000 lines | 249 µs | 149 µs | 1.68x |
| snap, 1,000 small pairs | 1.9 ms | 1.7 ms | 1.12x |
| segmentize, 1,000 small | 3.2 ms | 306 µs | 10.4x |
| shared paths, 1,000 points | 393 ms | 5.6 ms | 70x |

### Reading and writing

| Task | GEOS | geos-blood | Speedup |
| --- | ---: | ---: | ---: |
| from WKB, 1,000 small | 287 µs | 116 µs | 2.5x |
| from WKB, 50,000 points | 393 µs | 14.4 µs | 27x |
| to WKB, 1,000 small | 649 µs | 56.3 µs | 11.5x |
| from WKT, 1,000 small | 1.8 ms | 514 µs | 3.4x |
| from WKT, 50,000 points | 4.8 ms | 1.9 ms | 2.6x |
| to WKT, 1,000 small | 2.0 ms | 526 µs | 3.7x |
| to WKT, 50,000 points | 5.7 ms | 1.3 ms | 4.2x |
| from GeoJSON, 50,000 points | 20.7 ms | 6.6 ms | 3.1x |
| to GeoJSON, 50,000 points | 11.3 ms | 4.4 ms | 2.6x |

## The batch interface, against Shapely

Every case, against Shapely 2.2.0 (GEOS 3.14.1) and its vectorised or prepared calls. Measured on 26 December 2026 on an
Apple M1 with 8 GB, in ordinary desktop use. Times are per item, the best of several runs in which the libraries took turns,
and their answers were compared. `python/bench.py` makes the fixtures. One thread unless it says otherwise.

| Average speedup | Cases | Geometric mean | Median | Lowest | Highest |
| --- | ---: | ---: | ---: | ---: | ---: |
| **All of the below, one thread, from Python** | 78 | **10x** | 8.1x | 0.1x | 436x |
| Many pairs of polygons | 10 | 7.2x | 7.6x | 5.9x | 8.5x |
| One prepared polygon | 28 | 15x | 14x | 6.0x | 149x |
| Clipping to rectangles | 18 | 36x | 29x | 5.8x | 436x |
| From a polygon to the first answer | 11 | 1.5x | 1.8x | 0.1x | 6.3x |
| Validity, bounds and area | 9 | 5.1x | 3.9x | 2.4x | 33x |
| Box tree | 2 | 6.7x | 6.7x | 6.0x | 7.4x |
| Four threads | 4 | 7.2x | 7.8x | 4.0x | 12x |
| From C, against the quicker of GEOS's two ways | 27 | 2.2x | 1.8x | 0.8x | 9.1x |

The averages are worked out from the rounded times in the tables, so an end of a range can differ a little from its row.

### Where it is slower

- **A `Collection` for one small polygon.** Nearly all of the time is NumPy and ctypes: a `relate` call costs about 6 µs before
  it does any work. Pass batches, or use `relate_one` for a single pair.
- **A plain `shapely.intersects` of one pair from Python.** At 100 points it takes 0.9 µs and `relate_one` about 3 µs. Anything
  that goes through ctypes loses here. The tables compare `relate_one` with preparing and asking.
- **From C, a pair whose boxes do not meet.** GEOS has kept their bounds, and `geometry_relate_shells` has to find them. This
  case is not in the tables.
- **From C, a plain question at 10,000 points where the first crossing is found early** ("on the edge").

### Many pairs of polygons, nothing prepared

| Question | Items | Blood | Shapely | Speedup |
| --- | ---: | ---: | ---: | ---: |
| intersects, 6 points | 20,000 | 141 ns | 1.2 µs | 8.5x |
| covers, 6 points | 20,000 | 112 ns | 723 ns | 6.5x |
| intersects, 30 points | 10,000 | 242 ns | 1.7 µs | 6.9x |
| covers, 30 points | 10,000 | 206 ns | 1.6 µs | 7.6x |
| intersects, 300 points | 2,000 | 881 ns | 5.6 µs | 6.4x |
| covers, 300 points | 2,000 | 845 ns | 6.6 µs | 7.9x |
| intersects, 3,000 points | 200 | 5.2 µs | 38.4 µs | 7.3x |
| covers, 3,000 points | 200 | 5.3 µs | 41.3 µs | 7.8x |
| intersects, 30,000 points | 20 | 47.9 µs | 281 µs | 5.9x |
| covers, 30,000 points | 20 | 49.2 µs | 387 µs | 7.9x |

### One prepared polygon against many cells or points

| Question | Items | Blood | Shapely | Speedup |
| --- | ---: | ---: | ---: | ---: |
| intersects, coast of 100, small cells | 20,000 | 24 ns | 160 ns | 6.8x |
| covers, coast of 100, small cells | 20,000 | 28 ns | 300 ns | 10.9x |
| contains, coast of 100, small cells | 20,000 | 28 ns | 312 ns | 11.1x |
| intersects, coast of 100, large cells | 20,000 | 46 ns | 314 ns | 6.8x |
| covers, coast of 100, large cells | 20,000 | 49 ns | 340 ns | 6.9x |
| contains, coast of 100, large cells | 20,000 | 49 ns | 345 ns | 7.1x |
| points inside, coast of 100 | 100,000 | 10 ns | 60 ns | 5.7x |
| intersects, coast of 10,000, small cells | 20,000 | 31 ns | 407 ns | 13.2x |
| covers, coast of 10,000, small cells | 20,000 | 31 ns | 529 ns | 16.8x |
| contains, coast of 10,000, small cells | 20,000 | 33 ns | 535 ns | 16.4x |
| intersects, coast of 10,000, large cells | 20,000 | 60 ns | 799 ns | 13.3x |
| covers, coast of 10,000, large cells | 20,000 | 67 ns | 1.3 µs | 19.1x |
| contains, coast of 10,000, large cells | 20,000 | 64 ns | 1.2 µs | 18.2x |
| points inside, coast of 10,000 | 100,000 | 10 ns | 148 ns | 14.4x |
| intersects, coast of 300,000, small cells | 20,000 | 50 ns | 595 ns | 11.8x |
| covers, coast of 300,000, small cells | 20,000 | 50 ns | 804 ns | 16.2x |
| contains, coast of 300,000, small cells | 20,000 | 50 ns | 852 ns | 17.0x |
| intersects, coast of 300,000, large cells | 20,000 | 82 ns | 5.6 µs | 68.1x |
| covers, coast of 300,000, large cells | 20,000 | 87 ns | 12.8 µs | 147.2x |
| contains, coast of 300,000, large cells | 20,000 | 84 ns | 12.5 µs | 149.5x |
| points inside, coast of 300,000 | 100,000 | 15 ns | 219 ns | 14.9x |
| intersects, 400 islands with lakes, small cells | 20,000 | 194 ns | 2.8 µs | 14.2x |
| covers, 400 islands with lakes, small cells | 20,000 | 183 ns | 1.3 µs | 7.0x |
| contains, 400 islands with lakes, small cells | 20,000 | 184 ns | 1.3 µs | 7.2x |
| intersects, 400 islands with lakes, large cells | 20,000 | 410 ns | 2.7 µs | 6.6x |
| covers, 400 islands with lakes, large cells | 20,000 | 82 ns | 2.4 µs | 28.8x |
| contains, 400 islands with lakes, large cells | 20,000 | 82 ns | 2.4 µs | 28.9x |
| points inside, 400 islands with lakes | 100,000 | 56 ns | 478 ns | 8.5x |

### Clipping to rectangles

| Against | Items | Blood | Shapely | Speedup |
| --- | ---: | ---: | ---: | ---: |
| intersection, coast of 100, small rectangles | 2,000 | 535 ns | 11.1 µs | 20.8x |
| clip_by_rect, coast of 100, small rectangles | 2,000 | 527 ns | 3.4 µs | 6.5x |
| intersection, coast of 100, large rectangles | 2,000 | 637 ns | 12.4 µs | 19.4x |
| clip_by_rect, coast of 100, large rectangles | 2,000 | 625 ns | 3.6 µs | 5.8x |
| intersection, coast of 10,000, small rectangles | 200 | 1.1 µs | 152 µs | 132.7x |
| clip_by_rect, coast of 10,000, small rectangles | 200 | 1.0 µs | 34.2 µs | 33.1x |
| intersection, coast of 10,000, large rectangles | 200 | 5.3 µs | 278 µs | 52.3x |
| clip_by_rect, coast of 10,000, large rectangles | 200 | 5.1 µs | 42.3 µs | 8.3x |
| intersection, coast of 300,000, small rectangles | 10 | 9.4 µs | 4.1 ms | 438.3x |
| clip_by_rect, coast of 300,000, small rectangles | 10 | 7.5 µs | 959 µs | 127.8x |
| intersection, coast of 300,000, large rectangles | 10 | 52.1 µs | 7.6 ms | 145.6x |
| clip_by_rect, coast of 300,000, large rectangles | 10 | 50.8 µs | 1.2 ms | 23.3x |
| intersection, 400 islands with lakes, small rectangles | 50 | 1.6 µs | 176 µs | 113.2x |
| clip_by_rect, 400 islands with lakes, small rectangles | 50 | 1.3 µs | 145 µs | 108.3x |
| intersection, 400 islands with lakes, large rectangles | 50 | 16.6 µs | 875 µs | 52.7x |
| clip_by_rect, 400 islands with lakes, large rectangles | 50 | 14.7 µs | 153 µs | 10.4x |
| intersection, many of 30 points, one each | 5,000 | 346 ns | 7.9 µs | 23.0x |
| clip_by_rect, many of 30 points, one each | 5,000 | 342 ns | 3.2 µs | 9.2x |

### From a polygon to the first answer

| Case | Items | Blood | Shapely | Speedup |
| --- | ---: | ---: | ---: | ---: |
| index and first query from arrays, 100 points | 1 | 12.6 µs | 2.9 µs | 0.2x |
| index and first query from Shapely, 100 points | 1 | 20.8 µs | 3.0 µs | 0.1x |
| one pair in one call from Shapely, 100 points | 1 | 2.8 µs | 2.8 µs | 1.0x |
| index and first query from arrays, 10,000 points | 1 | 19.5 µs | 47.3 µs | 2.4x |
| index and first query from Shapely, 10,000 points | 1 | 37.0 µs | 47.4 µs | 1.3x |
| one pair in one call from Shapely, 10,000 points | 1 | 28.0 µs | 47.2 µs | 1.7x |
| index and first query from arrays, 300,000 points | 1 | 221 µs | 1.4 ms | 6.1x |
| index and first query from Shapely, 300,000 points | 1 | 514 µs | 1.4 ms | 2.6x |
| one pair in one call from Shapely, 300,000 points | 1 | 770 µs | 1.4 ms | 1.8x |
| index and first query, batch of 5,000 with 100 points | 5,000 | 250 ns | 718 ns | 2.9x |
| index and first query, batch of 50 with 10,000 points | 50 | 7.4 µs | 45.3 µs | 6.2x |

### Validity, bounds and area

| Case | Items | Blood | Shapely | Speedup |
| --- | ---: | ---: | ---: | ---: |
| validity, 6 points | 20,000 | 20 ns | 651 ns | 32.0x |
| bounds and area, 6 points | 20,000 | 7 ns | 19 ns | 2.6x |
| validity, 100 points | 3,000 | 838 ns | 3.3 µs | 3.9x |
| bounds and area, 100 points | 3,000 | 40 ns | 94 ns | 2.4x |
| validity, 10,000 points | 30 | 77.6 µs | 592 µs | 7.6x |
| bounds and area, 10,000 points | 30 | 3.6 µs | 10.0 µs | 2.8x |
| validity, 300,000 points | 1 | 2.6 ms | 24.7 ms | 9.5x |
| bounds and area, 300,000 points | 1 | 105 µs | 298 µs | 2.8x |
| validity, 400 islands with lakes | 1 | 881 µs | 4.1 ms | 4.7x |

### Box tree, 100,000 boxes

| Case | Items | Blood | Shapely | Speedup |
| --- | ---: | ---: | ---: | ---: |
| box tree build | 100,000 | 19 ns | 141 ns | 7.5x |
| box tree query | 20,000 | 121 ns | 726 ns | 6.0x |

### Four threads, both libraries threaded

| Case | Items | Blood | Shapely | Speedup | Blood against its own single thread |
| --- | ---: | ---: | ---: | ---: | ---: |
| prepared intersects, 400 islands, large cells | 200,000 | 84 ns | 874 ns | 10.4x | 2.7x |
| prepared points inside, 400 islands | 1,000,000 | 11 ns | 136 ns | 12.2x | 2.2x |
| pairs intersects, 3,000 points | 400 | 3.2 µs | 12.9 µs | 4.1x | 1.6x |
| validity, 10,000 points | 64 | 33.8 µs | 175 µs | 5.2x | 2.3x |

### One pair in one call from C, no Python

`c/bench_one_pair.c`, against GEOS 3.14.1. "Prepared" makes and destroys GEOS's index around the question.

| Points | The second is | Blood | GEOS, prepared | GEOS, plain | Speedup over the quicker |
| --- | --- | ---: | ---: | ---: | ---: |
| 6 and 6 | inside | 88 ns | 187 ns | 345 ns | 2.1x |
| 6 and 6 | on the edge | 109 ns | 1.7 µs | 422 ns | 3.9x |
| 6 and 6 | only boxes meet | 143 ns | 1.1 µs | 1.3 µs | 7.6x |
| 50 and 6 | inside | 170 ns | 362 ns | 432 ns | 2.1x |
| 50 and 6 | on the edge | 207 ns | 2.3 µs | 508 ns | 2.5x |
| 50 and 6 | only boxes meet | 165 ns | 1.5 µs | 1.8 µs | 9.2x |
| 100 and 4 | inside | 307 ns | 572 ns | 538 ns | 1.8x |
| 100 and 4 | on the edge | 397 ns | 3.1 µs | 585 ns | 1.5x |
| 100 and 4 | only boxes meet | 350 ns | 2.1 µs | 2.2 µs | 6.0x |
| 100 and 30 | inside | 321 ns | 574 ns | 538 ns | 1.7x |
| 100 and 30 | on the edge | 436 ns | 3.5 µs | 635 ns | 1.5x |
| 100 and 30 | only boxes meet | 437 ns | 2.4 µs | 2.6 µs | 5.5x |
| 100 and 100 | inside | 500 ns | 574 ns | 543 ns | 1.1x |
| 100 and 100 | on the edge | 597 ns | 4.7 µs | 732 ns | 1.2x |
| 100 and 100 | only boxes meet | 570 ns | 3.2 µs | 3.4 µs | 5.6x |
| 1,000 and 4 | inside | 1.5 µs | 4.5 µs | 2.5 µs | 1.6x |
| 1,000 and 4 | on the edge | 1.6 µs | 10.1 µs | 1.8 µs | 1.1x |
| 1,000 and 4 | only boxes meet | 1.5 µs | 6.1 µs | 9.2 µs | 4.1x |
| 1,000 and 100 | inside | 1.7 µs | 4.4 µs | 2.5 µs | 1.4x |
| 1,000 and 100 | on the edge | 1.9 µs | 11.2 µs | 1.9 µs | 1.0x |
| 1,000 and 100 | only boxes meet | 1.8 µs | 7.3 µs | 10.4 µs | 4.2x |
| 10,000 and 4 | inside | 16.8 µs | 42.3 µs | 21.4 µs | 1.3x |
| 10,000 and 4 | on the edge | 17.2 µs | 73.9 µs | 13.7 µs | 0.8x |
| 10,000 and 4 | only boxes meet | 17.1 µs | 39.9 µs | 75.7 µs | 2.3x |
| 10,000 and 100 | inside | 17.3 µs | 42.1 µs | 21.3 µs | 1.2x |
| 10,000 and 100 | on the edge | 17.4 µs | 68.6 µs | 13.8 µs | 0.8x |
| 10,000 and 100 | only boxes meet | 17.3 µs | 41.2 µs | 77.0 µs | 2.4x |
