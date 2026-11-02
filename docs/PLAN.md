# Azahar360 - Adapted Project Plan

> Tracked project copy updated after the foundation audit. The host-owned
> `.orchestration/adapted-plan.md` remains the dispatch source and is
> gitignored. Claims marked **AUDITED** below now have pinned evidence under
> `docs/evidence/`; provisional or unavailable claims remain explicitly so.

**Foundation audit corrections (2026-11-01):**

- **AUDITED:** Azahar `e3c916e41...` currently has an in-tree libretro core at
  `src/citra_libretro/`; it requires frontend XRGB8888.
- **AUDITED:** Azahar currently has Dyncom, FastInterp, and Dynarmic CPU
  backends. FastInterp is therefore real in this snapshot; the earlier
  "unverified" assumption was stale.
- **AUDITED:** Azahar is C++20 and allocates New-3DS-sized FCRAM (256 MiB)
  unconditionally even when booting in Old-3DS mode.
- **AUDITED:** xSDK `8c58c7a3f...` is MIT, uses GCC 15.3.0, documents a C++
  runtime with exceptions, threads, atomics, chrono, filesystem, and format,
  produces XEX through `elf2xex.py`, and begins titles in 32-bit big-endian
  PowerPC mode. The exact language-mode setting remains UNVERIFIED.
- **AUDITED:** Vulkan4Xenon `df25dc50...` is a Vulkan 1.0 subset. It has no
  compute/storage/texel-buffer support, but it does compile uncached SPIR-V on
  console through xost, so runtime shader compilation exists.
- **MEASURED:** the foundation portable tests pass under PowerPC big-endian
  Linux emulation (`qemu-ppc`; GCC 14.2). This is not Xbox hardware evidence.
- **CURRENT (2026-11-02):** selected Azahar/xSDK objects and the Windows shared
  core are built, and the Windows path has verified retail gameplay. The
  game-capable Xbox ELF/XEX is not yet linked; no 3DS software or frame has run
  on Xbox 360. Hardware status remains **not tested**.

Lead: opus-project-lead (claude-opus-5-5). Independent reviewer: Codex gpt-6.1-sol. Builder: crack_builder (deepseek-v4.1-flash).
Date: 2026-11-01. Source: full read of `.orchestration/original-project-prompt.txt` (814 lines).

The ambition stays the same: a standalone Nintendo 3DS emulator built from Azahar, running natively on a real Xbox 360 and built only with open-source tools. This plan replaces the prompt's unchecked assumptions with evidence gates. A gate counts as passed only when there is primary-source or measured evidence for it. Belief is not enough.

---

## 1. Corrections and rationale

| # | Original assumption | Problem | Correction |
|---|---|---|---|
| C1 | Azahar ships an "official libretro core" at `src/citra_libretro/`. | **AUDITED:** the current pinned Azahar tree contains that in-tree libretro core and a software/OpenGL/Vulkan renderer dispatch. | **Passed G1 for presence:** use the in-tree core as the upstream integration point. Target compilation and complete dependency support remain separate gates. |
| C2 | xSDK (`xenosworks/xsdk`) and Vulkan4Xenon (`xenosworks/vulkan4xenon`) exist and provide the listed APIs (threads, audio, input, filesystem, executable memory, ELF→XEX). | **AUDITED:** both repositories are public and MIT-licensed at the pinned commits. xSDK documents the target runtime, controller, file/path, audio, memory, logging, and ELF-to-XEX pieces used by the diagnostic; Vulkan4Xenon is a restricted Vulkan 1.0 subset. | **Passed presence/API gate for the diagnostic:** use only declarations cited in `docs/evidence/`. A successful diagnostic XEX does not establish Azahar compatibility. |
| C3 | Azahar can be dropped onto the target with modest changes. | Azahar is C++20 with a large dependency graph. **MEASURED:** xSDK reports 32-bit pointers/long and big-endian integer and float word order. A named fastmem path was not found in the bounded Azahar audit; its page-table model still has unresolved portability and memory costs. | **AUDITED for ABI.** Treat HLE, allocators, file formats, dependency code, and any raw host-width assumptions as a separate port workstream. Do not translate code until G8 produces a blocker list. |
| C4 | Big-endian handling is a performance detail. | It is a **correctness risk everywhere**: guest memory, file formats (NCCH/3DSX/ExeFS), GPU command lists, textures, audio samples, and save data. | Every guest-memory access goes through explicit little-endian accessors. Portable code is tested on a real big-endian execution environment (`qemu-ppc` user mode in WSL2, which is open source and is not Xenia) before any hardware run. This is a host gate only. It does not count as hardware evidence. |
| C5 | Dyncom and "FastInterp" interpreters exist. | **AUDITED:** Dyncom, FastInterp, and Dynarmic directories and implementations exist in the pinned Azahar tree. Their console suitability remains unproven. | Use Dyncom as the correctness reference and evaluate FastInterp or another interpreter only after it builds for xSDK and runs synthetic ARM tests on hardware. |
| C6 | Azahar's Vulkan renderer can be adapted onto Vulkan4Xenon. | **AUDITED:** Vulkan4Xenon compiles uncached SPIR-V on console, so the shader path is not offline-only. It still lacks compute, storage buffers, texel buffers, and geometry shaders and is a partial Vulkan 1.0 implementation. | **G3 passes only the compiler-availability question.** Graphics bring-up still begins with the software renderer; PICA shader coverage and performance remain later gates. |
| C7 | Full-speed 3DS emulation is the goal. | No evidence. Xenon cores are in-order with weak single-thread performance, and an interpreter will run far below 3DS speed. | Full speed is a **long-term, unproven target**. The JIT decision waits for **measured** interpreter throughput on hardware (Gate G11). No speed claims without real-hardware measurements. |
| C8 | Milestone 1 includes a working `default.xex`. | That depends on G2 (toolchain + XEX tool) and on a console that runs unsigned code (RGH/JTAG-class, user-owned). | Order the work so useful progress doesn't depend on G2: host libretro host, synthetic core, and portable primitives proceed in parallel with the SDK probe. A placeholder or renamed file must never be presented as `default.xex`. |
| C9 | Static linking of "a libretro core" into the host. | Several cores in one image would conflict on `retro_*` symbols, and the test core and Azahar core must coexist in test builds. | The host calls cores through a `CoreInterface` function table. Each executable links exactly one core. |
| C10 | License not mentioned. | Azahar is GPL-2.0-or-later. `libretro.h` is MIT. SDK licenses are unknown. | The repository is GPL-2.0-or-later. Verify the xSDK/Vulkan4Xenon licenses are compatible before linking them (G2/G3). Vendored files carry provenance (URL, commit, license). |
| C11 | Testing with "homebrew software". | Test content must be redistributable. Building 3DS homebrew needs an ARM toolchain whose license must be checked. | Phase 1 uses synthetic ARM instruction tests assembled in-repo (raw opcodes, generated by our own code). Third-party homebrew is used only with a verified redistributable license. Never commercial data, firmware, or keys. |
| C12 | Two-job limit. | It must also hold *across* builds (no concurrent builds), not just per command. | Build scripts export and reject `JOBS`/parallel values above 2. Ninja compile and link edges share one depth-2 pool. Run one build at a time at low priority. |

