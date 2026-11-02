# Windows Retail Status

Updated: 2026-11-02. Status: **the Windows GL iteration backend reached,
rendered, moved within, and jumped in retail World 1-1. Shared target/console
XEX work remains pending.** This result is not PowerPC, xSDK, V4X, or console
hardware evidence.

## Resource Gate

The user reported that the first Windows retail run consumed 100% CPU. The prior
retail run was the builder's exec session `40439`; it was terminated with
Ctrl-C. Process checks after termination found no `azahar360_windows`, CMake,
MSBuild, compiler, or linker process.

The host reports 12 logical CPUs. Pinned upstream
`sw_rasterizer.cpp:105` created `max(hardware_concurrency, 2)` workers, so the
old Windows process could start 12 software-rasterizer workers. A mandatory
Windows launcher now creates the child suspended, assigns it and descendants to
one Job Object, enables a 20% CPU hard cap, sets BelowNormal priority, verifies
the queried job settings, resumes the same process, and waits on its handle.
The launcher sets `JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE` and fails closed if
nested job assignment fails. On failure it terminates both any assigned job
members and the root process handle; this covers a suspended root that was not
assigned.

Patch `0006-software-worker-cap.patch` changes the software rasterizer default
to two workers and allows `AZAHAR360_SOFTWARE_THREADS` values from 1 through 32.
Host validation passed with the existing `--help` executable and a nested
`cmd -> exe` fixture: hard `CpuRate=2000`, kill-on-close, three accounted
processes, one active before job close, and no processes afterward. The shorter
fixture sampled 4.55% normalized CPU across 12 logical CPUs.

The first capped full build was session `7805`. The Windows executable linked;
the existing test executables also built. The job reported 135.516 seconds
wall, 226.406 CPU seconds, 13.92% normalized CPU over 12 logical CPUs, 273
total processes, and one still active before final job close. That run failed
only because the new ExHeader byte-layout test initially lacked Boost/fmt
include-link interfaces. Later capped incremental attempts remained between
10.05% and 10.14% normalized CPU. The source dependency is now supplied, but the
test binary has not been rebuilt.

## Completed Milestones

| Milestone | Result |
|---|---|
| Azahar pin/submodules | `e3c916e41a36ae19f7daa8a98e05492873944071`; 36 recursive gitlinks initialized and matched |
| Patch preparation | Idempotent preparation script; reviewed source/BE/integration/CPU patch queue |
| Windows configure | PASS, MSVC 19.44, Windows SDK 10.0.26100, CMake 4.4, architecture `GENERIC` |
| Windows compile/link | PASS, 14,777,856-byte native PE before later source changes |
| Static core link | PASS; build uses the in-tree Azahar static overlay |
| Backend/renderer | Runtime log reports `ARM_DynCom`, `Software`, `Old 3DS` |
| Homebrew smoke | PASS; CIA install `Success`, title `0x4000000C64A00`, 120 frames |
| Retail boot | PASS to controllable World 1-1 gameplay in the labelled Windows GL section below |

The current executable SHA-256 is
`9B5075B9505A4189DE7574535741A13EBC6E12F8AD1C67A77EA05EF3C529D00F`.
The default-affinity build/test completed at 10.00% normalized job CPU and all
three CTest programs passed: portable unit tests, synthetic integration, and
the real-header byte-order test.

The 51.5 MiB link map has no Dynarmic or xbyak code symbol. Its one text match
is the diagnostic string `CPU JIT requested, but Dynarmic not available` in
`core.obj`.

## Homebrew Run

Exact results:

```text
CIA install result: Success title=0x4000000C64A00
video: 400x480 @ 60 fps, audio 32728 Hz
frames=120 elapsed_ms=3656
backend=ARM_DynCom renderer=Software model=Old 3DS
system_fps=34.567 game_fps=21.997 speed=0.578
peak_working_set=362864640 private_bytes=484786176
last_frame_hash=0x86B774434505AC55
```

The frame-hash timeline has two hashes over 120 frames. The captured
`frame-120.ppm` visibly shows `3DS TEST`, `PRESS "A" BUTTON TO BEGIN TEST`,
and `HOMEBREW OF AMERICA` on both 3DS screens.

Ignored capture:

```text
build/windows-retail/homebrew-captures/frame-120.ppm
size: 576015
sha256: B5C0F20E4B2ED56C4A7B672836ECC464533CE41646CC1A74B7D731AB2F61897A
```

## Retail Run

The 536,870,912-byte local `.3ds` was opened directly and remains read-only.
Its pre-existing header result is `NCSD`, main `NCCH`, `no_crypto=true`,
`seed_crypto=false`.

Without input, the run reached actual game frames and stopped on an A/OK prompt.
The ignored frame-900 capture visibly shows the Super Mario 3D Land logo,
`Welcome to SUPER MARIO 3D LAND!`, and an A/OK button.

```text
build/windows-retail/retail-captures/frame-900.ppm
size: 576015
sha256: B08994AB58B635594890C335F917B30F99E7CED756592A13F98167AFD24DA8C5
```

