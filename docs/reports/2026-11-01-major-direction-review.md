# Azahar360: Major Direction Review

Date: 2026-11-01. Reviewer: opus-project-lead (claude-opus-5-5), fresh context, at the user's request.
Scope: the Windows retail phase so far, the user's CPU concern, and the next steps toward controllable
retail gameplay that stays compatible with xSDK and Vulkan4Xenon (V4X).
Method: read-only. **I ran no builds, emulator runs or tools.** Runtime numbers come from the builder's
status report and Codex's host observations. Source claims cite the pinned trees: Azahar `e3c916e4`,
V4X and xSDK under `external/`.
Labels: **[Fact]** means source or log evidence. **[Judgment]** means my opinion. **[Experiment]** means it
can only be settled by running something.

---

## 1. Verdict

**The phase achieved something real.** The actual Azahar core, statically linked into our own frontend,
boots a retail 3DS title natively on Windows. That is the first real contact with the emulator, and it
came quickly.

**The direction needs correcting in three ways. I wrote the plan and the delta that caused the
problems, so this is my correction.**

1. **The user's CPU complaint is valid. The 20% cap hides the waste; it does not remove it.** The source
   shows a likely cause that is cheap to measure and probably cheap to fix (§2). The right metric is
   CPU-seconds per emulated frame, not utilisation percent.
2. **"Shared source" was read too literally as "identical backend on Windows."** The interpreter plus
   software-renderer build is the right *portable reference*. It must keep building and booting.
   Making it the *only* way the Windows exe may reach gameplay, and declaring "speed is not a goal,"
   was a mistake. On Windows, speed is iteration time and the user's comfort. Per-frame cost is also
   the first real feasibility signal for the Xbox.
3. **The unsent gameplay delta added gates nobody asked for.** These were 60 emulated seconds, a
   second-run reproducibility gate, savestate machinery and a broad no-hardware-renderer ban. I
   withdraw them (§8). Two items were deferred twice and are part of the user's actual goal ("compatible
   with the eventual xSDK and vulkan4xenon build"): the xSDK compile census and an actual V4X shader
   census. They must now run in parallel instead of slipping again.

**Feasibility, stated plainly [Judgment]:** what we have does not suggest a software-rendered 3D title
will run at full speed on Xenon, even after fixes. A hardware path through V4X looks possible only with
substantial adaptation (§6): CPU vertex shading plus a rewritten fragment generator and resource model.
Nothing measured so far proves or disproves Xbox viability. The measurements in §9 are what start to
answer it.

---

## 2. The CPU concern: what "100% CPU at ~9 FPS" does and doesn't tell us

### What the source shows

- **[Fact] What "GPU time" covers.** PerfStats `time_gpu` is wall time inside `gpu.Execute(command)`
  for each GSP command (`core/hle/service/gsp/gsp_gpu.cpp:871-873`, `core/perf_stats.cpp:69-75,
  160-162`). In the software configuration that covers:
  - PICA command-list processing;
  - vertex loading and **interpreted PICA vertex shading**;
  - clipping and **rasterisation, including the main thread waiting for workers**;
  - DisplayTransfer, TextureCopy and MemoryFill.

  So "GPU ≈ 0.09–0.10 s of a ~0.11 s frame" means the main emulation thread spends ~85–90% of its time
  in that whole software graphics path. It does **not** isolate raster cost, and it says nothing
  about the physical GPU. `time_remaining`, the rest of the frame minus SVC and swap, is where Dyncom's
  ARM execution sits. That puts ARM at roughly 10–15% of the main thread in these boot scenes.
- **[Fact] How rasterisation is parallelised.**
  - The software rasterizer queues **one task per scanline of every triangle**
    (`video_core/renderer_software/sw_rasterizer.cpp:328-492`). Each scanline loop walks the triangle's
    whole bounding-box width with edge tests.
  - It then calls `WaitForRequests()` **once per triangle** (`:494`).
  - Each task is a heap-allocated `UniqueFunction`. It passes through one mutex-protected queue and
    wakes a worker with `notify_one` (`common/thread_worker.h:84-91`).
  - The waiter blocks on a second condition variable (`:93-103`).
  - Upstream starts `max(hardware_concurrency(), 2)` workers, which is 12 here. Patch 0006 lowers the
    default to 2.
