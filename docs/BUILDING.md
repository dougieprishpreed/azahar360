# Building

## Host

The host requires CMake 3.20 or newer, Ninja, and a C++17 compiler.

```powershell
.\tools\build\build_host.ps1 -Jobs 2
```

```bash
bash tools/build/build_host.sh 2
```

The scripts reject job counts above two, export both `JOBS` and
`CMAKE_BUILD_PARALLEL_LEVEL`, lower process priority, and build with
`--parallel 2`. CMake rejects an environment value other than `1` or `2`.

The generated Ninja graph sends both compile and link edges through the same
pool named `build`, whose depth is 2. A bare `ninja` therefore cannot run
three compile/link processes. Non-Ninja generators rely on the scripts.

An explicit build should preserve the same ceiling:

```bash
export JOBS=2
export CMAKE_BUILD_PARALLEL_LEVEL=2
cmake -S . -B build/host-debug -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build/host-debug --parallel 2
ctest --test-dir build/host-debug --output-on-failure
```

The test library is built at all optimization levels. CHECK macros do not
depend on assertions or debug-only compiler flags.

## Root-Free PowerPC Check

Do not install `gcc-powerpc-linux-gnu` or `g++-powerpc-linux-gnu`; those
packages conflict with `gcc-multilib`. Install only these non-conflicting
Debian packages:

```bash
sudo apt-get install --no-install-recommends \
  binutils-powerpc-linux-gnu cpp-14-powerpc-linux-gnu \
  libc6-dev-powerpc-cross libgcc-14-dev-powerpc-cross \
  libstdc++-14-dev-powerpc-cross qemu-user
```

Then download and extract the exact compiler packages without installing:

```bash
bash tools/build/setup_powerpc_rootfree.sh
export PATH="$PWD/build/powerpc-rootfree/bin:$PATH"
bash tools/build/build_big_endian.sh 2
```

The versions are `gcc-14-powerpc-linux-gnu` and
`g++-14-powerpc-linux-gnu`, both `14.2.0-19cross1`. The setup records the
downloaded package hashes. Generated toolchains under `build/` are ignored.

The review environment's already-extracted wrappers can be used without
modifying them:

```bash
export PATH="$PWD/build/review-toolchain/bin:$PATH"
bash tools/build/build_big_endian.sh 2
```

The toolchain file runs tests with
`qemu-ppc -L /usr/powerpc-linux-gnu`. This is big-endian host evidence, not
Xbox 360 hardware evidence.

## Diagnostic Xbox 360 Title

The existing local installation is:

```text
/opt/ctr360-xsdk/xsdk          (source and libxsdk.a)
/opt/ctr360-xsdk/toolchain     (GCC 15.3.0 and binutils)
```

It is reusable read-only for this checkout:

```bash
bash tools/build/build_xbox360.sh 2
```

The script reads the installed source commit and refuses anything except
`8c58c7a3fb37bb261c5a11a8a1f4fa8a8bfd0d28`. It writes
`build/xbox360/build-manifest.txt` with the SDK commit, compiler version,
`libxsdk.a` hash, and XEX size/hash.

To reproduce the SDK and toolchain from source, use xSDK's documented
instructions at the pinned commit:

- Clone `https://github.com/xenosworks/xsdk.git`, then check out
  `8c58c7a3fb37bb261c5a11a8a1f4fa8a8bfd0d28`.
- `docs/GETTING_STARTED.md:58-70` documents the Linux/WSL source layout.
- `docs/GETTING_STARTED.md:87-96` documents GCC 15.3, binutils 2.47, newlib
  4.6, and `tools/toolchain/build.sh`.
- `tools/toolchain/build.sh:1-24` records `PREFIX`, `WORK`, `JOBS`, and the
  source versions.

Use at most two jobs:

```bash
git clone https://github.com/xenosworks/xsdk.git "$HOME/xsdk"
git -C "$HOME/xsdk" checkout 8c58c7a3fb37bb261c5a11a8a1f4fa8a8bfd0d28
cd "$HOME/xsdk"
PREFIX="$HOME/xsdk-gcc" WORK="$HOME/xsdk-gcc-work" JOBS=2 \
  tools/toolchain/build.sh
make -j2
```

Point `XSDK_ROOT` and `XSDK_TOOLCHAIN` at those locations when using a
rebuilt copy. A future SDK update is a separate, reviewed provenance change.

## Dependencies

Both fetchers initialize a repository and fetch the recorded commit itself.
A server refusal of direct SHA fetches falls back to fetching reachable
history, then verifies the requested SHA. They never rewrite an existing
mismatched checkout or non-Git directory.

```powershell
.\tools\build\fetch_deps.ps1
```

```bash
bash tools/build/fetch_deps.sh
```

Run only one build or CTest instance at a time.