A scripted one-frame A test advanced from the first welcome screen to:

```text
build/windows-retail/retail-input-captures/frame-900.ppm
Super Mario 3D Land logo
StreetPass has been activated.
StreetPass operates automatically, even when you are not playing.
A/OK
size: 576015
sha256: 59F25312B7DA39B0E591FB049B9902EFEE21BCB2F1A8FC4765D8416381548FE4
```

The follow-up one-frame pulse did not dismiss this prompt. The source now holds
the pulse for five presented frames; it has not run under the new CPU policy.
The current objective requires entering controllable gameplay and demonstrating
player movement/jump, so even the title screen is now an intermediate milestone.

The corrected profile does not alter output. At 180 frames with a single
software worker and two-core affinity, the corrected build used 25.3 CPU
seconds (0.141 CPU-s/frame), 25.35 seconds wall, 367.03 MiB peak working set,
and 489.61 MiB private bytes. Frame 180 still matched hash
`0x914C0863F06A5E02`.

In the corrected non-overlapping profile, vertex loader plus shader time was
about 0.002 seconds per sampled interval while `ProcessTriangle`, including its
wait, was about 2.1 seconds. Software raster work dominates these boot scenes;
the earlier nested ~2.14/2.15-second pair was not an independent phase split.

## Bounded Matrix

| Run | Frames | Workers | Banding | Wall s | CPU-s/frame | Speed |
|---|---:|---:|---|---:|---:|---:|
| CPU gate | 191 | 1 | on | 30.116 | 0.158 | 0.03-0.045 late boot |
| M2 equivalent | 180 | 1 | off | 25.875 | 0.144 | 0.03-0.045 late boot |
| M3 equivalent | 180 | 1 | on | 25.720 | 0.143 | 0.03-0.045 late boot |
| M4 equivalent | 180 | 2 | on | 21.558 | 0.147 | 0.069 final sample |

M2 and M3 have identical frame-plus-hash timelines for all 180 frames; first
difference: none. At one worker, banding is effectively neutral in this boot
window. Two workers improve wall throughput by about 16%, but the build remains
far below the 0.1x navigation gate.

V1 census produced three unique fragment configurations and one 428-word
vertex program. The boot fragment configs did not exercise lighting, LUTs, fog,
proctex, or shadow; the sole vertex program uses CALL, LOOP, conditional jump,
and relative addressing. Generated GLSL files are producer bodies requiring the
upstream Vulkan prologue. Aggregate evidence is in
`docs/evidence/azahar-v4x-census.md`.

The host reassembled the producer bodies correctly and compiled all three to
SPIR-V 1.3. xost rejected all three at the first concrete V4X class:
`gl_FragCoord.zw` has no depth. A depth-varying transport is therefore the
first renderer rewrite item. The boot corpus has not yet exercised the later
bitwise/LUT/shadow limitations.

## Host Requests

1. Validate [run_with_cpu_cap.ps1](../../tools/run_with_cpu_cap.ps1) on a
   benign task. Confirm successful delayed child creation, nested Job Object
   assignment, query-backed hard `CpuRate=2000`, kill-on-close, and normalized
   accounting no greater than 20% on the host's 12 logical CPUs.
2. The host has authorized capped build/run. After the pending Opus major
   review/handoff, finish the capped test build, run only the bounded CPU
   validation, and then pursue controllable retail gameplay.
3. Host-own the WSL qemu-ppc and xSDK probes after Windows work stops.

## Windows GL Iteration Result

The portable reference built at two compile workers under the verified affinity
Job Object and passed all three CTest executables. Its 300-frame homebrew smoke
kept the prior frame-120 hash:

```text
exit=0 frames=300 wall_s=14.827 cpu_s=14.797 cpu_s_per_frame=0.0492
backend=ARM_DynCom renderer=Software model=Old 3DS
frame_120_hash=0x86B774434505AC55
```

The separate `build/windows-gl` target then linked with `glad` and
`renderer_opengl` in the map, without Dynarmic or xbyak code symbols. Portable
and GL runs used the verified default affinity mask `0xA00`: two logical CPUs
on two physical cores, BelowNormal priority, and kill-on-close. No run or build
exceeded that control.

Host-viewed G1 homebrew and G2 retail boot runs passed. A subsequent bounded
navigation run used the game's World 1 save and reached file select, the opening
cinematic, and the World 1 map. The map transition then exposed a user-path bug:
the adapter passed a path without a trailing separator to
`FileUtil::SetUserPath`, so the active save and derived directories were stored
beside the requested directory. The fix canonicalizes the first configured
path and adds the platform separator. Existing active `sdmc`, `nand`,
`sysdata`, shaders, and cheats were migrated non-destructively into a fresh
proper user root, with source and destination SHA-256 manifests. The host's
original save baseline was restored byte-for-byte.

The path-fixed GL executable is:

```text
bytes=15373824
sha256=F54ED6542EE947CFE46DA638B158600AC0808D6ADEB515944740D0B5DA94FD0B
```

