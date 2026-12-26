# Benchmarks

## Shapely on this library, against Shapely on GEOS

The same Shapely 2.2.0 called in the same way, once over this library and once over GEOS 3.14.1 as installed from PyPI. So
the times include what Shapely itself costs, which is the same for both. Measured on 26 December 2026 on an Apple M1 with
8 GB, one thread, the best of several runs. `bench/time_shapely.py` makes the input and takes the times.

| Average speedup | Cases | Geometric mean | Median | Lowest | Highest |
| --- | ---: | ---: | ---: | ---: | ---: |
| **All** | 102 | 4.3x | 3.4x | 0.99x | 1738x |
| Overlay | 14 | 4.3x | 4.7x | 1.39x | 15.1x |
| Union of many | 6 | 5.8x | 5.5x | 1.98x | 30x |
| Predicates | 17 | 6.6x | 3.8x | 1.45x | 1678x |
| Distance | 9 | 10.8x | 13.7x | 1.18x | 1738x |
| Buffer | 9 | 2.6x | 2.4x | 1.28x | 4.7x |
| Index | 8 | 2.4x | 2.1x | 1.30x | 5.7x |
| Shape | 22 | 3.1x | 2.9x | 0.99x | 16.7x |
| Lines | 8 | 4.2x | 2.9x | 1.18x | 76x |
| Reading and writing | 9 | 4.6x | 3.4x | 2.45x | 27x |

### Overlay

| Task | GEOS | geos-blood | Speedup |
| --- | ---: | ---: | ---: |
| intersection, 1,000 small pairs | 11.8 ms | 2.3 ms | 5.2x |
| intersection, 1,000 pairs of squares | 211 µs | 112 µs | 1.88x |
| union, 1,000 small pairs | 11.6 ms | 2.3 ms | 5.1x |
| difference, 1,000 small pairs | 12.1 ms | 2.4 ms | 5.1x |
| intersection, 1,000 points each | 274 µs | 26.8 µs | 10.2x |
| symmetric difference, 1,000 points each | 273 µs | 30.9 µs | 8.8x |
| intersection, 50,000 points each | 16.4 ms | 1.1 ms | 15.1x |
| union, 50,000 points each | 16.0 ms | 1.1 ms | 14.4x |
| large polygon cut by 1,000 squares | 379 µs | 209 µs | 1.81x |
| line cut by polygon | 710 µs | 510 µs | 1.39x |
| line over line, 1,000 points each | 1.9 ms | 874 µs | 2.2x |
| intersection on a grid | 976 µs | 348 µs | 2.8x |
| clip by box, 1,000 small | 414 µs | 209 µs | 1.98x |
| clip by box, 50,000 points | 383 µs | 89.3 µs | 4.3x |

### Union of many

| Task | GEOS | geos-blood | Speedup |
| --- | ---: | ---: | ---: |
| 400 discs | 9.7 ms | 2.8 ms | 3.5x |
| 1,000 small polygons | 49.9 ms | 1.7 ms | 30x |
| 1,600 grid cells | 19.6 ms | 3.4 ms | 5.8x |
| 2,000 parcels | 34.7 ms | 6.0 ms | 5.7x |
| 2,000 parcels, as coverage | 1.2 ms | 594 µs | 1.98x |
| 80 crossing streets | 3.1 ms | 579 µs | 5.4x |

### Predicates

| Task | GEOS | geos-blood | Speedup |
| --- | ---: | ---: | ---: |
| intersects, 1,000 small pairs | 421 µs | 110 µs | 3.8x |
| intersects, 1,000 far pairs | 15.2 µs | 10.3 µs | 1.48x |
| contains, 1,000 points in a polygon of 1,000 | 2.6 ms | 40.3 µs | 63x |
| contains, same, prepared | 82.5 µs | 39.9 µs | 2.1x |
| contains, 1,000 points in a polygon of 50,000, prepared | 146 µs | 48.1 µs | 3.0x |
| contains_xy, 1,000 points, prepared | 133 µs | 52.2 µs | 2.5x |
| touches, 1,000 small pairs | 415 µs | 216 µs | 1.92x |
| overlaps, 1,000 small pairs | 3.5 ms | 399 µs | 8.9x |
| crosses, 1,000 line pairs | 237 µs | 36.5 µs | 6.5x |
| within, 1,000 small in a large, prepared | 16.1 µs | 11.1 µs | 1.45x |
| relate, 1,000 small pairs | 4.8 ms | 689 µs | 7.0x |
| relate, 1,000 points each | 34.8 µs | 4.9 µs | 7.1x |
| equals, 50,000 points | 35.4 ms | 21.1 µs | 1678x |
| is_valid, 1,000 small | 828 µs | 245 µs | 3.4x |
| is_valid, 50,000 points | 3.2 ms | 379 µs | 8.4x |
| is_simple, 1,000 lines | 1.0 ms | 401 µs | 2.6x |
| is_simple, 20,000 points | 2.6 ms | 172 µs | 15.4x |

