#!/usr/bin/env bash
set -euo pipefail

root="$(cd "$(dirname "$0")/../.." && pwd)"

fetch_pinned() {
    local name="$1"
    local url="$2"
    local expected="$3"
    local path="${4:-$root/external/$name}"

    if [[ -d "$path/.git" ]]; then
        local existing
        existing="$(git -C "$path" rev-parse HEAD)"
        if [[ "$existing" != "$expected" ]]; then
            echo "$path is at $existing, expected $expected; refusing to rewrite it." >&2
            exit 4
        fi
        printf '%s %s (existing)\n' "$name" "$existing"
        return
    fi
    if [[ -e "$path" ]]; then
        echo "$path exists but is not a Git checkout; refusing to rewrite it." >&2
        exit 4
    fi

    mkdir -p "$(dirname "$path")"
    git init "$path" >/dev/null
    git -C "$path" remote add origin "$url"
    local direct_fetch_ok=0
    if [[ "${AZAHAR360_FORCE_FULL_FETCH:-0}" != "1" ]] &&
       git -C "$path" fetch --depth 1 --filter=blob:none origin "$expected"; then
        direct_fetch_ok=1
    fi
    if [[ "$direct_fetch_ok" == "0" ]]; then
        echo "Server refused direct pinned-SHA fetch; fetching reachable history." >&2
        git -C "$path" fetch --filter=blob:none origin
    fi
    git -C "$path" checkout --detach "$expected" >/dev/null
    local actual
    actual="$(git -C "$path" rev-parse HEAD)"
    if [[ "$actual" != "$expected" ]]; then
        echo "$name resolved to $actual, expected $expected." >&2
        exit 4
    fi
    printf '%s %s\n' "$name" "$actual"
}

if [[ "${1:-}" == "--single" ]]; then
    [[ $# -eq 5 ]] || {
        echo "usage: $0 --single NAME URL COMMIT DESTINATION" >&2
        exit 2
    }
    fetch_pinned "$2" "$3" "$4" "${5/#\~/$HOME}"
    exit 0
fi

fetch_pinned azahar \
    https://github.com/azahar-emu/azahar.git \
    e3c916e41a36ae19f7daa8a98e05492873944071
fetch_pinned xsdk \
    https://github.com/xenosworks/xsdk.git \
    8c58c7a3fb37bb261c5a11a8a1f4fa8a8bfd0d28
fetch_pinned vulkan4xenon \
    https://github.com/xenosworks/vulkan4xenon.git \
    df25dc50e6296d89822626b433f4080db05bccc8
fetch_pinned libretro-common \
    https://github.com/libretro/libretro-common.git \
    d9597c359a5ca8399a4e244f816e7e975a92a2aa
