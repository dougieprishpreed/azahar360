# Azahar360

Azahar360 is an evidence-driven foundation for running Azahar on an Xbox 360.
This slice provides a portable C++17 libretro frontend using the exact core
ABI, a deterministic synthetic core, tested little-endian memory access,
callback and audio/input handling, and a real xSDK diagnostic `default.xex`.
The XEX embeds the portable and integration self-tests for its first hardware
run.

It does **not** yet contain an Azahar-on-Xbox-360 port, a JIT, a
Vulkan4Xenon renderer, game loading, or hardware performance evidence. The
diagnostic XEX has been built but has not been run on a console.

## Build And Test

From PowerShell:

```powershell
.\tools\build\build_host.ps1 -Jobs 2
```

From WSL/Linux:

```bash
bash tools/build/build_host.sh 2
```

The scripts enforce one or two compiler jobs and use low priority. See
[BUILDING.md](docs/BUILDING.md) for the exact host, big-endian, and Xbox 360
commands.

## Current Evidence

- Host unit and synthetic-core integration tests pass.
- The same tests pass as 32-bit big-endian PowerPC under `qemu-ppc`.
- The genuine self-test diagnostic artifact and its provenance are under
  `build/correction-xbox360/`; the completion report records current size and
  SHA-256.
- Xbox 360 hardware status: **not tested**.

The design and gate status are in [ARCHITECTURE.md](docs/ARCHITECTURE.md),
[PROGRESS.md](docs/PROGRESS.md), and the tracked [PLAN.md](docs/PLAN.md).
The [acceptance record](docs/reports/2026-11-01-acceptance.md) summarizes the
independent reviews, clean staged build, and remaining gates.

## Licence

Azahar360 is licensed under GPL-2.0-or-later. The vendored libretro API
header is MIT; see [its provenance](third_party/libretro/PROVENANCE.md).
