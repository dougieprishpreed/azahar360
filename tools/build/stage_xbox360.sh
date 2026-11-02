#!/usr/bin/env bash
set -euo pipefail

root="$(realpath -e "$(dirname "$0")/../..")"
[[ -n "${1:-}" && -n "${2:-}" ]] || {
    echo "Usage: stage_xbox360.sh <game build dir> <stage dir>" >&2
    exit 2
}
build_dir="$(realpath -e "$1")"
stage_dir="$(realpath -m "$2")"

case "$build_dir/" in
    "$root/build/"*) ;;
    *) echo "Build directory must be under $root/build" >&2; exit 2 ;;
esac
case "$stage_dir/" in
    "$root/build/"*) ;;
    *) echo "Stage directory must be under $root/build" >&2; exit 2 ;;
esac

xex="$build_dir/default.xex"
manifest="$build_dir/build-manifest.txt"
packaging="$root/packaging/console"
[[ -f "$xex" && ! -L "$xex" ]] || {
    echo "Missing regular, non-symlink XEX: $xex" >&2
    exit 3
}
[[ -f "$manifest" && ! -L "$manifest" ]] || {
    echo "Missing regular, non-symlink manifest: $manifest" >&2
    exit 3
}

variant_loose_count="$(grep -Ec '^[[:space:]]*variant' "$manifest" || true)"
variant_count="$(grep -Ec '^variant=' "$manifest" || true)"
variant="$(sed -n 's/^variant=//p' "$manifest")"
[[ "$variant_loose_count" == 1 && "$variant_count" == 1 &&
   "$variant" == game ]] || {
    echo "Manifest must contain exactly one variant=game; diagnostic or unknown variant refused." >&2
    exit 4
}

xex_hash_loose_count="$(
    grep -Ec '^[[:space:]]*xex_sha256' "$manifest" || true
)"
xex_hash_count="$(grep -Ec '^xex_sha256=[0-9A-Fa-f]{64}$' "$manifest" || true)"
[[ "$xex_hash_loose_count" == 1 && "$xex_hash_count" == 1 ]] || {
    echo "Manifest must contain exactly one valid xex_sha256 entry." >&2
    exit 4
}
manifest_xex_hash="$(sed -n 's/^xex_sha256=//p' "$manifest" | tr 'A-F' 'a-f')"
actual_xex_hash="$(sha256sum "$xex" | awk '{print $1}')"
[[ "$manifest_xex_hash" == "$actual_xex_hash" ]] || {
    echo "Manifest XEX hash does not match default.xex." >&2
    exit 4
}
[[ "$(head -c 4 "$xex")" == XEX2 ]] || {
    echo "default.xex does not begin with XEX2." >&2
    exit 4
}

packaging_inputs=(
    "$packaging/azahar360.ini.sample"
    "$packaging/README-console.md"
    "$packaging/LIMITATIONS.md"
    "$packaging/NOTICE"
)
for input in "${packaging_inputs[@]}"; do
    [[ -f "$input" && ! -L "$input" ]] || {
        echo "Missing regular packaging input: $input" >&2
        exit 3
    }
done

verification_file=""
if [[ -n "${AZAHAR360_VERIFICATION_FILE:-}" ]]; then
    verification_file="$(realpath -e "$AZAHAR360_VERIFICATION_FILE")"
    case "$verification_file/" in
        "$root/build/"*) ;;
        *) echo "Verification file must be under $root/build" >&2; exit 2 ;;
    esac
    [[ -f "$verification_file" && ! -L "$verification_file" ]] || {
        echo "Verification file must be a regular non-symlink file" >&2
        exit 2
    }
fi

allowed='default.xex build-manifest.txt azahar360.ini.sample README-console.md LIMITATIONS.md NOTICE SHA256SUMS'
if [[ -e "$stage_dir" && ! -d "$stage_dir" ]]; then
    echo "Stage path exists and is not a directory: $stage_dir" >&2
    exit 5
fi
if [[ -d "$stage_dir" ]]; then
    while IFS= read -r -d '' entry; do
        name="${entry##*/}"
        [[ " $allowed " == *" $name "* && -f "$entry" && ! -L "$entry" ]] || {
            echo "Refusing existing non-regular, symlink, or unexpected stage entry: $entry" >&2
            exit 5
        }
    done < <(find "$stage_dir" -mindepth 1 -maxdepth 1 -print0)
fi

mkdir -p "$stage_dir"
cp "$xex" "$stage_dir/default.xex"
sed '/^[A-Za-z0-9_]*_path=/d' "$manifest" \
    >"$stage_dir/build-manifest.txt"
cp "$packaging/azahar360.ini.sample" "$stage_dir/azahar360.ini.sample"
cp "$packaging/README-console.md" "$stage_dir/README-console.md"
cp "$packaging/NOTICE" "$stage_dir/NOTICE"
{
    echo "# Limitations"
    echo
    echo "## Verification"
    echo
    if [[ -n "$verification_file" ]]; then
        cat "$verification_file"
    else
        echo "Linked and staged; not hardware-validated; big-endian homebrew run: not run"
    fi
    echo
    cat "$packaging/LIMITATIONS.md"
} >"$stage_dir/LIMITATIONS.md"

(
    cd "$stage_dir"
    sha256sum default.xex build-manifest.txt azahar360.ini.sample \
        README-console.md LIMITATIONS.md NOTICE >SHA256SUMS
)

find "$stage_dir" -mindepth 1 -maxdepth 1 -type f -printf '%f\n' |
    LC_ALL=C sort
