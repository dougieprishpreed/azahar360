#!/usr/bin/env bash
set -euo pipefail

jobs="${1:-2}"
variant="${2:-diagnostic}"
if [[ ! "$jobs" =~ ^[12]$ ]]; then
    echo "Azahar360 permits one or two compiler jobs; got '$jobs'." >&2
    exit 2
fi

root="$(cd "$(dirname "$0")/../.." && pwd)"
xsdk="${XSDK_ROOT:-/opt/ctr360-xsdk/xsdk}"
toolchain="${XSDK_TOOLCHAIN:-/opt/ctr360-xsdk/toolchain}"
xsdk_pin="8c58c7a3fb37bb261c5a11a8a1f4fa8a8bfd0d28"
azahar_pin="e3c916e41a36ae19f7daa8a98e05492873944071"
azahar="$root/external/azahar"
patch_dir="$root/patches/azahar"

case "$variant" in
    diagnostic)
        build_dir="${BUILD_DIR:-$root/build/xbox360}"
        with_azahar=OFF
        ;;
    game)
        build_dir="${BUILD_DIR:-$root/build/xbox360-game}"
        with_azahar=ON
        ;;
    *)
        echo "Unknown build variant '$variant'; expected diagnostic or game." >&2
        exit 2
        ;;
esac

[[ -f "$xsdk/build/libxsdk.a" ]] || {
    echo "Verified xSDK build is absent: $xsdk/build/libxsdk.a" >&2
    exit 3
}
git -C "$xsdk" rev-parse --is-inside-work-tree >/dev/null 2>&1 || {
    echo "xSDK source provenance cannot be verified: $xsdk is not a Git checkout." >&2
    exit 4
}
sdk_commit="$(git -C "$xsdk" rev-parse HEAD)"
[[ "$sdk_commit" == "$xsdk_pin" ]] || {
    echo "xSDK mismatch: installed $sdk_commit, expected $xsdk_pin." >&2
    exit 4
}

patches=()
if [[ "$variant" == game ]]; then
    azahar_commit="$(git -C "$azahar" rev-parse HEAD)"
    [[ "$azahar_commit" == "$azahar_pin" ]] || {
        echo "Azahar mismatch: $azahar_commit, expected $azahar_pin." >&2
        exit 4
    }
    bash "$root/tools/build/prepare_azahar.sh" --verify-only
    mapfile -t patches < <(
        find "$patch_dir" -type f -name '*.patch' -print | LC_ALL=C sort
    )
    patch_queue_sha="$(
        (
            cd "$patch_dir"
            find . -type f -name '*.patch' -print0 |
                LC_ALL=C sort -z |
                xargs -0 sha256sum
        ) | sha256sum | awk '{print $1}'
    )"
else
    azahar_commit="not-applicable"
    patch_queue_sha="$(printf '' | sha256sum | awk '{print $1}')"
fi

build_date="$(date -u +%Y%m%d)"
build_id="console-$variant-$build_date-${patch_queue_sha:0:12}"

export CMAKE_BUILD_PARALLEL_LEVEL="$jobs"
cmake_args=(
    -S "$root"
    -B "$build_dir"
    -G Ninja
    -DCMAKE_BUILD_TYPE=Release
    -DCMAKE_TOOLCHAIN_FILE="$xsdk/cmake/xsdk.cmake"
    -DXSDK_TOOLCHAIN="$toolchain"
    -DAZAHAR360_BUILD_TESTS=OFF
    -DAZAHAR360_BUILD_XBOX360=ON
    -DAZAHAR360_WITH_AZAHAR="$with_azahar"
    -DAZAHAR360_OFFLINE_NETWORK=ON
    -DAZAHAR360_BUILD_ID="$build_id"
    -DAZAHAR360_PATCH_QUEUE_SHA256="$patch_queue_sha"
    -DAZAHAR360_SDK_COMMIT="$sdk_commit"
)
if [[ "$variant" == diagnostic ]]; then
    cmake_args+=(-DAZAHAR360_WINDOWS_GL=OFF)
fi

nice -n 10 cmake "${cmake_args[@]}"
if [[ "${KEEP_GOING:-0}" == 1 ]]; then
    nice -n 10 cmake --build "$build_dir" --parallel "$jobs" --target default -- -k 0
else
    nice -n 10 cmake --build "$build_dir" --parallel "$jobs" --target default
fi

elf="$build_dir/default"
xex="$build_dir/default.xex"
map="$build_dir/default.map"
manifest="$build_dir/build-manifest.txt"
sections="$build_dir/elf-sections.txt"
[[ -f "$xex" ]] || {
    echo "xSDK did not produce $xex" >&2
    exit 5
}
[[ -f "$map" ]] || {
    echo "Link map is absent: $map" >&2
    exit 5
}

gcc_version="$("$toolchain/bin/powerpc-xsdk-elf-gcc" --version | head -n 1)"
readelf="$toolchain/bin/powerpc-xsdk-elf-readelf"
[[ -x "$readelf" ]] || readelf="$(command -v readelf)"
"$readelf" -S "$elf" >"$sections"
lib_hash="$(sha256sum "$xsdk/build/libxsdk.a" | awk '{print $1}')"
elf_hash="$(sha256sum "$elf" | awk '{print $1}')"
xex_hash="$(sha256sum "$xex" | awk '{print $1}')"
xex_size="$(stat -c '%s' "$xex")"
elf_size="$(stat -c '%s' "$elf")"
libxsc="$xsdk/build/host/libxsc.so"
[[ -f "$libxsc" ]] || {
    echo "xSDK shader compiler library is absent: $libxsc" >&2
    exit 5
}
libxsc_hash="$(sha256sum "$libxsc" | awk '{print $1}')"
source_manifest_hash=""
if [[ -n "${AZAHAR360_SOURCE_MANIFEST:-}" ]]; then
    source_manifest="$(realpath -e "$AZAHAR360_SOURCE_MANIFEST")"
    case "$source_manifest/" in
        "$root/build/"*) ;;
        *)
            echo "AZAHAR360_SOURCE_MANIFEST must be under $root/build" >&2
            exit 4
            ;;
    esac
    [[ -f "$source_manifest" && ! -L "$source_manifest" ]] || {
        echo "AZAHAR360_SOURCE_MANIFEST must be a regular file" >&2
        exit 4
    }
    source_manifest_hash="$(
        sha256sum "$source_manifest" | awk '{print $1}'
    )"
fi

{
    echo "variant=$variant"
    echo "build_id=$build_id"
    echo "azahar_commit=$azahar_commit"
    echo "patch_queue_sha256=$patch_queue_sha"
    echo "sdk_commit=$sdk_commit"
    echo "sdk_source=$xsdk"
    echo "toolchain_path=$toolchain"
    echo "toolchain_compiler=$gcc_version"
    echo "libxsc_sha256=$libxsc_hash"
    echo "libxsdk_sha256=$lib_hash"
    if [[ -n "$source_manifest_hash" ]]; then
        echo "source_manifest_sha256=$source_manifest_hash"
    fi
    echo "elf_path=$elf"
    echo "elf_size=$elf_size"
    echo "elf_sha256=$elf_hash"
    echo "map_path=$map"
    echo "elf_sections_path=$sections"
    echo "xex_path=$xex"
    echo "xex_size=$xex_size"
    echo "xex_sha256=$xex_hash"
    echo "patches:"
    for patch in "${patches[@]}"; do
        echo "  ${patch#"$root/"}=$(sha256sum "$patch" | awk '{print $1}')"
    done
} >"$manifest"

cat "$manifest"
