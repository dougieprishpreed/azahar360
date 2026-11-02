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

The Azahar patch verifier applies each queue patch to a non-Git archive under a
Git parent directory. Run its focused discovery-isolation fixture after tooling
changes:

```bash
bash tools/build/prepare_azahar.sh --scratch-git-self-test
```

```powershell
.\tools\build\prepare_azahar.ps1 -ScratchGitSelfTest
```

`--verify-only` uses the same isolated Git environment and does not write tracked
files. It still rejects an unapplied queue or modifications outside the full
patch set.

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

## Game-Capable Console XEX

The diagnostic target stays available when `AZAHAR360_WITH_AZAHAR=OFF`. A real
game build switches the same xSDK toolchain to the shared libretro frontend and
the pinned Azahar core:

```bash
bash tools/build/build_xbox360.sh 2 game
```

This uses the separate `build/xbox360-game/` tree, verifies the pinned
dependencies and patch queue, compiles with at most two jobs, and produces:

```text
build/xbox360-game/default
build/xbox360-game/default.xex
build/xbox360-game/default.map
build/xbox360-game/elf-sections.txt
build/xbox360-game/build-manifest.txt
```

The game configuration is `AZAHAR360_WITH_AZAHAR=ON`,
`AZAHAR360_BUILD_XBOX360=ON`, and `AZAHAR360_OFFLINE_NETWORK=ON`. It uses
GENERIC/Dyncom, the software renderer, Old 3DS, interpreted shaders, and the
xSDK GPU only to present the completed 400x480 RGBA software frame through a
512x512 texture and textured quad. It contains no Vulkan4Xenon renderer.

The quad shaders are compiled by xSDK's `build_shaders.py`. Provide `glslang`
on `PATH` or through CMake's `XSDK_GLSLANG` path; the installed xSDK toolchain's
`bin/glslang` is not guaranteed to exist. The host's verified standalone shader
frontend is acceptable for this build input.

Local behavioral staging is:

```bash
AZAHAR360_VERIFICATION_FILE=build/host-game-verification.txt \
  bash tools/build/stage_xbox360.sh \
  build/xbox360-game build/console-stage/Azahar360
```

The optional verification file supplies the host's exact link and qemu-ppc
results verbatim. Without it, the staged limitations say
`Linked and staged; not hardware-validated; big-endian homebrew run: not run`.
The stager refuses diagnostic or unknown manifests, a non-`XEX2` file, or an
XEX/manifest hash mismatch. It never copies the source ROM, keys, firmware, or
console saves.

The portable big-endian runner uses the same `azahar360.ini` keys and is built
by the non-xSDK big-endian configuration:

```bash
cmake --build build/big-endian --parallel 2 --target azahar360_headless
qemu-ppc -L /usr/powerpc-linux-gnu build/big-endian/azahar360_headless \
  path/to/azahar360.ini
```

`max_frames` must be positive for a bounded headless run.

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

## Windows Retail Integration

The Windows target uses Visual Studio 2022 Build Tools, x64, MSVC, and the
pinned Azahar source. Every configure, compile, test, and emulator process must
run through the comfort launcher:

```powershell
.\tools\build\build_windows_azahar.ps1 -Configuration Release `
  -Target azahar360_windows
```

The default wrapper starts its child suspended, queries processor topology,
chooses two logical CPUs on two distinct physical cores, applies and verifies
that Job Object affinity, sets BelowNormal priority, resumes the same process,
and waits for that handle. Kill-on-close is enabled and nested-assignment
failure terminates both the job and the suspended root.

The legacy quota mode remains available as a fallback:

```powershell
.\tools\run_windows_emulator.ps1 <arguments> -CpuRatePercent 20
```

No mode may exceed the user's current two-logical-CPU/20% comfort ceiling.

Builds use MSBuild `/m:1` with `CL_MPCount=2`. The emulator wrapper defaults to
one software-renderer worker for two affinity CPUs. Override the rasterizer
count only within the patched 1-32 range:

```powershell
$env:AZAHAR360_SOFTWARE_THREADS = "2"
```

Retail launch:

```powershell
.\tools\run_windows_emulator.ps1 `
  -Content 'rom\Super Mario 3D Land (USA) (En,Fr,Es) (Rev 1).3ds' `
  -RuntimeDirectory build\windows-retail\retail-runtime `
  -UserDirectory build\windows-retail\retail-user `
  -CaptureDirectory build\windows-retail\retail-captures `
  -CaptureInterval 60 -PressAEvery 60
```

Use `-Headless` for scripted captures. The launcher leaves the child window
visible when headless mode is off. Do not bypass the wrapper with a direct
process launch while the CPU cap is mandatory.

Keyboard input is accepted only while the emulator window is focused.
Headless runs have no physical keyboard or XInput input. XInput outside
headless mode is opt-in with `--xinput`. Scripted input is frame-keyed:

```text
hold b 120 15
axis left 0 -1 200 30
capture map 240
stop 360
```

Pass the file with `--input-script` or the wrapper's `-InputScript`.
`--press-a-every` remains a compatibility alias. Frame pacing is enabled by
default; measurement runs request `--unthrottled`.

Profiling and census are opt-in:

```powershell
$env:AZAHAR360_PROFILE = "1"
$env:AZAHAR360_SW_BANDING = "0" # restore upstream scheduling
$env:AZAHAR360_CENSUS = "build/windows-retail/census"
```

Focused-window input recording was not implemented in this pass.
