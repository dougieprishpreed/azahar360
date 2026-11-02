# Azahar360: Next-Steps Major Review

**Date:** 2026-11-02, with one factual update pass the same day (§10).
**Reviewer:** opus-project-lead (claude-opus-5-5), at the user's request.
**Scope:** the evidence since `2026-11-01-major-direction-review.md`, the Windows GL iteration backend,
target feasibility (xSDK, BE32, V4X, memory), and the user's CPU concern.
**Method:** files only. **I ran no build, test, emulator, shader compiler or probe.** Runtime facts
come from the host's validations recorded in
`.orchestration/major-nextsteps-review-20261102-builder-checkpoint.md` and from the host's update
message.

**Evidence labels:**

- **[Run]:** a compile, test or runtime result reported by the host or builder.
- **[Source]:** what I read, with file:line.
- **[Judgment]:** my opinion.

---

## 0. Bottom line

1. **The Windows GL iteration backend is built and runs, and it has made navigation practical.**
   - The executable linked, and the host validated homebrew and a retail cold boot.
   - A host navigation run then reached file select, created a World 1 save, and entered the
     opening 3D cinematic. That run used a 5-frame A pulse every 120 frames and stopped at frame
     1954, on its wall guard.
   - **Not yet reached:** course 1-1, Mario under control, and any in-level measurement.
2. **Current stage:** continue from the game's own save through the intro to course 1-1. Then:
   - show control;
   - take **one** profiled in-level run with the census enabled.

   G1 and G2 do not need repeating.
3. **The biggest Xbox risk is CPU throughput, not the renderer [Judgment].**
   - **The CPU work in question:** interpreting the 3DS's ARM CPU (Dyncom), shading PICA vertices on
     the CPU, and HLE, all on in-order Xenon threads.
   - **What Windows GL can and cannot show:** with hardware vertex shaders off, its in-level CPU
     profile is a useful **proxy** for that retained work. It is not the same cost or the complete
     Xbox workload. Drivers, GPU submission, CPU architecture and SDK behaviour all differ.
   - **My rating:** booting on Xbox is plausible but unproven. *Full-speed playable* SM3DL with this
     architecture is unlikely.
4. **Two target-compatibility facts matter (§4).**
   - **F1:** the PICA command list is consumed as host-order `u32` from guest memory. That is a
     concrete BE source gap.
   - **F2:** the host's xSDK census was deliberately limited to Azahar's four core libraries on the
     patch 0001–0006 snapshot. Our real adapter and static overlay, and patches 0007–0009, have not
     been compiled for the target yet. The next probe should build our project's actual target and
     keep going past failures.

---

## 1. Verdict

### 1.1 What is real

| Claim | Evidence | Class |
|---|---|---|
| Real pinned Azahar `e3c916e4`, statically linked into our frontend, MSVC 19.44 | Build and runtime logs | [Run] |
| Portable reference rebuilt with the HW seam. CTest 3/3 PASS. Homebrew 300 frames; frame-120 hash `0x86B774434505AC55` unchanged | Builder checkpoint | [Run] |
| **GL executable linked** | See the GL build record below | [Run], compile/link only |
| **G1 GL homebrew PASS** | See G1 below | [Run] |
| **G2 GL retail cold boot PASS** | See G2 below | [Run] |
| **GL navigation reached file select → World 1 save → opening 3D cinematic** | See the navigation run below | [Run]. Not in-level, not control. |
| Affinity comfort launcher | `0xA00` (two physical cores), BelowNormal, kill-on-close, descendants covered | [Run] |
| Software path: graphics region dominated by raster | Exclusive vertex ≈0.002 s versus `ProcessTriangle` ≈2.1 s per sample | [Run], boot scenes only |
| Banding: hash-neutral and cost-neutral at one worker. A second worker gives about 16% wall at higher CPU | Builder matrix | [Run] |
| Selected NCCH/ExHeader structs are BE32-correct (qemu-ppc) and compile under xSDK GCC 15.3 | Host BE probe | [Run], narrow |
| xSDK configure passes. Core-dependency build stops at 255/1288 on LibreSSL `syslog.h` | Host census | [Run], declared narrow scope |
| Boot fragment shaders: GLSL→SPIR-V passes; xost refuses depth (class 1), then `textureSize` (class 2) | Host V2/V3 | [Run], compiler only |

**GL build record:**