- **[Judgment] What that implies.** 3DS scenes are mostly small triangles. With 12 workers, that
  design spends much of its CPU on queueing, waking and context switching rather than pixels. If
  100% of 12 logical CPUs bought 9 frames per second, that is up to ~1.3 CPU-seconds per emulated
  frame. That is roughly 80 CPU-seconds per second at full speed, which no plausible amount of *real*
  work in a 400×240 software rasteriser explains. Most of it is almost certainly overhead. This is a
  hypothesis, and it is cheap to test.

### What the number cannot show

- How CPU time splits between the vertex interpreter, scan conversion and synchronisation.
- In-level cost. Every number so far comes from logo and setup screens.
- Throughput on GCC/PowerPC. **[Fact]** Under MSVC, Dyncom uses its switch-dispatch fallback. GCC and
  the xSDK build use computed goto (`core/arm/dyncom/arm_dyncom_interpreter.cpp:974-990, 1421`).
  Windows Dyncom timings therefore understate what the GCC dispatch would do on the same CPU, and they
  cannot be extrapolated to Xenon.
- Physical GPU load, because nothing uses the GTX 1660 yet.

### Short bounded measurements that decide it

All runs are short, use a fixed frame count and a comfort ceiling no higher than today's, and never
overlap a build.

1. **Instrumentation patch (env-gated, behaviour-neutral):**
   - per stats interval: draws, triangles, vertices shaded and pixels tested;
   - main-thread time in vertex processing versus in `ProcessTriangle`, including the wait;
   - process CPU time from `GetProcessTimes`, giving **CPU-seconds per emulated frame**.
2. **Worker matrix on identical frames:** homebrew to 300 frames, then a retail cold boot to 900 frames,
   with 1 versus 2 workers. If CPU-s/frame falls sharply as workers drop while fps barely changes, the
   cost was synchronisation.
3. **One cheap portable fix, behind a toggle in the same binary:**
   - rasterise small triangles inline on the calling thread;
   - split larger ones into one contiguous band of scanlines per worker, not one task per scanline.

   It is accepted only if frame-hash timelines match the old mode over the same frames. This removes
   real wasted work on Windows and matters even more on Xenon's six hardware threads.
4. If vertex time dominates in a 3D scene, that is a Xbox-relevant finding. On PowerPC no PICA shader
   JIT exists (`video_core/CMakeLists.txt:220-226`). If ARM (`time_remaining`) dominates in-level, the
   CPU-backend question becomes real.

### Is the 20% cap the right control?

- **As an emergency comfort measure, yes.** The job launcher is sound: suspended start, query-verified
  limits, kill-on-close, and it fails closed.
- **For repeatable measurement, a hard CPU-rate cap is a poor instrument [Judgment].** It throttles the
  whole job when the quota for a scheduling interval runs out. That can stall the main thread while
  it waits on a descheduled worker. It distorts wall-time fps and penalises synchronisation-heavy
  code unevenly.
