# Console XEX Builder Handback

Date: 2026-11-02

Status: **source-ready for host full-link review. The game-capable ELF/XEX is
not yet linked, the XEX is not staged, whole-core BE is not proven, and no
console hardware result exists.**

## Verified Here

The required cached Windows Release regression passed under the validated
two-physical-core affinity Job Object:

```text
build log: build/launcher/stdout-20261102T160047437Z.log
build exit: 0
CTest: 3/3 passed
job: 21.462 s wall, 23.938 CPU-s, 9.29% normalized across 12 logical CPUs
EXE bytes: 14921728
EXE SHA-256: AF5B8C26C610B828EDC8F0430483980D3D9910B8FF3E3E1624DBA87CA8D71843
```

The same executable's 300-frame homebrew smoke passed:

```text
log: build/launcher/stdout-20261102T160119917Z.log
exit: 0
frames: 300
wall: 12.346 s
cpu: 14.5 s, 9.70% normalized
frame 120 hash: 0x86B774434505AC55
frame 300 hash: 0x86B774434505AC55
dropped frames: 0
```

The selected BE batch compiled as an xSDK ELF32 MSB PowerPC object and ran
through Linux GCC 14 with `qemu-ppc`. The focused pre/post-0015 probe reproduced
the old `0x83003412` IPC header failure and passed `0x12340083` after the
native-word fix. These results cover selected structures and paths, not the
whole core or guest execution.

## Game Source

- `src/app/xbox360_main.cpp` reads `game:/azahar360.ini`, configures the shared
  Azahar adapter, installs CIA input when needed, loads the real core, presents
  software frames, logs runtime/memory/hashes, and exits on max-frames,
  script-stop, or held Back+Start.
- `src/platform/xbox360/xbox360_platform.cpp` owns the xSDK GPU, present,
  texture, shader, fence, file, pad, and logging APIs. It uses a real
  `0xAARRGGBB` 512x512 texture, scaled UVs, texture-then-quad-then-resolve
  presentation, and a bounded source-frame copy.
- `src/app/headless_main.cpp` uses `HostPlatform` plus the same Azahar adapter
  and config keys for the bounded BE1 runner. Frame-keyed scripts are applied to
  `HostPlatform`; they are not silently ignored.
- `CMakeLists.txt` makes the Xbox target default-off, keeps the diagnostic
  target separate, and forces the offline network profile only for xSDK.
- `tools/build/build_xbox360.sh game` verifies an already-applied queue,
  records stable patch provenance, uses two jobs, and emits the ELF, XEX, map,
  section list, and manifest. `XSDK_GLSLANG` or a real `glslang` on `PATH` is
  required; a missing toolchain-local frontend is not a source failure.
- `tools/build/stage_xbox360.sh` refuses diagnostic/unknown manifests,
  non-`XEX2` inputs, hash mismatches, symlinks, unexpected entries, and path
  escapes. It strips local `*_path=` lines and does not include ROMs, keys,
  firmware, saves, or a self-asserted readiness tier.

## Patch Queue

| Patch | SHA-256 |
|---|---|
| `0010-pica-and-gsp-byte-order.patch` | `FC240FEB07E95956FB4E76D81929BADD83F38F169648E8489752C9A5926A716A` |
| `0011-wire-enums-and-dsp-memory.patch` | `4D5857DA9CAE4E99F0AFAAF4853FEE0FB2E9B4867D3C49F86345C77E2609E584` |
| `0012-portability-helpers.patch` | `88865C1D6CE054C6334913925153A091FB50C5C32874FF452C8EBFB3F392C2CB` |
| `0013-offline-network-profile.patch` | `BB9F871DE9976D0FEE67FCD15234C164D6337F646C9B3C5E3B3081E061560051` |
| `0014-network-capability-guards.patch` | `994AF42142E0DD6CE2087DF54BE12A49D9E1CEF1BB2E2329043278A89A32478E` |
| `0015-ipc-result-native-unions.patch` | `C2AE8E98CCAFB97C1150E4DA949884E67DC2894C4C3064C59AF1B72AA458DCC5` |
| `0016-hle-boot-frame-input-le.patch` | `F4D017D15DB9CFBACB68AB441084DE6EC3126AFA544B08B358ABDB486218EFD6` |
| `externals/enet/0001-capability-fallbacks.patch` | `A0BBE456397BAD49A2D38ADF0EEB90A305637D93D783D0929AD1718F874C0512` |
| `externals/libressl/0001-syslog-feature-guard.patch` | `D134C95493D0BFB7D2545C426E10A2C7A7D034720B9DAF25F4AFE61E8168C69A` |

All top-level patches apply in order to the pinned Azahar archive with warning
errors enabled. Both submodule patches pass `git apply --check`. The test file
SHA-256 is `4C48445876E38EB02AA791A1B3DD30C055558C49585F00BFC7AC583AFE10493C`.

## Host Next

1. Take the fresh game snapshot and verify that patches 0001-0016 plus both
   submodule patches are already applied.
2. Configure and build the full `default` ELF/XEX with two jobs and no
   concurrent emulator.
3. On failure, classify unresolved link, image-size, and missing-SDK
   declarations separately.
4. Run the bounded BE1 homebrew runner when practical.
5. Stage only a real `variant=game` XEX whose bytes begin with `XEX2` and whose
   SHA-256 matches its manifest.

Open target risks are full-link symbol/image class, whole-core BE behavior,
memory headroom, software performance, and the separate PICA/Vulkan4Xenon
renderer work. CFG and the APT shared-font header remain deliberate BE1
follow-up candidates.