### Distance

| Task | GEOS | geos-blood | Speedup |
| --- | ---: | ---: | ---: |
| 1,000 small pairs | 802 µs | 563 µs | 1.42x |
| 1,000 point pairs | 20.4 µs | 16.3 µs | 1.25x |
| 1,000 points to a polygon of 1,000 | 4.4 ms | 317 µs | 13.7x |
| same, prepared | 4.3 ms | 317 µs | 13.7x |
| 50,000 points to 50,000 | 873 ms | 502 µs | 1738x |
| Hausdorff, 1,000 points each | 11.5 ms | 301 µs | 38x |
| Fréchet, 1,000 points each | 203 ms | 3.8 ms | 54x |
| dwithin, 1,000 small pairs | 21.6 µs | 18.2 µs | 1.18x |
| shortest line, 1,000 small pairs | 938 µs | 638 µs | 1.47x |

### Buffer

| Task | GEOS | geos-blood | Speedup |
| --- | ---: | ---: | ---: |
| 1,000 points | 4.0 ms | 1.7 ms | 2.4x |
| 1,000 small polygons | 7.2 ms | 3.0 ms | 2.4x |
| 1,000 short lines | 28.6 ms | 8.5 ms | 3.4x |
| polygon of 1,000 points | 2.2 ms | 477 µs | 4.7x |
| polygon of 50,000 points | 107 ms | 49.4 ms | 2.2x |
| polygon of 50,000 points, inward | 117 ms | 52.4 ms | 2.2x |
| line of 1,000 points | 23.3 ms | 6.8 ms | 3.4x |
| offset curve, 1,000 short lines | 39.9 ms | 15.9 ms | 2.5x |
| offset curve, 20,000 points | 66.6 ms | 52.2 ms | 1.28x |

### Index

| Task | GEOS | geos-blood | Speedup |
| --- | ---: | ---: | ---: |
| build, 1,000 polygons | 35.5 µs | 27.2 µs | 1.30x |
| boxes, 1,000 queries | 200 µs | 146 µs | 1.37x |
| intersects, 1,000 queries | 2.5 ms | 536 µs | 4.7x |
| intersects, 1,000 line queries | 3.4 ms | 1.3 ms | 2.6x |
| contains, polygons with points | 231 µs | 140 µs | 1.64x |
| nearest, 1,000 queries | 15.2 ms | 2.7 ms | 5.7x |
| nearest point, 1,000 queries | 665 µs | 364 µs | 1.83x |
| within distance, 1,000 queries | 1.4 ms | 556 µs | 2.5x |

### Shape

| Task | GEOS | geos-blood | Speedup |
| --- | ---: | ---: | ---: |
| area, 1,000 small | 10.9 µs | 11.0 µs | 0.99x |
| length, 1,000 small | 11.8 µs | 11.3 µs | 1.04x |
| centroid, 1,000 small | 265 µs | 159 µs | 1.67x |
| centroid, 50,000 points | 359 µs | 48.7 µs | 7.4x |
| bounds, 1,000 small | 11.0 µs | 8.1 µs | 1.35x |
| convex hull, 1,000 small | 1.4 ms | 467 µs | 2.9x |
| convex hull, 20,000 points | 853 µs | 421 µs | 2.0x |
| concave hull, 20,000 points | 28.3 ms | 9.5 ms | 3.0x |
| smallest rectangle, 1,000 small | 2.5 ms | 573 µs | 4.4x |
| smallest circle, 1,000 small | 5.8 ms | 817 µs | 7.1x |
| largest circle inside, 1,000 points | 135 µs | 27.3 µs | 5.0x |
| point on surface, 1,000 small | 218 µs | 108 µs | 2.0x |
| Delaunay triangles, 20,000 points | 24.6 ms | 11.7 ms | 2.1x |
| Voronoi cells, 20,000 points | 33.6 ms | 12.2 ms | 2.8x |
| triangles in a polygon of 1,000 | 1.5 ms | 443 µs | 3.4x |
| simplify, 50,000 points | 20.5 ms | 1.2 ms | 16.7x |
| simplify, not keeping topology | 1.4 ms | 977 µs | 1.39x |
| simplify coverage, 2,000 parcels | 9.3 ms | 1.2 ms | 7.7x |
| make valid, star of 101 points | 3.3 s | 239 ms | 13.8x |
| make valid, 1,000 small | 1.0 ms | 352 µs | 2.8x |
| round to a grid, 1,000 points | 668 µs | 182 µs | 3.7x |
| normalize, 1,000 small | 311 µs | 213 µs | 1.46x |