- **Better default: affinity.** Pin the job to a fixed set of logical processors on distinct physical
  cores (for example two, which is ≈16.7% of 12 logical CPUs, not above today's ceiling). Keep
  BelowNormal priority and set the worker count to match. The other cores stay fully free, the run's
  speed is steady, and CPU-s/frame stays comparable.
- **Keep the rate cap as an optional extra mode.** `tools/run_with_cpu_cap.ps1` already accepts
  `-AffinityMask`. Only `tools/run_windows_emulator.ps1:45` hard-codes `-CpuRatePercent 20`.
- **Raising the ceiling is the user's call.** Nothing here needs more than today's.

### Fair comparison with your other ports

**[Fact, from host-read READMEs only; not independently measured]** Spire360, Balatro360 and Cuphead360
run *native code*:

- Spire360: .NET translated through Wasm to C, with graphics rewritten for V4X.
- Balatro360: Lua/Love on xSDK/V4X.
- Cuphead360: a reimplemented engine.

The game logic executes once, as PowerPC instructions, and the GPU does the pixels. They also prove
the shared Windows/target backend pattern works.

**[Judgment]** Azahar360 is a different class of workload. It stacks three interpreters of foreign
hardware:

- each ARM11 instruction is decoded and dispatched by Dyncom, at tens of host instructions per guest
  instruction;
- each PICA vertex-shader instruction is interpreted for each vertex;
- each pixel the 3DS GPU would draw in fixed function is textured, combined, depth-tested and blended
  in C++.

Your instinct is right that 100% of a Ryzen 5 5500 for 9 FPS is excessive *for the work required*.
Stock Azahar (JIT plus GPU renderer) runs this title on modest PCs. Expecting this configuration to be
as cheap as a native port is not realistic, though. For the Xbox, the lesson of your other ports is
"put the pixels on the GPU through a V4X-compatible renderer, and run that same renderer on desktop
Vulkan in the Windows exe." It is not "software everything."

---

## 3. Was the GENERIC / Dyncom / software-only baseline right?

**Yes, as the first baseline [Judgment].** It had the fewest dependencies. It is the configuration the
xSDK build must compile first. It is the only configuration that is big-endian-safe by construction
(Dyncom; review D2). It reached retail frames in one phase. The patch queue stays small and identifiable:
generic arch, native XRGB, LE on-disk fields, nesting fixes, an MSVC warning fix and the worker cap.

Three roles were blurred, and they should be kept separate from now on:

| Role | Configuration | What it proves | What it can't prove |
|---|---|---|---|
| **Portable reference** | GENERIC, Dyncom, software, Old 3DS: today's build | Integration and behaviour of the code the xSDK build compiles; per-frame cost structure | V4X compatibility; Xenon speed |
| **Windows iteration backend** (only if gate W1 fires, §9) | Same frontend, core, pin and patches; Azahar's OpenGL renderer through libretro HW render; still GENERIC/Dyncom | Fast, low-CPU way to navigate the game and reach gameplay on Windows | Anything about V4X or PowerPC. It must be labelled. |
| **Xbox feasibility** | xSDK build, V4X presentation or renderer, console runs | The actual target claims | n/a. It is the only source of target claims. |

**When the portable reference stops being the main path:** the moment it costs more wall time to reach
or test a game state than an iteration backend would cost to build. Gate W1 in §9 makes that a number.
It must keep building and booting at every milestone. Windows gameplay reached with an iteration
backend counts toward the Windows goal *labelled as such*. A parity check then shows the portable
build entering the same level from the same game save and accepting input.

**Why OpenGL, not Vulkan or a JIT, if W1 fires [Judgment]:**

- Azahar's stock Vulkan renderer is **not** V4X-compatible (§6), so running it on Windows proves no
  more than OpenGL does.
- It costs more: glslang, sirit, VMA, and libretro's Vulkan context negotiation in our frontend.
- The core asks for GL 4.3 core (`citra_libretro/citra_libretro.cpp:573-595`). Our frontend needs
  `SET_HW_RENDER`, a WGL context, `get_current_framebuffer`/`get_proc_address`, a present step and
  `glReadPixels` captures. It currently implements none of these: no `SET_HW_RENDER` anywhere in
  `src/`.
- Dynarmic doesn't help while the graphics path dominates the frame, and it adds an x86-only
  dependency. Defer it.

---

## 4. Consequential findings in current code

| # | Location | Issue | Impact | Confidence |
|---|---|---|---|---|
| C1 | `src/platform/windows/windows_platform.cpp:296-360` | Keyboard input comes from global `GetAsyncKeyState` and XInput on every frame, **whatever the focus, even in `--headless`**. | Keys the user types in other apps reach the game: Enter=Start, X/Z/A/S, IJKL stick. A connected controller does too. That contaminates scripted runs and any "no-input control" evidence, and surprises the user. | High |
| C2 | `windows_main.cpp:326-352`; core sets `frame_limit = 0` (`citra_libretro/core_settings.cpp:1163`) | No frame pacing. libretro leaves pacing to the frontend. | Harmless at 0.15x. Any configuration that runs faster than 1x (light scenes, an iteration backend) would spin a core flat out, recreating the user's complaint. | High |
| C3 | `sw_rasterizer.cpp:328-494`, `thread_worker.h:84-103` (upstream) | Per-scanline tasks with a wait per triangle. Patch 0006 reduces the thread count but not the sync cost per triangle. | Likely the main source of wasted CPU (§2). The fix is also relevant on Xenon. | Medium–high (measure) |
| C4 | `run_windows_emulator.ps1:45` | Comfort control is a hard rate cap only. | Distorts timing measurements (§2). | Medium |
| C5 | `arm_dyncom_interpreter.cpp:976-990` | MSVC uses switch dispatch. | Windows CPU-backend numbers aren't representative of the GCC/xSDK build. | High |
| C6 | `core/memory.cpp:105-108`; `memory.h:160-182` | FCRAM is always allocated at New-3DS size and zeroed: 256 MiB + 6 + 4 + 0.5 MiB = **266.5 MiB** committed and touched even in Old-3DS mode. | Largest single item in the Xbox memory budget (§7). | High |
| C7 | `windows_platform.cpp:317-321` | The `--press-a-every` pulse also fires on frames 0–4. | Minor. Replaced by the input script. | High |

The status/report documents are honest, and the separation of claims is good. One wording fix:
"software GPU ≈85–90%" should say "main-thread time in the software graphics path (vertex
interpretation, raster and waits)."

