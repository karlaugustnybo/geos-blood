#!/bin/sh
# Build libgeos_c in bin/: GEOS's own C interface over the algorithms in Blood, and the batch functions of library.blood.
set -eu
cd "$(dirname "$0")"
mkdir -p bin
blood=${BLOOD:-blood}
# Full LTO, because with Blood 0.0.24 thin LTO does not inline checked functions from one file into another.
"$blood" build . --emit staticlib --release --lto full --emit-header bin/parts.h -o bin/libgeometry_parts.a
# The header of the batch functions: what the compiler wrote, without the parts that are only for c/.
sed -e '/ geos_/d' -e 's/PARTS_H/GEOMETRY_H/' bin/parts.h > include/geometry.h
case $(uname) in
    Darwin) library=bin/libgeos_c.1.dylib; compiler=${CC:-cc}; flags="-Wl,-dead_strip -install_name @rpath/libgeos_c.1.dylib" ;;
    # The parts are LLVM bitcode, which GCC and GNU ld cannot link.
    *) library=bin/libgeos_c.so.1; compiler=${CC:-clang}; flags="-fuse-ld=lld -Wl,--gc-sections -Wl,-soname,libgeos_c.so.1 -lm -lpthread" ;;
esac
# No fused operations but those asked for by name, so that every compiler gives the same numbers.
$compiler -std=gnu11 -ffp-contract=off -Wall -Wextra -O2 -fPIC -fvisibility=hidden -shared c/[!b]*.c ${EXTRA:-} bin/libgeometry_parts.a -o "$library" $flags
