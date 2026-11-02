# Azahar360

Azahar360 connects the pinned Azahar libretro core to a shared frontend with
native Windows and experimental Xbox 360 platform adapters. The shared RGBA8
frame and input path keeps Windows, headless big-endian testing, and target
presentation on the same core ABI.

The shared Windows source has verified retail gameplay in the labelled OpenGL
iteration backend: Super Mario 3D Land reached World 1-1 and host-reviewed
captures show traversal and an airborne jump. The portable software path still
passes its golden homebrew test. These are Windows results, not PowerPC, xSDK,
Xbox 360, or Vulkan4Xenon evidence.

An experimental game-capable Xbox 360 source target is present, but its ELF/XEX
has not yet been linked or run. The older diagnostic XEX remains separate. No
hardware or console-performance claim is made. The target configuration uses
GENERIC/Dyncom, the software renderer, Old 3DS mode, an offline network profile,
and xSDK presentation of the software RGBA frame.

## Build And Test

The build and run wrappers keep work within the validated two-physical-core
comfort policy. The latest Windows regression passed CTest 3/3 and its
300-frame homebrew smoke retained frame-120 hash
`0x86B774434505AC55`.

```powershell
.\tools\build\build_windows_azahar.ps1 -Variant Portable -RunTests
```

```bash
bash tools/build/build_host.sh 2
bash tools/build/build_big_endian.sh 2
bash tools/build/build_xbox360.sh 2 game
```

The xSDK game build also requires `glslang` on `PATH` or `XSDK_GLSLANG` set to
its executable. See [BUILDING.md](docs/BUILDING.md) for commands, staging, and
the bounded headless runner.

## Current Evidence

- Windows: shared retail gameplay verified in the GL iteration backend;
  portable CTest and homebrew regression pass.
- Selected big-endian structures: compile on xSDK GCC 15.3 and run under
  PowerPC GCC 14 with `qemu-ppc`; this is not whole-core BE execution.
- Xbox 360 game XEX: source target prepared, not yet linked or staged.
- Xbox 360 hardware status: not tested.

Design and status details are in [ARCHITECTURE.md](docs/ARCHITECTURE.md),
[PROGRESS.md](docs/PROGRESS.md), and
[the Windows/console status report](docs/reports/2026-11-01-windows-retail-status.md).

## Licence

Azahar360 is licensed under GPL-2.0-or-later. The vendored libretro API header
is MIT; see [its provenance](third_party/libretro/PROVENANCE.md).