---

## 2. Architecture (target shape, adjusted as gates resolve)

```
azahar360/
  CMakeLists.txt            host + target via toolchain file
  cmake/                    toolchain files (xsdk only once G2 verified), options
  src/
    libretro_host/          environment, video, audio ring, input, paths, options, lifecycle (portable)
    platform/
      platform.h            clock, threads, files, log, audio-out, present, pad (interfaces)
      host/                 headless/test implementation (PPM/hash frame sink, WAV sink)
      xbox360/              ONLY verified xSDK calls, each cited
    common/                 endian accessors, guest-memory LE helpers, ring buffer, ini parser
    cores/test_core/        synthetic libretro core (test-only)
    cores/azahar/           libretro glue (in-tree upstream or ours, per G1)
  third_party/libretro/     libretro.h (pinned, provenance)
  external/  (gitignored)   azahar, xsdk, vulkan4xenon checkouts; pinned by scripts
  tools/build/              fetch_deps, build_host, build_xbox360 (≤2 jobs enforced)
  tests/                    CTest: unit + lifecycle + endian + (optional) qemu-ppc runs
  docs/evidence/            upstream audits with commit hashes and file:line citations
  docs/HARDWARE_TESTING.md  how the user runs the diagnostic XEX and returns logs
  README BUILDING ARCHITECTURE PROGRESS HANDOFF AGENTS LICENSE
```

Console layout (eventual): `default.xex`, `azahar360.ini`, `games/ system/ saves/ cache/ logs/`, with device roots verified from xSDK (G2).

---

## 3. Sequenced evidence gates

Each gate has the evidence required to pass. If a gate fails, the rest of the plan works around it and does not fake it.

