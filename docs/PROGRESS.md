# Progress

Date: 2026-11-01

## Current Status (2026-11-02)

- The shared Windows portable executable has verified retail control: World
  1-1 traversal and an airborne jump were host-viewed. The labelled Windows GL
  iteration build produced that result; the portable software path retains its
  golden homebrew hash. This is Windows evidence only.
- The console/X2 source pass now includes a real Azahar Xbox 360 game target,
  a platform-isolated software RGBA presentation path through the xSDK GPU, an
  offline HTTP/TLS/NUS profile, selected BE HLE/GSP/HID corrections, a portable
  BE headless runner, manifest builder, and guarded real-game stager.
- Final Windows regression after patches 0010-0016 passed CTest 3/3. The
  300-frame homebrew smoke retained frame-120 and frame-300 hash
  `0x86B774434505AC55`.
- The game-capable XEX has not yet been linked. The next host action is a fresh
  game configure and full ELF/XEX link. No archive, diagnostic, or header test
  is called the game XEX.

Technical acceptance: the bounded foundation passed Opus project-lead review
and Codex's independent staged-source verification. The clean staged Debug
build runs all 265 checks successfully. See
`docs/reports/2026-11-01-acceptance.md`.

## Verified

- G0: the authorized GitHub remote returned no branch or tag refs. Local Git
  was initialized without overwriting anything.
- G1: Azahar is pinned at `e3c916e41a36ae19f7daa8a98e05492873944071`.
  It has an in-tree libretro core, XRGB8888 path, software/OpenGL/Vulkan
  dispatch, and Dyncom, FastInterp, and Dynarmic backends.
- G2: xSDK `8c58c7a3fb37bb261c5a11a8a1f4fa8a8bfd0d28` is MIT. The installed
  matching checkout, GCC 15.3.0, and prebuilt `libxsdk.a` produced a real XEX.
- G3: Vulkan4Xenon `df25dc50e6296d89822626b433f4080db05bccc8` is a partial
  Vulkan 1.0 layer with on-console SPIR-V compilation and no compute,
  storage/texel-buffer, or geometry-shader support.
- G4: Debug, RelWithDebInfo, and ASan/UBSan builds each pass 2/2 CTest
  executables. Broad clean builds were followed by incremental focused-fix
  checks; Codex additionally built the final staged source from scratch.
  The final suites execute 113 portable checks and 152 integration checks.
- G5: the same suites cross-build and pass under 32-bit big-endian PowerPC
  using the host-provided isolated GCC/G++ 14.2 wrappers and `qemu-ppc`.
- Dependency fetching: exact SHAs resolve from a fresh real Azahar checkout;
  both Bash and PowerShell also resolve an older pin when a local repository's
  default HEAD is newer.
- Target: the genuine XEX compiles the foundation libraries and callable test
  library for xSDK. Its manifest records the SDK commit, compiler, archive
  hash, size, and XEX SHA-256.

## Artifact

```text
path:   build/correction-xbox360/default.xex
size:   2048000 bytes
sha256: b44b5c3e31c8d32910e53f9b6e6dbc9265b9cde0fb4a06d0ed3412f5647b632c
```

Embedded expected hardware-log markers:

```text
azahar360 selftest: portable PASS checks=<positive> failures=0
azahar360 selftest: integration PASS checks=<positive> failures=0 frame_hash=<hex>
```

## Environment Repair

The host restored `gcc-multilib=4:14.2.0-1`. The isolated PowerPC compiler
wrappers in `build/review-toolchain/bin/` identify as GCC/G++ 14.2.0 and both
C and C++ big-endian executable probes pass under qemu.

`tools/build/setup_powerpc_rootfree.sh` reproduces the compiler without
installing conflicting GCC packages: it downloads/extracts exact
`14.2.0-19cross1` compiler archives and uses the separately installed cross
headers, binutils, runtime libraries, and qemu. Its regenerated C++ probe ran
as `4 big probe`.

## Current Gates

- The Windows shared source is independently verified. The labelled GL
  iteration build reached controllable retail World 1-1 gameplay with movement
  and jump captured and host-reviewed. The portable reference passes CTest
  3/3 and retains frame-120 hash `0x86B774434505AC55`.
- All build and runtime wrappers use the validated two-physical-core affinity,
  kill-on-close Job Object, BelowNormal priority, bounded software worker
  count, and optional hard CPU-rate fallback. The earlier 100% CPU run and
  pre-launcher state are historical report material.
- The experimental game-capable Xbox 360 target and patch queue 0001-0016
  exist in source. Its full ELF/XEX has not been linked, no game XEX has been
  staged, and no console run or performance result exists.
- Remaining target risks are the unresolved full-link symbol/image class,
  Azahar's 256 MiB guest allocation and total memory headroom, full-core BE
  behavior beyond selected probes, console speed, and the separate PICA/V4X
  hardware-renderer work. The current software-frame xSDK presentation path is
  not a Vulkan4Xenon renderer.

The next action is the host's fresh game configure and full ELF/XEX link,
followed by bounded BE1 and guarded staging only from a matching
`variant=game` manifest and `XEX2` file.
