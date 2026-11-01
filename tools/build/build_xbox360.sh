#!/usr/bin/env bash
set -euo pipefail

jobs="${1:-2}"
if [[ ! "$jobs" =~ ^[12]$ ]]; then
    echo "Azahar360 permits one or two compiler jobs; got '$jobs'." >&2
    exit 2
fi

root="$(cd "$(dirname "$0")/../.." && pwd)"
xsdk="${XSDK_ROOT:-/opt/ctr360-xsdk/xsdk}"
toolchain="${XSDK_TOOLCHAIN:-/opt/ctr360-xsdk/toolchain}"
build_dir="${BUILD_DIR:-$root/build/xbox360}"
pinned_commit="8c58c7a3fb37bb261c5a11a8a1f4fa8a8bfd0d28"

if [[ ! -f "$xsdk/build/libxsdk.a" ]]; then
    echo "Verified xSDK build is absent: $xsdk/build/libxsdk.a" >&2
    exit 3
fi
if ! git -C "$xsdk" rev-parse --is-inside-work-tree >/dev/null 2>&1; then
    echo "xSDK source provenance cannot be verified: $xsdk is not a Git checkout." >&2
    exit 4
fi
sdk_commit="$(git -C "$xsdk" rev-parse HEAD)"
if [[ "$sdk_commit" != "$pinned_commit" ]]; then
    echo "xSDK mismatch: installed $sdk_commit, expected $pinned_commit." >&2
    exit 4
fi

export CMAKE_BUILD_PARALLEL_LEVEL="$jobs"
export JOBS="$jobs"
nice -n 10 bash -c '
    set -euo pipefail
    cmake -S "$0" -B "$3" -G Ninja \
        -DCMAKE_TOOLCHAIN_FILE="$1/cmake/xsdk.cmake" \
        -DXSDK_TOOLCHAIN="$2" \
        -DAZAHAR360_BUILD_TESTS=OFF \
        -DAZAHAR360_BUILD_XBOX360=ON \
        -DAZAHAR360_BUILD_ID="foundation-2026-11-01" \
        -DAZAHAR360_SDK_COMMIT="$4"
    cmake --build "$3" --parallel "$5"
' "$root" "$xsdk" "$toolchain" "$build_dir" "$sdk_commit" "$jobs"

xex="$build_dir/default.xex"
manifest="$build_dir/build-manifest.txt"
gcc_version="$("$toolchain/bin/powerpc-xsdk-elf-gcc" --version | head -n 1)"
lib_hash="$(sha256sum "$xsdk/build/libxsdk.a" | awk '{print $1}')"
xex_hash="$(sha256sum "$xex" | awk '{print $1}')"
xex_size="$(stat -c '%s' "$xex")"
cat >"$manifest" <<EOF
sdk_commit=$sdk_commit
toolchain_compiler=$gcc_version
toolchain_path=$toolchain
libxsdk_sha256=$lib_hash
xex_path=$xex
xex_size=$xex_size
xex_sha256=$xex_hash
EOF
cat "$manifest"