### Lines

| Task | GEOS | geos-blood | Speedup |
| --- | ---: | ---: | ---: |
| node 80 crossing streets | 3.6 ms | 569 µs | 6.4x |
| polygonize the streets | 3.9 ms | 2.0 ms | 1.93x |
| merge the streets | 1.9 ms | 478 µs | 3.9x |
| point along, 1,000 lines | 193 µs | 156 µs | 1.24x |
| place along, 1,000 lines | 246 µs | 146 µs | 1.68x |
| snap, 1,000 small pairs | 1.9 ms | 1.6 ms | 1.18x |
| segmentize, 1,000 small | 3.2 ms | 307 µs | 10.3x |
| shared paths, 1,000 points | 394 ms | 5.2 ms | 76x |

### Reading and writing

| Task | GEOS | geos-blood | Speedup |
| --- | ---: | ---: | ---: |
| from WKB, 1,000 small | 287 µs | 117 µs | 2.4x |
| from WKB, 50,000 points | 393 µs | 14.3 µs | 27x |
| to WKB, 1,000 small | 651 µs | 56.2 µs | 11.6x |
| from WKT, 1,000 small | 1.8 ms | 515 µs | 3.4x |
| from WKT, 50,000 points | 4.8 ms | 1.9 ms | 2.6x |
| to WKT, 1,000 small | 2.0 ms | 523 µs | 3.7x |
| to WKT, 50,000 points | 5.7 ms | 1.3 ms | 4.2x |
| from GeoJSON, 50,000 points | 20.7 ms | 6.2 ms | 3.4x |
| to GeoJSON, 50,000 points | 11.4 ms | 4.4 ms | 2.6x |

## The batch interface, against Shapely

Every case, against Shapely 2.2.0 (GEOS 3.14.1) and its vectorised or prepared calls. Measured on 26 December 2026 on an
Apple M1 with 8 GB, in ordinary desktop use. Times are per item, the best of several runs in which the libraries took turns,
and their answers were compared. `python/bench.py` makes the fixtures. One thread unless it says otherwise.

| Average speedup | Cases | Geometric mean | Median | Lowest | Highest |
| --- | ---: | ---: | ---: | ---: | ---: |
| **All of the below, one thread, from Python** | 78 | **11x** | 8.3x | 0.1x | 498x |
| Many pairs of polygons | 10 | 7.2x | 7.3x | 5.8x | 8.6x |
| One prepared polygon | 28 | 16x | 14x | 6.2x | 146x |
| Clipping to rectangles | 18 | 37x | 29x | 5.9x | 498x |
| From a polygon to the first answer | 11 | 1.5x | 1.8x | 0.1x | 6.0x |
| Validity, bounds and area | 9 | 5.0x | 4.0x | 2.3x | 28x |
| Box tree | 2 | 6.6x | 6.7x | 6.0x | 7.3x |
| Four threads | 4 | 7.8x | 8.4x | 4.4x | 12x |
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
| intersects, 6 points | 20,000 | 130 ns | 1.1 µs | 8.6x |
| covers, 6 points | 20,000 | 103 ns | 676 ns | 6.6x |
| intersects, 30 points | 10,000 | 223 ns | 1.5 µs | 6.9x |
| covers, 30 points | 10,000 | 192 ns | 1.4 µs | 7.5x |
| intersects, 300 points | 2,000 | 815 ns | 5.1 µs | 6.3x |
| covers, 300 points | 2,000 | 790 ns | 5.7 µs | 7.2x |
| intersects, 3,000 points | 200 | 4.9 µs | 36.3 µs | 7.4x |
| covers, 3,000 points | 200 | 4.8 µs | 38.7 µs | 8.0x |
| intersects, 30,000 points | 20 | 44.9 µs | 263 µs | 5.8x |
| covers, 30,000 points | 20 | 44.4 µs | 357 µs | 8.0x |

