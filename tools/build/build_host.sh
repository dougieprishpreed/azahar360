#!/usr/bin/env bash
set -euo pipefail

jobs="${1:-2}"
if [[ ! "$jobs" =~ ^[12]$ ]]; then
    echo "Azahar360 permits one or two compiler jobs; got '$jobs'." >&2
    exit 2
fi
configuration="${2:-Debug}"
if [[ ! "$configuration" =~ ^(Debug|Release|RelWithDebInfo)$ ]]; then
    echo "Unsupported build configuration: '$configuration'." >&2
    exit 2
fi

root="$(cd "$(dirname "$0")/../.." && pwd)"
export CMAKE_BUILD_PARALLEL_LEVEL="$jobs"
export JOBS="$jobs"
exec nice -n 10 bash -c '
    set -euo pipefail
    cmake -S "$0" -B "$0/build/host" -G Ninja -DCMAKE_BUILD_TYPE="$2"
    cmake --build "$0/build/host" --parallel "$1"
    ctest --test-dir "$0/build/host" --output-on-failure
' "$root" "$jobs" "$configuration"