- 15,369,728 bytes, SHA-256 `85C573816329FC0737C3F26814BE1362919EFB6D33B045704EB0292BC90CAC97`.
- The linker map contains `glad` and `renderer_opengl`.
- The manifest is written only after a successful link.
- No raw terminal exit code was observed, because the session could not be attached.

**G1, homebrew:**

- 300 frames, 6.804 s, 6.58 CPU-s, 0.0219 CPU-s/frame, 0 dropped.
- Host-viewed 3DS TEST on both screens.
- Log: OpenGL, ARM_DynCom, Old 3DS, hardware shaders disabled.

**G2, retail cold boot:**

- 900 frames, 22.280 s, 19.8 CPU-s, 0.022 CPU-s/frame, 0 dropped.
- Host-viewed the welcome A/OK screen.
- Post-startup menu ran at about 59–60 FPS **paced**.

**Navigation run:**

- Captures: frame 1200 file select / New Game; frame 1500 World 1 save; frame 1954 stormy-castle
  cinematic.
- Late cinematic samples: about 0.29–0.30x speed, about 0.059 CPU-s/frame.

**What these runs are not:**

- G1 and G2 were paced and ran without the profile flag, so they are **not** maximum throughput.
- The GL vendor, renderer and version strings were not logged, so they are unknown.
- GL private memory (about 855–867 MB) includes the driver and says nothing about the console budget.

### 1.2 What cost more than it returned (owned)

- **Raster banding (patch 0008).**
  - I proposed it. It measured neutral, yet it is default ON on a hot upstream path
    (`docs/BUILDING.md:202`, `ARCHITECTURE.md:147-149`).
  - **[Judgment]** Restore the upstream default at the next portable rebuild that happens anyway.
    Invest nothing more in it.
- **Navigating at 0.03x on the portable build.** W1 fired correctly. Don't navigate with the portable
  build again.
- **Status sprawl.** Several overlapping status documents exist, and parts are stale.
  `2026-11-01-windows-retail.md` still describes the 20% cap. Keep **one** current status file,
  `docs/reports/2026-11-01-windows-retail-status.md`, updated at milestone ends. Write no further
  report sets.
- **The interrupted GL build.** It was stopped once because the `/MP` dispatcher `cl.exe` was counted
  as a third job. One dispatcher plus two compiling `cl.exe` processes is two workers.

### 1.3 Xbox risks, ranked

| # | Risk | State |
|---|---|---|
| R1 | **Xenon CPU throughput** for Dyncom, CPU vertex shading and HLE in-level | Unmeasured. Windows GL gives only a proxy (§3). No PowerPC JIT exists. |
| R2 | **Big-endian breadth of the whole core** | One concrete source gap (F1). Breadth unknown. A BE boot could fail earlier, elsewhere. |
| R3 | **Memory** | 480 MiB − 266.5 MiB guest arrays = 213.5 MiB **before** image, runtime, renderer and heap. No target peak measured. |
| R4 | **V4X fragment adaptation, in-level** | Two boot classes known. LUT, fog, shadow and proctex untested. |
| R5 | **xSDK dependency graph** | First core-dependency blocker is small. xSDK has pthreads, `std::thread` and BSD sockets (`external/xsdk/docs/PARITY.md:58-60,175`). The real overlay is uncompiled, and no XEX has been linked. |

### 1.4 Is the GL backend proportionate?

**Yes, and it has already paid off.**

- The software build ran retail boot at 0.03–0.045x. The GL build reached the intro cinematic
  within a 60 s guarded run.
- It stays reversible and labelled:
  - default-OFF;
  - its own tree and executable;
  - `PUBLIC ENABLE_OPENGL` plus an adapter guard (`CMakeLists.txt:214-223`,
    `azahar_adapter.cpp:18-20`).
- The portable reference still builds and passes CTest.
- **What would conceal target infeasibility:** quoting GL or JIT speeds as Xbox indicators, or letting
  the portable build rot. The labelling rules and the portable CTest plus smoke at each portable
  rebuild prevent both.

### 1.5 Other backend changes, and the bounded fallback