| Gate | Question | Required evidence | If it fails |
|---|---|---|---|
| G0 | Workspace and remote state | `git ls-remote` of `dougieprishpreed/azahar360`; local dir listing | Remote has history → build on it, never force-push. Not reachable → work locally and report. |
| G1 | Azahar facts | Commit hash; actual libretro path or its absence; CPU backends present; renderers (SW/GL/VK); fastmem/virtual-memory design; C++ std & deps; LE/64-bit assumptions (counts + key files) | Write our own adapter (C1); record it |
| G2 | xSDK facts | Repo hash, license, toolchain GCC/binutils versions, C++ std/libstdc++ coverage, predefined macros (endian, pointer width), thread/file/time/pad/audio/log APIs with citations, ELF→XEX tool, build time within two jobs | Target work stops at the exact blocker; host work continues |
| G3 | Vulkan4Xenon facts | `docs/SUPPORT.md` (or equivalent) summary; shader pipeline (offline vs on-console); formats, descriptors, render passes, compute/storage support | GPU plan stays at software-render blit |
| G4 | Host libretro host works | CTest green: lifecycle, env negotiation, video/audio/input callbacks with synthetic core | Fix before anything builds on it |
| G5 | Big-endian correctness of portable code | Same tests built with a PowerPC (BE) cross GCC and run under `qemu-ppc` in WSL2, or the documented reason this isn't available | Mark endian layer "host-LE-tested only" |
| G6 | Diagnostic XEX on hardware | User runs it and returns the log file. Pad and timer readings match expectations | Iterate with user logs only |
| G7 | Azahar core on host via our frontend | Builds (≤2 jobs), interpreter-only, software renderer, runs synthetic ARM tests | Narrow to `core` subset; document |
| G8 | Azahar core on target toolchain | Compiles + links in xSDK; linker map size; static memory estimate | Port list of blockers (C++20, Boost, threads…) |
| G9 | ARM execution on hardware | Synthetic ARM test results logged on console, matching host | Debug via logs |
| G10 | First 3DS frames on hardware | SW renderer → framebuffer present; then Vulkan4Xenon path designed from G3 | Stay on SW path |
| G11 | JIT go/no-go | Measured interpreter guest-MIPS and frame time on hardware. Dynarmic-IR-to-PPC vs custom ARMv6 translator decided from data | Keep the interpreter and optimize it |

Memory budget (to be measured, not assumed): 512 MB unified. Old-3DS FCRAM 128 MB + VRAM 6 MB + DSP RAM are the minimum guest needs. Check whether Azahar allocates N3DS-sized (256 MB) FCRAM unconditionally (G1). Code cache, textures, shader cache, and file buffers are bounded and accounted for in a logged allocator report.

---

## 4. Historical foundation slice (2026-11-01): deliverables and acceptance

In scope:
1. **G0**: in-place `git init`, remote added, remote state checked, no existing remote history overwritten. `.orchestration/` is never deleted and is git-ignored.
2. **Primary-source audits (G1/G2/G3)**: bounded shallow checkouts under `external/` (gitignored), with findings recorded in `docs/evidence/*.md` with commit hashes and file:line citations. Unverified items are marked UNVERIFIED.
3. **Build system**: CMake + CTest host build. `tools/build/*` scripts enforce ≤2 jobs and low priority. Dependency fetch is pinned to recorded hashes.
4. **Portable libretro host** (`src/libretro_host/`) over a platform interface, plus a **synthetic test core** and lifecycle tests.
5. **Portable primitives with tests**: LE guest-memory accessors (host-endian aware), SPSC audio ring buffer, ini/config parser, path handling, 3DS input mapping including a virtual touch cursor clamped to the 320×240 lower screen, and a screen-layout calculator (400×240 + 320×240 → 1280×720).
6. **Big-endian check (G5)**: attempted via a PowerPC cross GCC + `qemu-ppc` in WSL2. Report the result or the reason it wasn't possible.
7. **Target attempt (G2)**: if xSDK is verified and buildable within the job ceiling, build a diagnostic `default.xex` (log to file, report pointer width/endianness/timer, read pad, clean exit), plus `docs/HARDWARE_TESTING.md`. Otherwise record an exact blocker with the error output and no XEX.
8. **Docs**: README, BUILDING, ARCHITECTURE, PROGRESS, HANDOFF, AGENTS, LICENSE (GPL-2.0-or-later), each concise and accurate.

That foundation slice kept Azahar target compilation, JIT work, a Vulkan4Xenon
renderer, performance, and game loading out of scope. Subsequent dated reports
and evidence record the later Windows gameplay and console-source work. Those
later results do not change the earlier acceptance record.

Acceptance checks:
- A clean-checkout host build plus `ctest` passes. Output is captured in the completion report.
- Every xSDK/Vulkan4Xenon/Azahar claim in the docs cites a commit hash and file path.
- No compile ever exceeded 2 jobs. Scripts reject values above 2.
- No fabricated APIs, stub SDK headers, or placeholder XEX. Target status is either a real build artifact with tool output, or an explicit blocker.
- Status reports keep compile success, host test success, and hardware validation separate. Hardware status is "not yet tested" unless the user supplies logs.
- No proprietary Nintendo/Microsoft material in the tree.
- PROGRESS.md and HANDOFF.md reflect the actual state and the next gate.
- Commit/push is done by the host after review, not by the builder.

---

## 5. Long-term goals (unproven; kept, not promised)

- A full Azahar core running on Xenon with interpreter correctness parity (G7–G9).
- Vulkan4Xenon (or direct Xenos) hardware rendering of PICA200 with persistent shader cache (after G3/G10).
- An ARM→PowerPC JIT (Dynarmic IR backend or custom translator) validated differentially against the interpreter (after G11).
- Full-speed original-3DS titles at 1× resolution on real hardware. Plausibility is unknown and will be judged from G11 measurements.
- HLE audio, saves, game browser, configuration UI, compatibility list from real hardware.
- Optional RetroArch-360 integration later. It must never block the standalone build.