### One prepared polygon against many cells or points

| Question | Items | Blood | Shapely | Speedup |
| --- | ---: | ---: | ---: | ---: |
| intersects, coast of 100, small cells | 20,000 | 20 ns | 153 ns | 7.7x |
| covers, coast of 100, small cells | 20,000 | 21 ns | 278 ns | 13.2x |
| contains, coast of 100, small cells | 20,000 | 21 ns | 278 ns | 13.2x |
| intersects, coast of 100, large cells | 20,000 | 40 ns | 287 ns | 7.2x |
| covers, coast of 100, large cells | 20,000 | 43 ns | 309 ns | 7.2x |
| contains, coast of 100, large cells | 20,000 | 43 ns | 308 ns | 7.2x |
| points inside, coast of 100 | 100,000 | 9 ns | 56 ns | 6.2x |
| intersects, coast of 10,000, small cells | 20,000 | 24 ns | 380 ns | 15.8x |
| covers, coast of 10,000, small cells | 20,000 | 25 ns | 494 ns | 19.8x |
| contains, coast of 10,000, small cells | 20,000 | 25 ns | 494 ns | 19.8x |
| intersects, coast of 10,000, large cells | 20,000 | 55 ns | 697 ns | 12.7x |
| covers, coast of 10,000, large cells | 20,000 | 61 ns | 1.1 µs | 18.5x |
| contains, coast of 10,000, large cells | 20,000 | 61 ns | 1.1 µs | 18.5x |
| points inside, coast of 10,000 | 100,000 | 9 ns | 138 ns | 15.3x |
| intersects, coast of 300,000, small cells | 20,000 | 45 ns | 509 ns | 11.3x |
| covers, coast of 300,000, small cells | 20,000 | 46 ns | 740 ns | 16.1x |
| contains, coast of 300,000, small cells | 20,000 | 46 ns | 740 ns | 16.1x |
| intersects, coast of 300,000, large cells | 20,000 | 80 ns | 5.2 µs | 64.5x |
| covers, coast of 300,000, large cells | 20,000 | 82 ns | 12.0 µs | 146.1x |
| contains, coast of 300,000, large cells | 20,000 | 82 ns | 12.0 µs | 146.1x |
| points inside, coast of 300,000 | 100,000 | 15 ns | 216 ns | 14.4x |
| intersects, 400 islands with lakes, small cells | 20,000 | 190 ns | 2.7 µs | 14.1x |
| covers, 400 islands with lakes, small cells | 20,000 | 178 ns | 1.2 µs | 7.0x |
| contains, 400 islands with lakes, small cells | 20,000 | 178 ns | 1.2 µs | 7.0x |
| intersects, 400 islands with lakes, large cells | 20,000 | 410 ns | 2.7 µs | 6.5x |
| covers, 400 islands with lakes, large cells | 20,000 | 82 ns | 2.3 µs | 28.6x |
| contains, 400 islands with lakes, large cells | 20,000 | 82 ns | 2.3 µs | 28.6x |
| points inside, 400 islands with lakes | 100,000 | 55 ns | 476 ns | 8.7x |

### Clipping to rectangles