| Change | Windows effect | Xbox honesty |
|---|---|---|
| `use_hw_shader=enabled` | Removes CPU vertex cost | Hides that cost. Already authorized as a recorded fallback under the thresholds. Measure with it **off**. |
| More comfort budget for navigation-only runs | Faster wall time | Neutral if worker configuration is controlled. **This is the user's call**, as part of their resource constraint. |
| Dynarmic as a labelled, navigation-only Windows tree | Large speedup | Conceals R1 if any number from it is quoted. A lead-level option, not dispatched. It never replaces Dyncom for measurement. |
| Stock Vulkan on Windows; more software-raster work | n/a | No V4X value / no longer relevant. Don't. |
| PowerPC JIT | n/a | A large new scope. **Needs a user decision.** |

**Ladder at a 3D scene.** The late cinematic ran at about 0.29–0.30x, borderline against the existing
0.3x threshold. That does not by itself force a fallback, and other 3D scenes may differ. Use
`use_hw_shader=enabled` only when **both** of these hold:

- a 3D scene runs below 0.3x;
- a save-to-course attempt projects to more than 20 min of wall time.

Unattended scripted segments chained through game saves are fine at any speed within the comfort
ceiling. If GL with hardware shaders is still below 0.2x, stop and report.

---

## 2. Milestones, next steps and gates

### 2.1 Order

| Order | Milestone | Owner |
|---|---|---|
| **M1 (now)** | **Windows controllable gameplay (GL iteration label)**, plus one in-level profile and census from the same save | Builder, or the host until the builder is available |
| **M2** (redefined in §11) | **Game-capable console XEX, linked and staged locally:** keep-going static-archive census of our real target → library-level fixes → Xbox 360 `Platform` and entry → full executable link with `elf2xex` → local stage. A static archive alone does **not** satisfy M2. Brief: `.orchestration/console-xex-stage-brief.md`. | Builder for source and CMake; host for WSL runs, qemu and staging |
| **M3** | **V4X paired-stage proof**, compiler only: boot corpus, then the M1 in-level corpus | Host |
| **M4** | **Console probe** of memory, Dyncom throughput and one frame hash. It now comes from the user running the staged M2 XEX, whose log carries these. | User hardware, after M2 staging |
| Later | BE whole-core run (powerpc-linux plus qemu-ppc); FCRAM sizing; renderer design | Host / builder |

**Why gameplay is first:**

- It is the user's outcome.
- M1's in-level profile and census inform M2–M4.
- M3 is host-only and fits between builder runs.

**Why renderer design waits for M4 as well as M3 [Judgment]:** if Xenon CPU throughput is far short,
a GPU renderer does not change the Xbox answer.

### 2.2 Next concrete steps

S1 is done: the build linked, the map was checked, and G1 and G2 passed. The remaining steps:

**S2: continue navigation from the existing save.**

- Work on a SHA-256-backed copy of the host's navigation user directory
  (`build/host-gl-nav/user`), so the baseline is preserved.
- Pass the intro cinematic, then the World 1 map, then course 1-1. Use held-input scripts of
  5–15 frames, chain through the game's saves, and back up each new save.
- Apply the §1.5 ladder only by threshold.

**S3: in-level evidence from one save baseline.**

- **Control:** about six captures from equal-length no-input, held-stick and held-jump segments,
  viewed by the host.
- **One** unthrottled run of about 600 frames, with these settings:
  - `AZAHAR360_PROFILE=1`;
  - `AZAHAR360_CENSUS=<ignored build path>`;
  - `use_hw_shader=disabled`.
- **Report from that run:**
  - CPU-s/frame and wall-s/frame;
  - `time_remaining`, `vertex_ns`, `time_gpu` minus vertex time, and HLE time, **all labelled as
    proxies**;
  - counts;
  - census aggregates. The census hooks sit in shared `PicaCore` draw entries (patch 0009), so a
    non-empty census confirms they fire under GL.
- **Not gates:**
  - missing GL vendor strings;
  - optional exact frame-180 counters.

  Neither forces a rebuild.

**S4: update the single status file once**, at the end of S3 or at the blocker.

### 2.3 Gates

| Gate | Input | Pass | Fail |
|---|---|---|---|
| **GW: Windows speed** | In-level and 3D scenes, GL, `hw_shader` off | Navigation projects within budget: continue | §1.5 ladder. Below 0.2x with `hw_shader` on: stop and report. |
| **GX: target build** | M2 keep-going matrix on the real target, then XEX link | Library- or config-level fixes only: fix them, then attempt a full XEX link | Network stack dominates: propose a reviewed no-network service profile. **Any need for invented SDK declarations: stop.** |
| **GV: renderer viability** | M3 boot paired result, plus in-level corpus classes | A small mechanical set: plan a Xenos fragment profile, prototyped in the Windows exe on desktop Vulkan restricted to the V4X subset | Non-mechanical classes (§5.3): pause and reassess with the user |
| **GC: console CPU** | M4 Xenon throughput versus the in-level need from S3 | Within a small factor: pursue renderer plus CPU work | Far short: Xbox playability needs a PowerPC JIT, **a user scope decision** |

