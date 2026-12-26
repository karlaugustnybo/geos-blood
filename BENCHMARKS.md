# Benchmarks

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

## Where it is slower

- **A `Collection` for one small polygon.** Nearly all of the time is NumPy and ctypes: a `relate` call costs about 6 µs before
  it does any work. Pass batches, or use `relate_one` for a single pair.
- **A plain `shapely.intersects` of one pair from Python.** At 100 points it takes 0.9 µs and `relate_one` about 3 µs. Anything
  that goes through ctypes loses here. The tables compare `relate_one` with preparing and asking.
- **From C, a pair whose boxes do not meet.** GEOS has kept their bounds, and `geometry_relate_shells` has to find them. This
  case is not in the tables.
- **From C, a plain question at 10,000 points where the first crossing is found early** ("on the edge").

## Many pairs of polygons, nothing prepared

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

## One prepared polygon against many cells or points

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

## Clipping to rectangles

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

## From a polygon to the first answer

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

## Validity, bounds and area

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

## Box tree, 100,000 boxes

| Case | Items | Blood | Shapely | Speedup |
| --- | ---: | ---: | ---: | ---: |
| box tree build | 100,000 | 19 ns | 141 ns | 7.5x |
| box tree query | 20,000 | 121 ns | 726 ns | 6.0x |

## Four threads, both libraries threaded

| Case | Items | Blood | Shapely | Speedup | Blood against its own single thread |
| --- | ---: | ---: | ---: | ---: | ---: |
| prepared intersects, 400 islands, large cells | 200,000 | 84 ns | 874 ns | 10.4x | 2.7x |
| prepared points inside, 400 islands | 1,000,000 | 11 ns | 136 ns | 12.2x | 2.2x |
| pairs intersects, 3,000 points | 400 | 3.2 µs | 12.9 µs | 4.1x | 1.6x |
| validity, 10,000 points | 64 | 33.8 µs | 175 µs | 5.2x | 2.3x |

## One pair in one call from C, no Python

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
