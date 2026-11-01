#!/usr/bin/env bash
set -euo pipefail

# Downloads and extracts only the two conflicting compiler packages. The
# non-conflicting binutils, headers, standards libraries and qemu come from the
# documented Debian packages and are not installed or modified by this script.
root="$(cd "$(dirname "$0")/../.." && pwd)"
target="${POWERPC_ROOTFREE_DIR:-$root/build/powerpc-rootfree}"
mkdir -p "$target/packages" "$target/root" "$target/bin"

for tool in powerpc-linux-gnu-as powerpc-linux-gnu-ld qemu-ppc dpkg-deb; do
    if ! command -v "$tool" >/dev/null 2>&1; then
        echo "Missing non-conflicting dependency: $tool" >&2
        echo "Install the packages documented in docs/BUILDING.md first." >&2
        exit 3
    fi
done

packages=(
    "gcc-14-powerpc-linux-gnu=14.2.0-19cross1"
    "g++-14-powerpc-linux-gnu=14.2.0-19cross1"
)
(
    cd "$target/packages"
    for package in "${packages[@]}"; do
        name="${package%%=*}"
        if ! compgen -G "${name}_*.deb" >/dev/null; then
            apt-get download "$package"
        fi
    done
)

for archive in "$target"/packages/*.deb; do
    dpkg-deb -x "$archive" "$target/root"
done

for language in gcc g++; do
    includes="-isystem /usr/powerpc-linux-gnu/include"
    if [[ "$language" == "g++" ]]; then
        includes+=" -isystem /usr/powerpc-linux-gnu/include/c++/14"
        includes+=" -isystem /usr/powerpc-linux-gnu/include/c++/14/powerpc-linux-gnu"
        includes+=" -isystem /usr/powerpc-linux-gnu/include/c++/14/backward"
    fi
    wrapper="$target/bin/powerpc-linux-gnu-$language"
    cat >"$wrapper" <<EOF
#!/usr/bin/env bash
exec "$target/root/usr/bin/powerpc-linux-gnu-$language-14" \
    -B"$target/root/usr/libexec/gcc-cross/powerpc-linux-gnu/14/" \
    -B/usr/libexec/gcc-cross/powerpc-linux-gnu/14/ \
    -B/usr/lib/gcc-cross/powerpc-linux-gnu/14/ \
    -B/usr/powerpc-linux-gnu/bin/ -B/usr/powerpc-linux-gnu/lib/ \
    $includes "\$@"
EOF
    chmod +x "$wrapper"
done

cat >"$target/probe.cpp" <<'EOF'
#include <filesystem>
#include <iostream>
int main() {
    std::cout << sizeof(void*) << " "
              << (__BYTE_ORDER__ == __ORDER_BIG_ENDIAN__ ? "big" : "little")
              << " " << std::filesystem::path("probe").string() << '\n';
}
EOF
nice -n 10 "$target/bin/powerpc-linux-gnu-g++" "$target/probe.cpp" \
    -o "$target/probe"
qemu-ppc -L /usr/powerpc-linux-gnu "$target/probe"

sha256sum "$target"/packages/*.deb >"$target/packages.sha256"
printf 'rootfree_compiler=%s\n' "$target/bin/powerpc-linux-gnu-g++"