---

## 5. Where the prior lead direction was wrong (owned)

- I wrote "**the same portable configuration the xSDK build will use**" as the *only* acceptable
  Windows execution path. Then I wrote "**Speed is not a goal**." The first was fine for a first boot.
  Together they turned a 0.15x interpreter into the sole route to gameplay and treated CPU waste as
  irrelevant.
- I accepted a 20% hard cap as policy, with "do not raise without approval," and did not ask *why* 12
  threads were busy.
- I added G3 (60 emulated seconds), G5 (second-run reproducibility), savestate support and G6 bundled
  as a final-acceptance gate. None of these were user requirements.
- I let the xSDK census and the V4X shader census slip behind Windows work twice. They are the
  "compatible with xSDK and V4X" half of the user's goal, so this was backwards.

---

## 6. Vulkan4Xenon: what hardware graphics would actually take

**[Fact] Azahar's stock hardware path:**

- **Vertex shaders.** The PICA→GLSL decompiler emits:
  - subroutines as helpers with early `return`s;
  - jump dispatch as `while (true) { switch (jmp_to) … }`;
  - `uint` arithmetic and `&` in relative addressing, with dynamic `uniforms.f[index]`
    (`video_core/shader/generator/glsl_shader_decompiler.cpp:837-841, 872-909`).

  V4X/xost refuses helpers with control flow, `switch`, bitwise operations, and integers reaching the
  GPU (`external/vulkan4xenon/docs/SUPPORT.md:109-114, 122-123, 863`).
- **Fragment shaders.**
  - Shadow decode with `>>`/`&`.
  - Lighting, fog and proctex LUTs through `samplerBuffer`/`texelFetch`.
  - Helpers containing `if` (review D3, `glsl_fs_shader_gen.cpp:1396-1424`).

  V4X has no texel-buffer formats (`SUPPORT.md:45, 887`), offers only uniform buffers and combined
  image samplers (`:566`), keeps fragment constants below c252 (≈4 KB, `:194-198`), and has no logic
  ops (`:284`).
- **Renderer resources.**
  - The pipeline layout needs uniform texel buffers and a storage image
    (`renderer_vulkan/vk_pipeline_cache.cpp:64-66, 80`).
  - Blit and format conversions use compute (`vk_blit_helper.cpp:57-63`). V4X stubs compute
    (`SUPPORT.md:43, 59`).

**So the stock Vulkan renderer cannot run on V4X.** Calling the gap a "coverage" question understates
it. Calling it impossible overstates it.

### A realistic adaptation [Judgment]

- **Vertex: CPU vertex shading first.** Azahar already supports `use_hw_shader = false` with a
  trivial pass-through vertex shader (`glsl_shader_gen.h:42`). V4X supports clip planes only in a
  specific form (`SUPPORT.md:185-191`). Translating PICA programs to Xenos is a research project.
  Consider it only if the vertex census and console timing show CPU vertex shading dominates.
- **Fragment: a "Xenos profile" of the fragment generator.**
  - LUTs as 2D `R32_SFLOAT`/`R16G16_SFLOAT` textures with nearest filtering (`SUPPORT.md:798, 804`),
    indexed with float `floor` arithmetic.
  - Integer uniforms converted to floats.
  - Helpers inlined or rewritten as selects.
  - Shadow decode in float arithmetic, or shadows deferred.
  - Proctex and logic ops deferred.
  - The hook already exists: `Pica::Shader::Profile` (`shader/generator/profile.h:26-51`).
