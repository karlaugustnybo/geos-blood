#!/bin/sh
# Build libgeos_c, GEOS's own C interface over the algorithms in Blood, in bin/.
set -eu
cd "$(dirname "$0")"
mkdir -p bin
blood=${BLOOD:-blood}
"$blood" build . --emit staticlib --release --rt-prefix blood_rt -o bin/libgeometry_parts.a
case $(uname) in
    Darwin) library=bin/libgeos_c.1.dylib; flags="-Wl,-dead_strip -install_name @rpath/libgeos_c.1.dylib" ;;
    *) library=bin/libgeos_c.so.1; flags="-Wl,--gc-sections -Wl,-soname,libgeos_c.so.1 -lm -lpthread" ;;
esac
${CC:-cc} -std=c11 -Wall -Wextra -O2 -fPIC -fvisibility=hidden -shared c/[!b]*.c ${EXTRA:-} bin/libgeometry_parts.a -o "$library" $flags
