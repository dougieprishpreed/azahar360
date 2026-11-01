#!/usr/bin/env bash
set -euo pipefail

jobs="${1:-2}"
if [[ ! "$jobs" =~ ^[12]$ ]]; then
    echo "Azahar360 permits one or two compiler jobs; got '$jobs'." >&2
    exit 2
fi

root="$(cd "$(dirname "$0")/../.." && pwd)"
export CMAKE_BUILD_PARALLEL_LEVEL="$jobs"
export JOBS="$jobs"
exec nice -n 10 bash -c '
    set -euo pipefail
    cmake --fresh -S "$0" -B "$0/build/big-endian" -G Ninja \
        -DCMAKE_TOOLCHAIN_FILE="$0/cmake/toolchains/powerpc-linux-gnu.cmake" \
        -DCMAKE_BUILD_TYPE=Debug
    cmake --build "$0/build/big-endian" --parallel "$1"
    ctest --test-dir "$0/build/big-endian" --output-on-failure
' "$root" "$jobs"