- **Resources: no compute.** Do conversions on the CPU or as graphics passes. Use a surface cache
  that only needs RGBA8/D24S8-class formats V4X has.
- **Shared-renderer pattern.** Prototype this renderer in the **Windows exe on desktop Vulkan**,
  restricted to the V4X subset, exactly as your other ports do. Desktop runs then continuously
  validate V4X compatibility. Software and stock renderers serve as references.

**Don't design that renderer yet.** Four small probes decide it:

| Probe | Cost | Answers |
|---|---|---|
| **V1 Config census** (env-gated logger in the software path): unique `FSConfig(regs)` and `PicaVSConfig(regs, setup)` hashes with feature flags (lighting/LUTs, fog, proctex, shadow, logic op, blend modes) and draw counts, plus vertices per frame and VS program sizes/flow features. Both are constructible from register state (`pica_fs_config.cpp:218`, `shader_gen.cpp:65`). The GLSL generators are already compiled into our software build (`video_core/CMakeLists.txt:71-83`). | Part of the next build; no new dependencies | Which features this title actually uses in-level |
| **V2 Offline acceptance:** dump generated GLSL for the corpus to ignored `build/`; host runs glslang + xost (`external/vulkan4xenon/tools/build_shaders.py`) in WSL | Host WSL, no compile of Azahar | Rejection reasons grouped by class |
| **V3 One rewrite:** hand-convert the most frequent fragment config (LUT-texture, no bitwise, inlined) and pass xost | Small | Whether the classes are mechanically fixable |
| **V4 Vertex load:** vertices and VS instructions per frame in-level | Same logger | CPU vertex-shading budget on Xenon |

Generated shaders from retail runs are game-derived: keep them in ignored paths and report only counts
and classes. The existing RGBA8-quad presentation audit stays valid, but it only covers how the
software path would be presented.

---

## 7. xSDK, big-endian and memory: what's needed now versus later

**Now, in parallel with Windows work, host-owned in WSL, never overlapping a build:**

1. **xSDK compile/link census** of exactly today's GENERIC configuration. Record a per-dependency
   failure matrix: Boost serialization/iostreams, cryptopp with ASM off, httplib/network, fmt,
   lodepng, dds-ktx, input_common. If it links, record the image size from the map. Without this,
   "compatible with xSDK" is an assertion.
2. **Big-endian/32-bit qemu-ppc:**
   - Azahar's own `tests` (`src/tests/CMakeLists.txt:1-24`);
   - our ExHeader/NCSD byte-layout test;
   - one headless homebrew boot to its first non-blank frame, with the hash compared to Windows'.

   Patch 0003's ExHeader LE changes have never run big-endian.

**Memory: separate the quantities [Fact + Judgment]:**

| Quantity | Meaning | Current value |
|---|---|---|
| Windows *private bytes* | Committed private memory; untouched pages count too | 484,786,176 B (462 MiB) homebrew; ~490 MB retail |
| Windows *working set* | Resident pages, including shared image pages | ~363–369 MB |
| Static guest RAM | FCRAM at N3DS size + VRAM + N3DS extra + DSP (C6) | 266.5 MiB |
| Xbox title budget | No paging, so committed means physical. Shared with GPU allocations. | 480 MB of pages, used and free together, *including the image* (`external/xsdk/docs/HARDWARE.md:1823-1826`). The heap reservation is sized to the free pages, 472 MB in xsdk_test (`:1841-1842`). |

- **Rough arithmetic:** 462 MiB − 266.5 MiB ≈ **196 MiB** of non-guest private memory on x64 for a
  trivial homebrew. The Xbox would leave roughly 480 MB − image − 279 MB (266.5 MiB) ≈ **under 180 MB**
  for heap, renderer and everything else.
- **Caveats [Judgment]:** pointer size, the allocator and thread stacks inflate the x64 number. Even
  so, it is too close to ignore.
- **Measure now** (cheap, same build): private, working set and commit at process start, after
  `retro_init`, after `load_game`, after 300 frames and at steady state. Subtract guest RAM.