### 2.4 Wait and drop

**Wait:**

- renderer design;
- PICA vertex-program translation;
- desktop-Vulkan V4X-subset prototype (until GV);
- FCRAM sizing;
- BE whole-core run (after M1);
- Dynarmic;
- audio;
- savestates;
- UI.

**Drop as requirements:**

- repeating G1/G2;
- the portable parity run;
- G3 as a gate;
- banding and thread work;
- `--record-input`;
- new instrumentation;
- GL vendor-string logging as a gate;
- 60 s, replay or savestate gates;
- new report sets.

**Not user requirements:** earlier lead restrictions such as "no JIT this pass" are scope sequencing,
not user requirements. Routine changes already authorized under the current briefs need no new manual
approval.

### 2.5 Resource rule

At most two **compiling or linking worker** processes at once. One `/MP` dispatcher plus two
compiling `cl.exe` processes is compliant. Don't clean, reconfigure from scratch or restart a
healthy incremental tree speculatively.

---

## 3. The CPU concern

### 3.1 What has been measured

**Software path (portable, two-CPU affinity, one worker), retail boot [Run]:**

- 0.141–0.158 CPU-s/frame, observed at about 8.32% of the 12-CPU machine on average.
- That average is consistent with mostly serialized main-thread and worker execution, but it does
  not prove that all the work is serialized.
- **Within the measured graphics region,** raster dominated vertex (≈2.1 s versus ≈0.002 s per
  sample). That is graphics dominance in these boot scenes. It is not a whole-process CPU breakdown.

**GL path [Run]:**

- **Static menus, paced:** about 0.022 CPU-s/frame.
- **Late 3D cinematic:** about 0.059 CPU-s/frame at about 0.29–0.30x.
  - Reported `time_gpu` was about 0.033–0.034 s and `time_remaining` about 0.022 s per frame.
  - **[Judgment]** That suggests the main thread is the limit, with the graphics path (CPU vertex
    shading plus GL submission) the larger share and the emulated-CPU proxy (`time_remaining`) the
    smaller.
  - The profile flag was off, so the vertex versus submission split is unknown.

**These numbers are not like-for-like.** Paced GL menu numbers and the software cold-boot window are
different scenes and modes. **I make no numeric speedup claim.** The qualitative point stands: the GL
build navigates at practical speed, and the software build did not.

### 3.2 Fair comparison with your native ports

Your ports (Spire360, Balatro360, Cuphead360) run game logic **once**, natively, and the GPU draws.
They share the frontend and core structure, and use a different graphics backend per platform.

**The GL backend is that same pattern applied here.** The difference is the workload. Azahar360
interprets foreign hardware three times over:

1. ARM11 instructions;
2. PICA vertex programs;
3. PICA fixed-function pixels.

- **On Windows,** GL removes the third.
- **On Xbox,** a V4X fragment renderer would remove the third. The first two remain unless a
  PowerPC JIT is written.

"100% of a Ryzen for 9 FPS" was waste, and you were right to object. "As cheap as a native port" is
not achievable for this design.

### 3.3 Telling real work removed from comfort limits

- **Use CPU-seconds per emulated frame,** meaning job or process CPU divided by presented frames.
  Don't use utilisation percent.
- **Compare like with like:** the same scene, the same worker configuration and the same affinity
  mask, unthrottled when measuring throughput.
- **Affinity is not a computational optimisation by itself, but it can change work per frame.**
  - Worker contention, cache behaviour and scheduling all respond to it. The original 12 contending
    workers versus 1–2 workers is the example.
  - So control the worker count and affinity, and don't attribute differences to the renderer unless
    those are fixed.
  - A hard rate cap additionally stretches wall time.
- **No benchmark project is needed.** Use the existing software boot numbers plus one in-level GL run
  (S3). If the user later wants a like-for-like software-versus-GL figure, it takes one unthrottled
  GL boot run over the same 180-frame window with the same worker setting. That run is optional, not
  a gate.
- **GPU time is not counted in CPU-seconds.** That is the intended effect: pixels belong on the GPU.

