# Progress

Date: 2026-11-01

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

## Not Tested

- G6 and later physical-hardware gates are **not tested**. No Xbox 360 log
  has been returned.
- The target XEX has never run on a console.
- Azahar has not been built with this frontend or for xSDK.
- No emulated game frame, ARM execution, or performance result exists.

## Remaining Limits

- Azahar's C++20 dependency graph and 256 MiB unconditional FCRAM allocation
  remain unresolved within a 512 MiB unified-memory target.
- xSDK reports 32-bit pointers/long and big-endian integer and float word
  order. Larger Azahar libraries and allocators have not been ported.
- PICA shader coverage on Vulkan4Xenon is unknown and its compute/storage
  feature set is restricted.
- The diagnostic XEX bundles substantial C++ test/runtime code. Its size and
  runtime cost do not represent a production Azahar image.

## Next Gate

Run the diagnostic on user-owned hardware and return the printed log plus
manifest. Then time-box G8: configure the smallest Azahar interpreter and
software-renderer target with one build, two jobs, and a recorded dependency
failure matrix.