- **Later:**
  - Old-3DS-sized FCRAM saves 128 MiB, but the physical-memory map code needs an audit.
  - Console free pages after `MemorySystem` init come from the probe XEX.

**Before any feasibility claim:**

- xSDK link plus image size;
- console `MemorySystem` allocation and free pages;
- console Dyncom guest instructions/s on a fixed loop and on homebrew, against the in-level rate
  required (measured with a GCC build, not MSVC);
- one console software frame whose hash matches;
- V2/V3 results.

---

## 8. Reaching gameplay practically, and what counts as evidence

**Path:**

1. Fix C1.
2. Add a minimal frame-keyed input script: `hold`, `axis`, `capture` at a frame, `stop`. Log every
   applied input. Also add optional `--record-input`, which writes the same format from a windowed
   session focused by the user or host.
3. Get through the setup prompts, title, file creation, the opening cutscene and the World 1 map into
   course 1-1.
4. After the first file exists, the game's own save shortens later boots. Back up the user directory
   with SHA-256s before experiments.
5. Skip savestates.

**Evidence that is enough** (replaces delta G1–G6):

- **In-level:** captures from one cold-boot run, with frame numbers, run id and exe SHA-256, showing
  the course HUD. They may be chained through game saves.
- **Control:**
  - From one in-level point, a short held-stick segment moves Mario: scenery shifts or his position
    changes.
  - A held jump shows him airborne.
  - One no-input segment of equal length shows him staying put.

  About six captures, viewed by the host. Live keyboard play is a nice-to-have for the user, not a
  gate.
- **Health:** no crash or fatal log line during those segments, with changing hashes.
- **Labelling:** the backend used, portable or iteration. If iteration, add the portable parity
  check: the same save enters the level and one input segment moves Mario.

**Dropped:**

- 60 emulated seconds;
- a second-run reproducibility gate;
- savestates;
- differential or hash frameworks;
- a mandatory live-window gate;
- the blanket hardware-renderer ban.

The xSDK census, the BE probe and V1–V2 are **part of the goal's compatibility clause**. They run in
parallel and must be recorded, or have an exact blocker, before the goal is claimed. They do not gate
gameplay work.

---

## 9. Prioritised plan and decision gates

**P1: one builder pass, one incremental build (brief: `.orchestration/major-nextsteps-brief.md`):**

1. Finish the pending build: the portability-test Boost/fmt link fix. Nothing new.
2. C1 input integrity, the frame-keyed script, optional recording, and `--press-a-every` kept as an
   alias.
3. C2 frame pacing at 1x by default, with `--unthrottled` for measurement.
4. C4 comfort control:
   - affinity-default launcher (two logical CPUs on distinct physical cores, found with
     `GetLogicalProcessorInformationEx`, not assumed);
   - BelowNormal priority;
   - rate cap optional;
   - ceiling not above today's 20%.
5. Instrumentation (§2.1) plus memory checkpoints (§7). This is patch 0007, env-gated and
   behaviour-neutral.
6. C3 banding fix as patch 0008 behind `AZAHAR360_SW_BANDING`. Accept it only if hash timelines match.
7. V1 census logger, env-gated. It is the same hook, so it goes in this build. If it doesn't fit
   cleanly, defer it to the next build.
8. Short measurement matrix (§2), then start menu navigation on the portable build.

**Host, in parallel between builds:** the xSDK census, the BE qemu-ppc probe, then V2 on the corpus.

**Gate W1 (iteration backend):**

- **Inputs:** after P1, the measured portable speed in the first 3D scene (file select or World 1
  map) under the comfort ceiling.
- **If the portable build is too slow:** it sustains **< 0.1x**, or one save-to-course attempt
  projects to **> 20 min** wall. The builder then adds the OpenGL iteration backend:
  - default-OFF `AZAHAR360_WINDOWS_GL`, in a separate build directory, still GENERIC/Dyncom;
  - a small portable HW-render seam in the frontend, with tests;
  - WGL in `platform/windows`.

  Reach gameplay there, then run the parity check.
- **Otherwise** stay on the portable build.

**Gate W2 (renderer direction):**

- **Inputs:** V1–V3 results.
- **If rejections fall into a handful of rewriteable classes and no vertex blocker:** plan a
  V4X-profile renderer, prototyped on desktop Vulkan in the Windows exe.