**The ceiling is a comfort control, not an architectural fix.** The fixes are:

- pixels on the GPU (GL now, V4X later);
- less interpretation (a JIT, which on Windows is only a navigation option, and on Xbox would be new
  scope).

---

## 4. Target compatibility: code findings (dated 2026-11-02)

These come from source inspection. Fixes the host already made are not repeated: callback ABI,
`::GetProcAddress` hiding, binding restoration, and the pre-glad `glGetError` crash.

| # | Location | Finding | Impact | Confidence |
|---|---|---|---|---|
| **F1** | `external/azahar/src/video_core/pica/pica_core.h:169-180` (`const u32* head`, `Reset`); consumers in `pica_core.cpp:294-295, 333-334, 352, 357, 1266-1267, 1276`; resets at `:266, 623, 1224, 1248`; deserialization at `:1293-1294` | The PICA command list is a raw `const u32*` into guest physical memory, and its words are consumed in host byte order. By contrast, CPU-side guest reads use `Read<u32_le>` (`core/memory.cpp:1062-1064`). | **A concrete BE source gap.** On a BE host these command words would be misread. It is **not** a runtime-observed failure, and not proven to be the first failure. A BE boot could hit earlier issues elsewhere. Other raw-pointer consumers of guest memory (vertex and index arrays, textures, HLE buffers) were not audited. It disproves "BE-safe by construction" for the frame path. | High (F1); breadth unknown |
| **F2** (corrected) | `.orchestration/run-xsdk-census.sh:40-42` (`--target citra_common citra_core audio_core video_core`), `census-integration-glue.cmake` | The census was an **intentionally narrow** core-dependency build of the immutable patch 0001–0006 snapshot, with the project's feature restrictions and the real robin-map alias. It did not claim overlay success. The real project adapter and static overlay (`CMakeLists.txt:198-258`) and patches 0007–0009 have **not** been compiled for the target, and the build stopped at its first error. | The next probe should configure **our project** with the xSDK toolchain and `AZAHAR360_WITH_AZAHAR=ON`, build `azahar360_azahar`, and keep going (`ninja -k 0`, two jobs) to enumerate independent failures. A static archive is not an executable: a **real XEX link** is a separate step, and it is what exposes unresolved symbols such as possible `libatomic` calls. | High |
| **F3** | `externals/CMakeLists.txt:328-342, 370-371`; `core/CMakeLists.txt:513`; `libressl/include/compat/syslog.h:6-8`; `libressl/CMakeLists.txt:250,255`; `crypto/cryptlib.c:121, 345-353` | LibreSSL is a **hard** core dependency: `citra_core` links `httplib`, which links OpenSSL libraries, regardless of `ENABLE_WEB_SERVICE`. The shim calls `include_next <syslog.h>` on every non-`_WIN32` platform, although LibreSSL probes `HAVE_SYSLOG` and already supplies `syslog_r` declarations and `LOG_*` constants for `_WIN32`. | A small **library portability patch**: guard `include_next` on `HAVE_SYSLOG` and provide the `LOG_*` constants otherwise. It is not a fake SDK header. It lives in a submodule, so check whether `prepare_azahar` can apply it (not inspected). | High (source); untested |
| F4 | Patch 0007 `video_core/profile.h`: `std::atomic<u64>`, compiled unconditionally | 64-bit atomics on 32-bit PowerPC may lower to `libatomic` calls. I found no `libatomic` in the xSDK docs. | It may only appear at **XEX link**, not at archive build. If so, use 32-bit counters or a target guard. | Medium (hypothesis) |
| F5 | `frontend.cpp:774-775` versus `citra_libretro.cpp:577,591` | `SET_HW_SHARED_CONTEXT` arrives before `SET_HW_RENDER`, so the frontend returns `false`. The core ignores the result (`environment.cpp:49-51`). | Harmless. Fix only during a rebuild that happens anyway. | Low impact |
| F6 | `frontend.cpp:1003-1008` | Non-readback hardware frames store dimensions without pixels. | Latent only. | Low impact |
| F7 | `windows_gl.cpp:329-426` | About 11 `glGet*` calls plus restores on every frame, even headless with no readback. | Small CPU-s/frame noise. Return early when headless and not reading back, during a rebuild that happens anyway. | Low impact |
| F8 | `windows_gl.cpp:7` | Platform code uses Azahar's `glad` table. | Acceptable: same context, and the core reloads it in `context_reset` (`citra_libretro.cpp:453-456`). | Low impact |

