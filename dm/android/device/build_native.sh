#!/bin/bash
# Build the on-device helper executables and libraries for Android arm64 (API 31, 16 KiB page alignment).
#   build_native.sh <output directory> [python prefix]
# Environment: ANDROID_HOME (SDK with NDK 29.0.14206865 and CMake 3.31.6 + Ninja).
# The python prefix is the prepared CPython 3.14 Android distribution (include/ and lib/libpython3.14.so);
# without it the Python launcher is skipped.
# Outputs <output>/lib*.so: libspirv_opt_exec.so, libspirv_val_exec.so, libdmsh_xlate_exec.so, libdeswizzle.so
# and (with a python prefix) libpython_exec.so.
set -euo pipefail
OUT=${1:?usage: build_native.sh <output directory> [python prefix]}
PYTHON_PREFIX=${2:-}
HERE=$(cd "$(dirname "$0")" && pwd)
SDK=${ANDROID_HOME:?set ANDROID_HOME}
NDK=$SDK/ndk/29.0.14206865
CMAKE=$SDK/cmake/3.31.6/bin
BUILD=$(mktemp -d)
trap 'rm -rf "$BUILD"' EXIT
"$CMAKE/cmake" -S "$HERE/native" -B "$BUILD" -G Ninja -DCMAKE_MAKE_PROGRAM="$CMAKE/ninja" \
  -DCMAKE_TOOLCHAIN_FILE="$NDK/build/cmake/android.toolchain.cmake" \
  -DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=android-31 -DANDROID_STL=c++_static \
  -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_FLAGS_RELEASE="-O2 -g0 -DNDEBUG" -DCMAKE_CXX_FLAGS_RELEASE="-O2 -g0 -DNDEBUG" \
  ${PYTHON_PREFIX:+-DDM_PYTHON_PREFIX="$PYTHON_PREFIX"}
"$CMAKE/cmake" --build "$BUILD" -j"$(getconf _NPROCESSORS_ONLN)"
mkdir -p "$OUT"
for f in libspirv_opt_exec.so libspirv_val_exec.so libdmsh_xlate_exec.so libdeswizzle.so libpython_exec.so; do
  [ -f "$BUILD/$f" ] && cp "$BUILD/$f" "$OUT/$f"
done
ls -l "$OUT"