- **If not:** software rendering remains the only V4X-compatible path, and 3D-title feasibility
  needs a frank reassessment with the user.

**Gate X1 (console):**

- **Inputs:** an xSDK link.
- **Next step:** a probe XEX measuring memory, Dyncom throughput and one frame hash, whenever the user
  can run it. This is a real user step because it needs their hardware. It gates only Xbox claims.

**Later pivot [Judgment]:**

- **If console Dyncom is a small fraction of the required in-level rate:** demanding 3D titles need a
  PowerPC JIT or a fixed big-endian FastInterp as well as the renderer.
- **Then** it becomes a scope decision for the user. Today it is not.

---

## 10. Keep / change / defer / stop

| Keep | Change | Defer | Stop |
|---|---|---|---|
| Static Azahar core in our frontend; pinned upstream plus a small reviewed patch queue; the GENERIC portable reference building and booting at every milestone; the job launcher's fail-closed design; separate claims for compile, host run, BE, xSDK and hardware | Comfort control to affinity; metric to CPU-s/frame; allow a labelled Windows iteration backend behind W1; run xSDK/BE/V4X probes in parallel now; fix C1/C2 | Dynarmic; Windows Vulkan via stock renderer; FastInterp LE fix; Old-3DS FCRAM sizing (until the memory breakdown or console says so); renderer design (until W2); savestates; audio work | 60 s/reproducibility/savestate gates; the blanket hardware-renderer ban; treating the 20% cap as an optimisation or permanent policy; letting compatibility probes slip behind Windows features |

---

## 11. Unknowns and material risks

1. **Xenon CPU throughput for Dyncom plus CPU vertex shading.** Unmeasured. Most likely to decide
   playability.
2. **V4X fragment/resource adaptation size.** It is source-bounded but unproven until V2/V3.
3. **Memory headroom.** ~180 MB versus ~196 MiB of non-guest x64 commit (arithmetic only).
4. **xSDK dependency graph.** Unknown until the census.
5. **Big-endian breadth beyond the patched sites.** Unknown until qemu.
6. **Game flow at low speed.** Menu timing and input-edge requirements may need held inputs.
   Five-frame holds are untested.
7. **Comfort versus progress.** At ≤20% of the machine, the portable build may be very slow. W1
   exists so this does not become hours of the user's PC per attempt.

## 12. Process

- One builder pass per step, with at most one focused fix pass. Then one review that asks "did it
  answer the question?"
- Findings that change no decision go into a backlog.
- Update only `docs/reports/2026-11-01-windows-retail-status.md`, plus one result note per probe.

## Codex independent assessment

I agree with correcting the software-only restriction and treating the CPU ceiling as a comfort
control. I independently checked the unconditional keyboard/controller polling, the unpaced app loop
and core `frame_limit=0`, GSP's timing around `gpu.Execute`, and the software rasterizer's per-scanline
heap-backed task queue followed by a wait for every triangle. These are real source facts.

Three qualifications matter before implementation or feasibility claims:

- The claim that most CPU cost is scheduling overhead remains a hypothesis. The scanline body also
  performs substantial float24 interpolation, texture sampling, lighting and blending. CPU-phase
  measurements and a controlled banding comparison must establish the split. GCC computed-goto
  dispatch differs from MSVC switch dispatch; its speed advantage is not measured here.
- The memory arithmetic in sections 7/11 mixes MB and MiB. The cited xSDK source gives 122,880 pages
  of 4,096 bytes: 503,316,480 bytes, or 480 MiB. Subtracting 266.5 MiB of guest arrays leaves 213.5 MiB **before**
  the image, runtime, renderer and other allocations. The `under180MB` headroom figure is therefore
  not established. The memory risk remains real, and target measurements are still required.
- Dyncom is the intended portable reference, but the complete core is not proven big-endian-safe by
  construction. Actual loader/core execution under BE32 remains pending. This review used source
  reading/search tools; it performed no build, terminal benchmark or emulator experiment.

For the next profiling pass, counters should accumulate locally and publish per draw/band/interval;
per-pixel contended atomics could create a new bottleneck. Hash differences between separate cold
boots must also be distinguished from uncontrolled game state/time before interpreting them as a
renderer defect. Preserve the old renderer mode on an unresolved difference and continue toward
the user's gameplay goal.