**Sound by inspection, and now consistent with G1, G2 and the navigation run:**

- Context lifecycle order (`frontend.cpp:229-264, 346-396`).
- `RETRO_HW_FRAME_BUFFER_VALID` is never dereferenced (`:975`).
- The power-on check after load (`windows_main.cpp:404-411`).
- 0×0 duplicate skipping (`windows_gl.cpp:312-319`).
- GDI painting suppressed in hardware mode (`windows_platform.cpp:85-92`).
- Windows and GL types confined to `platform/windows`.

**Architecture note [Judgment]:** the `HardwareVideo` seam is a Windows convenience. The Xbox renderer
will likely be an in-core, profile-restricted renderer rather than a libretro hardware-render
negotiation. Don't count the seam as Xbox progress.

**BE route [Judgment]:** BE guest execution does not require the xSDK port.

- **How:** the root-free `powerpc-linux-gnu` GCC 14 toolchain (`docs/BUILDING.md:36-71`) can
  cross-build our headless `HostPlatform` plus the core against glibc, which has `syslog`, and run a
  homebrew boot under qemu-ppc.
- **Result to expect:** the first real BE failure, whatever it is. F1 is a likely candidate, not a
  prediction.
- **When:** after M1 frees the build slot.

---

## 5. Vulkan4Xenon

### 5.1 Status

**Boot corpus [Run]:** three fragment configurations and one 428-word vertex program using `CALL`,
`LOOP`, `JMP` and relative addressing. The corpus has no lighting, LUTs, fog, proctex or shadow.

| Class | Rejection | Where it comes from [Source] | Possible fix |
|---|---|---|---|
| **1** | `gl_FragCoord.zw` has no depth | `glsl_fs_shader_gen.cpp:208-214` | Carry z,w as a varying and write `gl_FragDepth`. V4X supports `gl_FragDepth` writes (`SUPPORT.md:116,125`). |
| **2** | `textureSize` as `OpImageQuerySizeLod` (reason 487) | `:1476, 1488, 1541, 1717, 1741` | Per-unit size uniforms |

- Both look mechanical [Judgment].
- Writing `gl_FragDepth` usually costs early-Z. That is a performance note for later.
- Integer `gl_FragCoord` uses (`:848`, `:1257`) are a likely next class in configurations the boot
  corpus did not reach.

### 5.2 The smallest honest next proof (M3, host, compiler only)

**E1: paired stages.**

- Do not translate the PICA vertex program.
- Pair Azahar's own `use_hw_shader=false` pass-through vertex shader, plus a z,w output at location 8,
  with the three boot fragment shaders carrying both adaptations.
- Run glslang then xost on both stages, and check the stage interface: locations, types and
  interpolation.
- Result: pass, or the next named class. No rendering claim.

**E2: in-level corpus.** Use the S3 census, with the same adaptations applied mechanically. Report the
classes and counts.

**The in-level corpus is required before any renderer design.** The boot corpus does not exercise LUT
texel buffers, bitwise shadow decode, integer uniforms or the c252 constant limit
(`SUPPORT.md:194-198`).

**E3 (later, console):** one captured draw rendered through V4X and compared with the GL capture.

### 5.3 What should stop or redirect V4X effort

**Stop or redirect if:**

- in-level configurations need features with no float-only or texture-LUT rewrite;
- more than a handful of classes remain after the two fixes;
- GC shows Xenon CPU throughput is far short, so renderer work cannot change the Xbox outcome.

**Positive signal:** a small mechanical set. Then add a Xenos profile in `Pica::Shader::Profile`
(`shader/generator/profile.h:26-51`) and prototype it on Windows desktop Vulkan restricted to the
V4X subset.

---

## 6. Confidence and staged plan

These are judgments. No dates and no FPS promises.

| Outcome | Confidence | Main unknowns |
|---|---|---|
| **Windows controllable SM3DL** (GL iteration) | **High.** The intro cinematic is already reached at a practical speed. | In-level speed under two CPUs; course entry and control |
| Real project target compiles to an xSDK static archive | **Medium** | Overlay, adapter and patches 0007–0009 uncompiled; LibreSSL; remaining matrix |
| Full XEX link | **Medium-low** | Unresolved symbols (for example `libatomic`), image size |
| Homebrew boots and renders on Xbox | **Medium-low** | BE breadth (F1 shows it is non-zero), memory, user console runs |
| SM3DL reaches title or in-level on Xbox | **Low-medium** | All of the above, plus in-level memory and BE surface |
| **Playable SM3DL on Xbox** | **Low** | R1. A V4X renderer is necessary but not sufficient. |