| Against | Items | Blood | Shapely | Speedup |
| --- | ---: | ---: | ---: | ---: |
| intersection, coast of 100, small rectangles | 2,000 | 517 ns | 11.1 µs | 21.4x |
| clip_by_rect, coast of 100, small rectangles | 2,000 | 507 ns | 3.4 µs | 6.7x |
| intersection, coast of 100, large rectangles | 2,000 | 608 ns | 12.3 µs | 20.3x |
| clip_by_rect, coast of 100, large rectangles | 2,000 | 608 ns | 3.6 µs | 5.9x |
| intersection, coast of 10,000, small rectangles | 200 | 1.1 µs | 152 µs | 137.2x |
| clip_by_rect, coast of 10,000, small rectangles | 200 | 988 ns | 34.1 µs | 34.5x |
| intersection, coast of 10,000, large rectangles | 200 | 5.3 µs | 278 µs | 52.6x |
| clip_by_rect, coast of 10,000, large rectangles | 200 | 5.0 µs | 42.2 µs | 8.5x |
| intersection, coast of 300,000, small rectangles | 10 | 8.3 µs | 4.1 ms | 498.3x |
| clip_by_rect, coast of 300,000, small rectangles | 10 | 6.1 µs | 951 µs | 155.8x |
| intersection, coast of 300,000, large rectangles | 10 | 51.7 µs | 7.6 ms | 146.2x |
| clip_by_rect, coast of 300,000, large rectangles | 10 | 50.9 µs | 1.2 ms | 23.2x |
| intersection, 400 islands with lakes, small rectangles | 50 | 1.5 µs | 176 µs | 116.4x |
| clip_by_rect, 400 islands with lakes, small rectangles | 50 | 1.3 µs | 145 µs | 111.6x |
| intersection, 400 islands with lakes, large rectangles | 50 | 15.8 µs | 872 µs | 55.2x |
| clip_by_rect, 400 islands with lakes, large rectangles | 50 | 14.5 µs | 153 µs | 10.6x |
| intersection, many of 30 points, one each | 5,000 | 343 ns | 7.8 µs | 22.9x |
| clip_by_rect, many of 30 points, one each | 5,000 | 338 ns | 3.1 µs | 9.3x |

### From a polygon to the first answer

| Case | Items | Blood | Shapely | Speedup |
| --- | ---: | ---: | ---: | ---: |
| index and first query from arrays, 100 points | 1 | 12.6 µs | 2.9 µs | 0.2x |
| index and first query from Shapely, 100 points | 1 | 20.7 µs | 3.1 µs | 0.1x |
| one pair in one call from Shapely, 100 points | 1 | 2.8 µs | 2.8 µs | 1.0x |
| index and first query from arrays, 10,000 points | 1 | 19.9 µs | 47.2 µs | 2.4x |
| index and first query from Shapely, 10,000 points | 1 | 37.0 µs | 47.5 µs | 1.3x |
| one pair in one call from Shapely, 10,000 points | 1 | 28.2 µs | 47.3 µs | 1.7x |
| index and first query from arrays, 300,000 points | 1 | 225 µs | 1.3 ms | 6.0x |
| index and first query from Shapely, 300,000 points | 1 | 511 µs | 1.3 ms | 2.6x |
| one pair in one call from Shapely, 300,000 points | 1 | 767 µs | 1.3 ms | 1.8x |
| index and first query, batch of 5,000 with 100 points | 5,000 | 249 ns | 706 ns | 2.8x |
| index and first query, batch of 50 with 10,000 points | 50 | 7.7 µs | 45.3 µs | 5.9x |

### Validity, bounds and area

| Case | Items | Blood | Shapely | Speedup |
| --- | ---: | ---: | ---: | ---: |
| validity, 6 points | 20,000 | 23 ns | 633 ns | 27.5x |
| bounds and area, 6 points | 20,000 | 8 ns | 19 ns | 2.4x |
| validity, 100 points | 3,000 | 814 ns | 3.2 µs | 4.0x |
| bounds and area, 100 points | 3,000 | 39 ns | 88 ns | 2.3x |
| validity, 10,000 points | 30 | 74.5 µs | 591 µs | 7.9x |
| bounds and area, 10,000 points | 30 | 3.3 µs | 9.9 µs | 3.0x |
| validity, 300,000 points | 1 | 2.5 ms | 24.6 ms | 9.9x |
| bounds and area, 300,000 points | 1 | 101 µs | 295 µs | 2.9x |
| validity, 400 islands with lakes | 1 | 853 µs | 4.1 ms | 4.8x |

### Box tree, 100,000 boxes

| Case | Items | Blood | Shapely | Speedup |
| --- | ---: | ---: | ---: | ---: |
| box tree build | 100,000 | 19 ns | 139 ns | 7.3x |
| box tree query | 20,000 | 118 ns | 713 ns | 6.0x |

### Four threads, both libraries threaded

| Case | Items | Blood | Shapely | Speedup | Blood against its own single thread |
| --- | ---: | ---: | ---: | ---: | ---: |
| prepared intersects, 400 islands, large cells | 200,000 | 84 ns | 866 ns | 10.3x | 2.7x |
| prepared points inside, 400 islands | 1,000,000 | 11 ns | 135 ns | 12.3x | 2.3x |
| pairs intersects, 3,000 points | 400 | 2.6 µs | 11.2 µs | 4.4x | 1.9x |
| validity, 10,000 points | 64 | 24.2 µs | 158 µs | 6.5x | 3.1x |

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