At frame 4300 the run showed the `WORLD 1-1` title card. World 1-1 gameplay was
host-viewed at frame 4600. A combined in-level control/profile run then stopped
cleanly at frame 5200:

```text
input_script_sha256=5F55B2B09B11A061FBEB5FEF8E2279DBFB84950A020BCBE1313F9DB56B4B07FC
wall_s=317.208 cpu_s=315 cpu_s_per_frame=0.0606 wall_s_per_frame=0.0610
dropped_frames=0 backend=ARM_DynCom renderer=OpenGL model=Old 3DS
citra_use_hw_shader=disabled
```

Host-viewed control captures from that one run show Mario stationary through
frames 4500–4620, actual traversal and camera scroll while the left axis was
held through frames 4682–4800, and a clearly airborne Mario with a separated
shadow at frame 4880. The curated capture set and hashes are under
`build/gl-nav-s2/control-evidence/`.

The GL census is intentionally described as a broad boot, navigation, and
gameplay corpus because it was not reset at the level boundary. It contains 395
fragment configurations and 15 vertex programs over 780,614 draws. Lighting and
LUT use appeared in 232 fragment configurations, fog in 263, and TEV stage
counts reached six. Procedural texture and shadow were absent. Detailed aggregate
data is in `docs/evidence/azahar-v4x-census.md`; generated shaders and CSVs
remain in the ignored census directory.

For the last complete profiled interval around frame 5177, the game ran at
11.431 FPS / 0.191x with 24 presented frames. The interval accumulated 3,984
draws and 759,948 vertices, or about 166 draws and 31,665 vertices per presented
frame. CPU vertex work was 1.247 seconds, or about 0.0520 seconds per presented
frame. `time_gpu` was 0.061 seconds per system frame, so its rough
vertex-subtracted proxy is 0.0090 seconds. `time_remaining` was 0.026 seconds;
HLE SVC and IPC both reported 0.000. These are instrumentation proxies, not
independent wall-clock phase measurements.

The mandatory Windows goal is therefore met for the labelled GL iteration
backend only. The source now also contains the tested trailing-separator fix
needed by the shared adapter. A real xSDK-linked XEX carrying this same retail
game, full PowerPC/BE core execution, and a Vulkan4Xenon-compatible renderer
remain separate, uncompleted claims.

## Portable Regression After X2 Endian Changes

The cached Visual Studio Release tree was rebuilt after patches 0010-0016 with
the validated two-core affinity Job Object. The application and core linked,
and CTest passed 3/3, including new raw-wire checks for DSP/APT fields, native
PICA register storage, IPC headers/descriptors and Result fields, FS mode,
GSP frame/command data, HID pad data, and padded-stride frame-hash equivalence.

```text
final_build_log=build/launcher/stdout-20261102T160047437Z.log
exit=0 ctest=3/3
job_wall_s=21.462 cpu_s=23.938 normalized_system_cpu=9.29%
windows_exe_bytes=14921728
windows_exe_sha256=AF5B8C26C610B828EDC8F0430483980D3D9910B8FF3E3E1624DBA87CA8D71843
```

The unchanged 300-frame homebrew smoke also passed under the same affinity
control with software workers capped at two:

```text
log=build/launcher/stdout-20261102T160119917Z.log
exit=0 frames=300 wall_s=12.346 cpu_s=14.5 normalized_system_cpu=9.70%
backend=ARM_DynCom renderer=Software model=Old 3DS
frame_120_hash=0x86B774434505AC55
frame_300_hash=0x86B774434505AC55
dropped_frames=0
```

This is Windows little-endian regression evidence. The selected P1-P4 tests
also passed an isolated xSDK GCC 15.3 object compile and a PowerPC GCC 14
qemu-ppc run (`docs/evidence/` and host artifact
`build/host-be-layout-probe-v2`). It is not whole-core BE execution, an XEX
link, local console staging, or hardware evidence.

## Xbox XEX Source Handback

The source pass now contains a real game-capable Xbox 360 target and patch
queue 0001-0016. It reuses the shared libretro frontend and Azahar adapter,
uses GENERIC/Dyncom plus the software renderer, presents RGBA8 through an xSDK
texture/quad/resolve path, enables the truthful offline network profile, and
includes the portable BE headless runner and guarded staging scripts.

The Windows executable is separately verified as described above. The
game-capable Xbox ELF/XEX has not yet been produced: static-archive and header
results are not a full link. The next host pass must create a fresh snapshot,
verify the already-applied queue, configure and build `build/xbox360-game`,
produce `default.xex` and its manifest/map/sections, then run BE1 when practical.
Only a manifest with `variant=game`, an `XEX2` file, and a matching SHA-256 may
be staged. Hardware execution remains the user's separate result.

GSP/HID wire changes cover the selected boot/frame/input paths. CFG and the APT
shared-font header were deliberately left for BE1 evidence. The full link's
remaining unresolved-symbol, image-size, and memory classes are not yet known.
