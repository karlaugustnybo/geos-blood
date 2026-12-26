#!/bin/sh
# Test the library through Shapely: first Shapely's own tests on it, then the same questions to it and to GEOS.
# Needs uv, and what build.sh and shapely_wheel.sh made.
set -eu
cd "$(dirname "$0")/.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
for side in ours theirs; do uv venv -q --python "${PYTHON:-3.13}" "$work/$side"; done
uv pip install -q --python "$work/ours/bin/python" bin/shapely-2.2.0-*.whl numpy==2.5.5 pytest==9.0.2
uv pip install -q --python "$work/theirs/bin/python" shapely==2.2.0 numpy==2.5.5

# Left out on purpose: five tests that Voronoi cells fail to be made with a tolerance, which they do not here, and two of
# the order of items that are equally near.
known="test_from_polygon_with_enough_tolerance or test_from_polygon_without_enough_tolerance"
known="$known or test_from_polygon_without_floating_point_coordinates or test_from_multipoint_without_floating_point_coordinates"
known="$known or test_from_multipoint_with_tolerace_without_floating_point_coordinates"
known="$known or (test_query_nearest_points and (geometry25 or geometry26))"
"$work/ours/bin/python" -m pytest -q -p no:cacheprovider --pyargs shapely.tests -k "not ($known)"

"$work/theirs/bin/python" tests/answers.py ask "$work/theirs.answers" &
"$work/ours/bin/python" tests/answers.py ask "$work/ours.answers"
wait $!
"$work/ours/bin/python" tests/answers.py compare "$work/theirs.answers" "$work/ours.answers"