**Staged plan:**

1. **Stage A: Windows gameplay** (M1, in progress).
2. **Stage B: target truth.**
   - M2: real-target keep-going compile, then XEX link.
   - BE1: qemu execution.
   - M3: shader proofs.
3. **Stage C: console reality** (M4, user hardware). Then a **decision with the user**, choosing
   among:
   - an Xbox "boots and runs slowly" result;
   - lighter 3DS titles;
   - funding PowerPC JIT research, which is new scope.
4. **Stage D: renderer**, only if Stage C allows it.

**Optional earlier R1 signal (user's choice, not a gate):** a tiny interpreter-loop timing added to the
existing diagnostic XEX and run on Windows and on console. It is a proxy only, never to be quoted as
Dyncom throughput.

---

## 7. Keep / change / defer / stop

| Keep | Change | Defer | Stop |
|---|---|---|---|
| GL iteration backend (labelled; `hw_shader` off for measurement); portable reference plus CTest plus smoke at portable rebuilds; patch queue; affinity launcher; claim separation; profile and census hooks | Banding default back to upstream at the next portable rebuild; the next xSDK probe on our real target with keep-going, then an XEX link; LibreSSL as a library patch; one status file; `/MP` worker counting | Renderer design (until GV and GC); PICA vertex translation; FCRAM; BE1 (after M1); Dynarmic (lead-level, navigation-only); audio, UI, savestates | Software raster optimisation; portable navigation; repeating G1/G2; parity as a requirement; new instrumentation; quoting Windows speeds as Xbox indicators |

---

## 8. What I did not inspect

- **Windows code and scripts:**
  - HW-seam test sources;
  - most of `windows_platform.cpp`;
  - the launcher and build scripts beyond targeted searches;
  - `prepare_azahar.*`, including whether it can patch inside submodules.
- **Patches and Azahar sources:**
  - patch bodies beyond their headers;
  - Azahar's vertex loader, texture decoders and HLE buffers, for further BE sites.
- **Host artifacts:**
  - the raw stdout logs under `build/launcher/` (I relied on the host's summaries);
  - census CSVs and shader artifacts.
- **Documents:** the xSDK memory section beyond Codex's correction; V4X `SUPPORT.md` beyond targeted
  searches.

---

## 9. Answer for the user

**Where things stand.**

- The Windows OpenGL build works.
- The homebrew test and a retail cold boot both pass.
- A short scripted run reached the file-select menu, created a World 1 save, and entered the opening
  cinematic. There it ran at about 0.3x, while using roughly one CPU's worth of time.

**Next.**

1. Continue from that save through the intro to course 1-1.
2. Show Mario standing still, moving and jumping.
3. Take one profiled in-level run with the shader census.

After that:

- Build our *actual* core target with the Xbox SDK, reporting every failure in one pass, and fix the
  small LibreSSL issue at library level.
- Attempt a real XEX link.
- Run the two-fix shader proof on the host.
- Run a console probe on your hardware.

Renderer design waits for those results.

**CPU.** You were right that 100% of the machine at about 9 FPS was waste.

- **Where the cost was:** in the software graphics path, mostly pixel drawing. Moving that to the GPU
  is what made navigation practical, the same pattern as your other ports.
- **What the ceiling does:** it keeps your PC usable. It isn't the fix.
- **How to measure progress:** CPU-seconds per emulated frame on the same scene, with the same
  worker setup.
- **What remains:** an emulator still has to interpret the 3DS's CPU and vertex programs.
  - On Windows that is affordable.
  - On Xbox 360 it is the hardest problem. Booting there is plausible, but playable speed is unlikely
    without a PowerPC JIT. That would be a new scope decision for you, once console numbers exist.

---

## 10. What this update changed, and what remains unproven

**Changed:**

- **New evidence incorporated:**
  - the GL link artifact (size, SHA-256, map);
  - G1 and G2 PASS, both paced with no profile flag;
  - the host navigation run to file select, World 1 save and the opening cinematic;
  - the builder's termination on HTTP 429 (no substitution).
- **Next steps re-based:** they now start at navigating from the existing save. G1/G2 are not repeated,
  and missing vendor strings or frame-180 counters are not gates.
- **F2 corrected:** the census was an intentionally narrow four-library core-dependency build of the
  patch 0001–0006 snapshot, not a default-target build. The accurate gap is that our real
  adapter/overlay and patches 0007–0009 are uncompiled for the target. The next probe should use the
  actual project target and keep going.
- **Archive build and XEX link separated.**
- **F1 re-cited** with the actual consumer lines, and framed as a concrete source gap, not an observed
  or first failure.
- **Claims qualified:**
  - GL's CPU work is a *proxy* for retained Xbox work.
  - `time_remaining` is a proxy.
  - Affinity can change work per frame.
  - Raster dominance applies to the measured graphics region only.
  - 8.32% is an observed average.
  - No cross-scene numeric speedup claim.
- **Restriction framing corrected:** earlier lead restrictions are no longer presented as user
  requirements. A PowerPC JIT is flagged as a user scope decision.

**Still unproven:**

- course 1-1, player control and any in-level performance;
- every item of §11;
- GL vendor, renderer and version;
- any xSDK compile of our overlay;
- any XEX link;
- BE whole-core execution;
- V4X paired-stage acceptance and in-level shader classes;
- memory fit;
- any console run.

---

## 11. Scope amendment: a staged console XEX is now a required outcome

**Date:** 2026-11-02.
**Source:** `.orchestration/goal-scope-20261102-console-xex.md`.
**Plan:** `.orchestration/console-xex-stage-brief.md`.

The user expanded the goal. Successfully building a **game-capable console XEX** and **staging it
locally**, for the user to copy to their Xbox 360 and test the same retail game, is now required. It is
no longer only "future compatibility." The existing foundation diagnostic XEX does not count: it links
self-tests (`src/platform/xbox360/diagnostic.cpp`) and loads no core, ROM or frame.

### What changes in this review

**M2 now means the following,** in order, with each step a separate claim:

1. a keep-going static-archive census of our real `azahar360_azahar` target;
2. library-level fixes, including the LibreSSL `syslog.h` patch and support for patches inside
   submodules;
3. the PICA command-list little-endian patch (F1);
4. a new Xbox 360 `Platform` and entry using only pinned SDK APIs, with the frame presented through
   the SDK's GPU, as a texture drawn on a quad and resolved into the present buffer;
5. **a full executable link through `xsdk_add_xex`/`elf2xex`**;
6. **local staging** in ignored `build/console-stage/Azahar360/`, with a placeholder config, copy
   and launch instructions, a manifest, hashes and stated limitations.

A static archive building is an intermediate step, not M2.

**The renderer is not a prerequisite.** The XEX uses the same GENERIC, Dyncom and software baseline.

- Presenting the CPU frame with the SDK's GPU is distinct from PICA hardware acceleration.
- A V4X renderer stays a later milestone.
- The §2.3 gates GV (renderer viability) and GC (console CPU) and "renderer waits" govern renderer
  and JIT work only. **They do not block building or staging this XEX.**

**The "ready for console test" claim needs a target-meaningful test first:**

- a big-endian powerpc-linux build under qemu-ppc;
- the user's homebrew run to frame 120;
- that frame's hash matching the Windows portable hash `0x86B774434505AC55`.

Without the match, the stage may still be produced as a real, linked build. It is labelled "linked
and staged, BE-unverified", with the exact failure stated. A misleading test stub is never staged.

**The console probe (M4) becomes the user's run of the staged XEX.** Its log carries memory, runtime,
speed and frame hashes.

**Sequencing:** the active Windows assignment (intro, course 1-1, control, one profile and census)
continues unchanged. The XEX slot starts at its handback or at a recorded Windows blocker. Lease
handoffs between Windows work and host WSL builds are explicit.

### One fact relevant to R1

The pinned xSDK documents an executable `.jit` image section with `xsdk_jit_pool` and
`xsdk_code_flush` (`external/xsdk/docs/GUIDE.md:345-365`). So a PowerPC JIT is not ruled out by the
platform. Writing one is still new scope that needs a user decision. It is not part of this XEX.

### Separate claims, unchanged rule

- Windows gameplay;
- static-archive build;
- XEX link;
- BE result under qemu;
- local staging;
- an actual console launch, which only the user performs;
- target GPU acceleration;
- playable performance.

**This report makes no hardware claim.** Expected console speed with the software renderer is far
below playable [Judgment].
