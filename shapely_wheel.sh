#!/bin/sh
# Build Shapely 2.2.0 from its own source over libgeos_c from build.sh, as a wheel with the library in it, in bin/.
# Needs uv and pkg-config. PYTHON is the version it is for, 3.13 if not given.
set -eu
cd "$(dirname "$0")"
root=$PWD
name=shapely-2.2.0
hash=e8865e553d874a1ec4a032057ea81fca9def37b188cd8fb550af3b3480b3f88c
from=https://files.pythonhosted.org/packages/f3/ab/924b6e202f796d270a3041a230151f7908db5ea48c74effe6f8023e9bd05/$name.tar.gz
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
curl -fsSL --retry 3 -o "$work/$name.tar.gz" "$from"
if command -v sha256sum > /dev/null; then sum=$(sha256sum "$work/$name.tar.gz"); else sum=$(shasum -a 256 "$work/$name.tar.gz"); fi
[ "${sum%% *}" = "$hash" ] || { echo "Shapely's source is not the expected one" >&2; exit 1; }

mkdir "$work/lib"
case $(uname) in
    Darwin) cp bin/libgeos_c.1.dylib "$work/lib"; ln -s libgeos_c.1.dylib "$work/lib/libgeos_c.dylib" ;;
    *) cp bin/libgeos_c.so.1 "$work/lib"; ln -s libgeos_c.so.1 "$work/lib/libgeos_c.so" ;;
esac
cat > "$work/lib/geos.pc" << END
Name: geos
Description: GEOS's C interface over geos-blood
Version: 3.14.1
Cflags: -I$root/include
Libs: -L$work/lib -lgeos_c
END
export PKG_CONFIG_PATH="$work/lib" LDFLAGS="-Wl,-rpath,$work/lib"
uv build --wheel --python "${PYTHON:-3.13}" --out-dir "$work/wheel" "$work/$name.tar.gz"
# Copy the library into the wheel.
case $(uname) in
    Darwin) uvx --from delocate==0.13.0 delocate-wheel -w bin "$work"/wheel/*.whl ;;
    *) uvx --from auditwheel==6.4.2 --with patchelf==0.17.2.4 auditwheel repair --plat "linux_$(uname -m)" -w bin "$work"/wheel/*.whl ;;
esac
ls bin/shapely-*.whl
