# Azahar360: Comprehensive Strategic Review

Date: 2026-11-01. Reviewer: opus-project-lead (claude-opus-5-5), fresh context.
Reviewed: published HEAD `1a8c92c6833fe0f9d04146a050e505979310ebfc`; the pinned checkouts Azahar
`e3c916e4`, xSDK `8c58c7a3` and Vulkan4Xenon `df25dc50`; and the committed logs.
Method: read-only. **I ran no builds, tests or commands for this review.** Every runtime result cited
below comes from earlier logs. I formed my view from source before reading the earlier reviews.
Labels: **[Fact]** = source or log evidence, **[Judgment]** = my professional opinion,
**[Experiment]** = can only be settled by running something.

---

## 1. Executive verdict

**The engineering foundation is real, honest and competent, but it is thin compared with the goal. It
has not yet reduced any of the uncertainties that decide whether a playable 3DS emulator on Xbox 360
is achievable.** Not one line of Azahar has been compiled, on any host. The work so far tested the
lowest-risk layer of the system: the libretro frontend. The plan then made a console run a serial
prerequisite for touching Azahar. I am reversing that dependency.

| Dimension | Honest status |
|---|---|
| Engineering foundation | **Useful.** Pinned fetch, two-job builds, a portable libretro host with the exact ABI, 265 frontend checks, a genuine xSDK XEX. |
| Actual emulator progress | **About zero.** No Azahar build, ARM execution, PICA work, 3DS frame or audio. |
| Correctness evidence | Covers **our frontend only**: native, sanitizer and qemu-ppc runs. It covers nothing of Azahar. |
| Viability evidence | **None either way.** Memory, CPU throughput, big-endian breadth and the GPU path are all unmeasured. |
| Hardware | **Not tested.** The XEX's embedded PASS markers are expectations, not observations. |

This fresh source review found three upstream facts that change priorities (details in §2):

1. Azahar's software-renderer libretro output writes **little-endian byte order explicitly**. On
   Xenon, every software frame would come out with wrong colours.
2. FastInterp's fast memory path reads guest memory with **native-endian `memcpy`**. On a big-endian
   host it is wrong. Dyncom is safe by construction.
3. Azahar's GPU shader and LUT design conflicts structurally with **documented Vulkan4Xenon/xost limits**:
   no bitwise operations, no texel buffers, and no helper functions containing control flow. The
   evidence audit described this as a "coverage" question. That understates it.

**Recommendation [Judgment]:** keep the foundation and freeze it. Spend the next phase on Azahar-core
experiments that need no console: a host integration, a big-endian/32-bit run under qemu-ppc, an
xSDK compile census and an offline shader census. In parallel, ask you to run the existing XEX on
the console whenever convenient. JIT or renderer work only starts after measurements.

---

## 2. Work quality

### Strongest parts [Fact]

- **Status honesty.** Every document separates compile, host-test and hardware status. Nothing claims
  hardware success.
- **Libretro host correctness.** `frontend.cpp` publishes the active host before `set_environment`
  (`:113-138`). This matters because Azahar registers its options inside that callback
  (`external/azahar/src/citra_libretro/environment.cpp:237-255, 294-297`). Every trampoline is
  `noexcept` with a catch-all, and audio draining is nonlossy (`:798-832`).
- **Reproducibility of the host build.** Codex built the staged index from scratch with no caches or
  ignored dependencies, ran 2/2 CTest (113 + 152 checks) and reproduced both lifecycle fixes
  (`docs/reports/2026-11-01-staged-source.log:17-70`).
- **A genuine target toolchain path.** The xSDK GCC 15.3.0 compile, link and `elf2xex` pack produced
  a 2,048,000-byte XEX with SHA-256 `b44b5c3e…647b632c`, and a manifest records it
  (`2026-11-01-target-build.log:52-58`).
- **Process hygiene.** The two-job ceiling is enforced in CMake and the scripts, Ninja uses a shared
  pool (`CMakeLists.txt:3-19`), and fetches are pinned by exact SHA.

### Consequential findings

No new consequential defect in the **project's own code** was found. The findings below are in
upstream code the project will inherit, or in the audit and the direction of work.

| # | Location | Trigger | Impact | Confidence |
|---|---|---|---|---|
| D1 | `external/azahar/src/citra_libretro/emu_window/libretro_window.cpp:147-151` writes bytes `B,G,R,0`, commented "little-endian". Our host reads a native `uint32` per the libretro contract (`src/common/video.cpp:77-80`). | Software renderer on a big-endian host | The word reads as `0xBBGGRR00`, so red↔green swap and blue is lost in **every frame**. The synthetic core writes native words (`test_core.cpp:282-284`), so the 265 checks cannot see this. The fix is small: write a native `0x00RRGGBB` word. | High (source) |
| D2 | `external/azahar/src/core/arm/fastinterp/fastinterp.cpp:653-662, 689-699, 711-756`: `MEM_READ32`/`WRITE32` and the lambdas `memcpy` into native `u32`. The slow path uses `u32_le` (`core/memory.cpp:1054-1068`). | FastInterp selected on PowerPC | Every mapped 16/32-bit guest load and store is byte-swapped wrongly. FastInterp only runs if the frontend disables `use_cpu_jit` and enables `use_fastinterp` (`core/core.cpp:624-649`, `citra_libretro/core_settings.cpp:846-854`). Otherwise PowerPC falls back to Dyncom (`core.cpp:631-635`), which goes through `memory.Read32` plus an E-bit swap (`skyeye_common/armstate.cpp:207-214`). The instruction-fetch path still needs a check. | High (source) |
| D3 | `docs/evidence/vulkan4xenon.md:41-48` calls the GPU question "coverage and performance". | Any hardware-renderer plan | Vulkan4Xenon/xost documents **no bitwise ops** (`external/vulkan4xenon/docs/SUPPORT.md:114`), **rejects helpers that contain control flow** (`:112-113`) and has **no texel-buffer formats** (`:45`). Azahar's fragment generator always emits `DecodeShadow` with `>>` and `&` (`video_core/shader/generator/glsl_fs_shader_gen.cpp:1396-1398`). Its lighting-LUT helpers use `samplerBuffer` `texelFetch` with `>>` and `&`, plus an `if` (`:1408-1424`). Fog and proctex also use texel buffers (`:826, 1056, 1117-1126, 1295-1296`). The Vulkan pipeline layout needs uniform texel buffers and a storage image (`renderer_vulkan/vk_pipeline_cache.cpp:64-66, 80`). The blit helper uses compute (`vk_blit_helper.cpp:57-63`). The libretro core asks for Vulkan 1.1 (`citra_libretro.cpp:607`). So this is an adaptation of Azahar's shader generator and renderer, not a coverage tweak. **[Experiment]** Whether glslang/xost drop helpers that are never called. | High on the documented constraints; medium on the size of the rework |
| D4 | `src/common/endian.h`, `guest_memory.h`, and `docs/PLAN.md` C4 | Planning narrative | Azahar's `common/swap.h:649-655` already gives correct `u32_le` on big-endian hosts, and the memory system uses it. Our accessors are used only by tests and will never be on Azahar's path. The real big-endian risks are code paths that **bypass** `_le` types (D1, D2 and similar). This is misdirected effort, not a bug. | High |
| D5 | `docs/HANDOFF.md:52-54`, `PROGRESS.md:83-86` | Next-step ordering | They make a console log a prerequisite for the Azahar/xSDK configure work. Configure, compile and qemu work need no hardware. The ordering cost is in time, not correctness. | Judgment |

Minor items, deferred: Azahar's libretro core defaults to **New 3DS** mode (`core_settings.cpp:905-906`).
The host does not support `GET_CURRENT_SOFTWARE_FRAMEBUFFER`, so Azahar `calloc`s a buffer every frame
(`libretro_window.cpp:100-107`). `ConvertFrame` also allocates every frame (`video.cpp:64-67`). These
cost performance, but not before anything boots.

### What the tests show and don't show

The 265 checks are a good **regression net for the frontend contract**. The qemu-ppc pass shows *our*
code is endian- and width-clean. It says nothing about Azahar, because no Azahar code ran. The
synthetic core follows the libretro spec, so it cannot detect upstream contract violations like D1.
Azahar ships its own Catch2 tests: memory, VM manager, PICA shader and HLE audio
(`external/azahar/src/tests/CMakeLists.txt:1-24`). They are unused so far. Run under qemu-ppc, they
would be far more decision-relevant than more frontend checks. The upstream tree has no ARM-CPU tests,
so differential ARM tests are still the project's job.

### Reproducibility and SDK provenance [Fact]

- **Host:** strong.
- **Target:** depends on a pre-installed `/opt/ctr360-xsdk`, which belongs to another project's WSL
  environment (`.orchestration/opus-review.md:60`). The source HEAD is verified. `libxsdk.a` is only
  hash-recorded (`9b74f62c…`). The from-source recipe in `docs/BUILDING.md:93-116` has never been run.
- **[Judgment]** That is acceptable for a diagnostic. Close the gap before releasing, or as soon as a
  hardware result looks surprising, but don't spend the two-job budget on a GCC rebuild now.
- **Later, for a JIT:** xSDK records that `__builtin___clear_cache` does nothing in this toolchain;
  use `xsdk_code_flush` (`external/xsdk/docs/GUIDE.md:364-365`).

---

## 3. Architecture

| Component | Verdict | Reasoning |
|---|---|---|
| Standalone libretro host, static core | **Retain, freeze** | Right for bring-up: Azahar's libretro glue holds the settings, input and layout logic. Upstream builds it `SHARED` (`citra_libretro/CMakeLists.txt:27`), so we need our own static CMake overlay; don't fork upstream. For a hardware renderer, libretro's Vulkan HW-render negotiation (`citra_libretro.cpp:599-626`) stacks interop on a restricted Vulkan. **[Judgment]** Expect a narrow Xenos presentation path outside libretro later. |
| Platform abstraction (`platform.h`) | **Reduce** | xSDK provides C++ threads, chrono and `std::filesystem` on its drives (`external/xsdk/README.md:25-26`, `GUIDE.md:380-386`), and Azahar uses them directly. No Xbox `Platform` exists: the XEX runs the headless `HostPlatform` on the console. Keep only the present, audio-out, pad and log seam. |
| `GuestMemory`/endian helpers | **Reduce to test utilities** | See D4. |
| Interpreter | **Dyncom first, FastInterp second, JIT deferred** | Dyncom is safe on big-endian by design and is the automatic PowerPC fallback. FastInterp needs a small little-endian patch (PowerPC has byte-reversed loads, but check the codegen), then differential testing against Dyncom. That is the cheapest speed lever before any JIT. |
| Software renderer | **Retain for correctness only** | Needs D1 fixed. On PowerPC there is no PICA shader JIT: xbyak and oaknut are x86-64/arm64 only (`video_core/CMakeLists.txt:220-226`), so vertex shading is interpreted on the CPU. The rasterizer spawns `max(hardware_concurrency, 2)` threads (`renderer_software/sw_rasterizer.cpp:105`). **[Judgment]** This is unlikely to be a playability path. Measure it rather than assume. |
| Hardware renderer | **Undecided until the shader census** | See D3. The alternatives are a Xenos profile for Azahar's generator (LUTs as 2D textures, no bitwise ops, inlined helpers) or going directly to xSDK's GPU layer. |
| Shader compile and cache | **Available, unvalidated for Azahar** | On-console SPIR-V compile and a persistent cache exist (`SUPPORT.md:98-108`). Azahar generates GLSL, so the console would also need glslang: 13.5 MB of heap and 0.94 s on first use (`external/xsdk/docs/scope/shader-compiling.md:155-158`). xost took 9.1 ms on average and 76 ms at most per program, measured on Dusklight's shaders, not Azahar's (`:107-108`). |
| Endian and pointer width | **Mostly upstream-handled, with holes** | `swap.h` is aware of big-endian hosts; D1 and D2 bypass it. A bounded grep found no `static_assert(sizeof(void*)…)` in core, common, video_core or audio_core. That is not proof there are no 64-bit assumptions. **[Experiment]** qemu-ppc. |
| Threading | **Fine for now** | Emulation runs inside `retro_run` → `RunLoop` on the caller's thread (`citra_libretro.cpp:288-316`). xSDK places threads on six hardware threads (`README.md:27`). The value of `hardware_concurrency()` on xSDK is unverified. |
| Filesystem | **Low risk** | Works on `game:`, `hdd:` and `usb:`. Caveats: `remove_all` fails on nested folders, and there are no links (`GUIDE.md:380-386`). |
| Audio | **Defer; small** | Azahar outputs 32,728 Hz s16 stereo (`audio_core/audio_types.h:15`). xSDK wants 256-frame, 6-channel, 48 kHz big-endian float buffers (`include/xsdk/audio.h:12-18`). A resampler plus converter is a known, bounded task. |

---

## 4. Feasibility risks, ranked by likely project impact

| Rank | Risk | Current evidence | Falsification / confirmation | Needs console? |
|---|---|---|---|---|
| 1 | **CPU throughput.** Interpreted ARM11, plus interpreted PICA vertex shading, plus software rasterization, all on Xenon's in-order cores. | **None.** Clock speeds prove nothing. | Measure delivered guest instructions/s on the console (E3b) against the workload's required rate measured on the PC at full speed (E1). | Yes, for the ratio |
| 2 | **GPU path mismatch** (D3) | Documentation and source only | Offline glslang + xost census of Azahar-generated shaders (E4) | No |
| 3 | **Big-endian correctness breadth.** Raw `memcpy` in HLE, file_sys and texture decode beyond D1/D2. | Two confirmed holes; the rest unknown | Azahar's tests plus a homebrew frame-hash match under qemu-ppc against x86 (E2) | No |
| 4 | **Memory.** FCRAM is always 256 MiB, plus 4 MiB N3DS RAM, 6 MiB VRAM and 0.5 MiB DSP: about 266.5 MiB of static arrays (`core/memory.cpp:105-108`; `memory.h:160,166,171,181-182`). A title gets 480 MiB *including its image* and 767 MB of address space (`external/xsdk/docs/HARDWARE.md:1823-1829`). | Arithmetic only | E3 linker map for the image size; host RSS peak (E1); console free pages after `MemorySystem` init (E3b). An Old-3DS-only allocation would save 128 MiB, but code paths assuming N3DS sizes need auditing. | Partly |
| 5 | **Dependency graph on xSDK.** `citra_core` links Boost serialization and iostreams, httplib, cryptopp, fmt, lodepng, dds-ktx, open_source_archives, network and input_common (`core/CMakeLists.txt:512-514`). A software-only video_core avoids glslang, sirit and VMA (`video_core/CMakeLists.txt:158-205`). | Unknown | xSDK configure/compile failure matrix (E3a) | No |
| 6 | **32-bit pointers, `size_t`/`u64` truncation** | Unknown | E2 (qemu-ppc is 32-bit) | No |
| 7 | **Target services** (pad, files, log, threads, audio) | Documented APIs; the diagnostic uses some | The existing XEX log | Yes (cheap) |

**[Judgment]** Risks 1 and 2 together decide whether demanding 3D titles are ever playable. Risks 3–6
decide how much porting labour there is. A full-speed claim for any title needs both a JIT and a
working GPU path. Neither should start until E1–E4 produce numbers.

---

## 5. Direction, opportunity cost and process

**Facts.**
- The brief's first-session list included "Begin adapting Azahar's libretro core and interpreter
  execution path" (`original-project-prompt.txt:785`). It also warned that documentation must not
  replace coding (`:734`).
- The session delivered every other item. It delivered **none** of step 10, which the adapted plan
  had demoted to a stretch goal (`docs/PLAN.md:118`).
- The slice went through an initial build, two correction passes, three Opus reviews and two Codex
  reviews before publication.

**Judgment.**
- Building a frontend with a synthetic core first was what the brief asked for (Milestone 2). It was
  reasonable.
- Fixing F1–F3 in my first review was justified: Azahar would have failed against the host. Most
  later rounds hardened a scaffold whose interface Azahar will barely exercise. Examples: WAV
  mid-recording rate refusal, fetch-fallback pinning, and stale frames after unload/reload. Azahar
  never sends `need_fullpath=false` content (`environment.cpp:271`) and reports a fixed integer
  rate. Those rounds were not justified by their impact on the decisions ahead.
- **I own that.** My first review graded the slice as production code rather than as a means to the
  first viability test.
- I also accepted the endian helpers "as is" without noting that Azahar already has them.
- I set the hardware gate ahead of G8.
- I left FastInterp's big-endian suitability to a hardware run when the source already answers it.
- I reverse all three.

**Process change.**
1. Each experiment gets one builder pass plus at most one focused fix pass, then one reviewer pass.
2. The reviewer judges whether the experiment **answered its question**. Findings that don't change
   the next decision go into a backlog, not a correction round.
3. Severity means "changes a decision or corrupts evidence", not "imperfect".
4. Update only `PROGRESS.md` and `HANDOFF.md`, plus one result note per experiment. Stop writing a
   report set for every round.
5. Hardware runs happen **in parallel** whenever you are available. They gate only claims that need
   hardware.

---

## 6. Next phase: four bounded experiments

**Shared rules.**
- At most two compile jobs in total, and one build at a time.
- Upstream changes are carried as a reviewed patch queue under `patches/azahar/`, and upstream stays
  pinned.
- Redistributable homebrew or in-repo synthetic content only. No commercial data is needed.
- **Stop rule for each:** if the question isn't answered after one builder pass and one fix pass,
  record the blocker matrix and stop. Don't scaffold around it.

| # | Experiment and artifact | Pass / fail | Prerequisites | Decision enabled |
|---|---|---|---|---|
| **E1** | **Azahar on the host through our frontend.** x86-64 Linux; `ENABLE_LIBRETRO=ON` (`CMakeLists.txt:40`); Qt, SDL2, web service, OpenGL and Vulkan off; software renderer only; `citra_libretro` objects linked statically. Artifact: an `azahar360_host_azahar` binary and a run log with frame hashes or PPMs, the unsupported environment commands, peak RSS, and guest instructions per emulated second at full speed for Dyncom and FastInterp. | **Pass:** a homebrew boots and gives a stable, non-blank frame hash over repeated runs. **Fail:** a blocker list with exact errors. | Azahar submodules fetched at the pin; disk space; one long two-job build | Proves the frontend/core boundary; gives the **required throughput baseline** for risk 1 and the RSS input for risk 4 |
| **E2** | **Big-endian, 32-bit Azahar under qemu-ppc**, using the existing isolated GCC 14 wrappers. Run Azahar's own `tests` binary and the E1 homebrew. Patch D1, and D2 behind a test. | **Pass:** Azahar's tests pass and the frame hash equals E1's. **Fail:** a categorized list of big-endian/32-bit defects with file:line. | E1 configuration; one two-job cross build | Whether the big-endian port is a **bounded patch set** or sprawling. This is glibc, not xSDK, so it shows semantics, not the runtime. |
| **E3a** | **xSDK compile/link census** of the same minimal target set. Artifact: a per-dependency failure matrix (Boost serialization/iostreams, cryptopp, httplib/network, fmt…), and if it links, a linker map with the image size. | **Pass:** links a probe XEX. **Fail:** the matrix. | E1's CMake option set | Porting labour estimate; image size for the memory budget |
| **E3b** | **Console probe XEX** (needs hardware). Logs `MmQueryStatistics` free pages before and after `MemorySystem` init and after a homebrew boot, `hardware_concurrency()`, Dyncom guest instructions/s on a fixed ARM loop and on the E1 homebrew, and one software frame hash (compare with E1/E2). | **Pass:** allocations succeed, the frame hash matches, and throughput is logged. **Fail:** the exact log line. | E3a links; you run it once | **The JIT question.** Delivered ÷ required throughput (E1). Memory headroom. |
| **E4** | **Offline shader census.** Feed Azahar's fragment generator (and its PICA→SPIR-V vertex path) with FSConfig variants captured from E1 plus synthetic ones (lighting, fog, proctex, shadow). Pipeline: glslang `-V` → xost through `external/vulkan4xenon/tools/build_shaders.py`. Artifact: an accept/reject table with xost's reasons. | **Pass:** rejections fall into a few classes fixable in the generator. **Fail:** most configs need constructs xost refuses with no rewrite. | E1's host video_core build; xost from xSDK `xenos-toolchain/` (`external/xsdk/README.md:93-95`) | Hardware renderer via Vulkan4Xenon, via xSDK's GPU layer directly, or software only |

**Before hardware feedback:** E1, E2, E3a and E4. **Genuinely needs the console:** the existing
diagnostic XEX (any time; it doesn't gate E1–E4) and E3b.

**Stop / pivot points [Judgment].**
- If E3b shows Dyncom throughput is a small fraction of what E1 requires, **and** E4 shows the GPU path
  needs a generator rewrite, then demanding commercial 3D titles need two large, unproven projects:
  a JIT and a renderer. You then choose between long-horizon research, a narrower target (homebrew
  and lighter titles at reduced speed), or stopping.
- If E2 shows the big-endian defects are pervasive across HLE and file_sys, re-estimate before
  continuing.
- No JIT or renderer rewrite starts before E3b and E4 produce data.

---

## 7. Recommendation

| Keep | Change | Defer | Stop |
|---|---|---|---|
| Libretro host and synthetic-core tests as a frozen regression net; pinned fetch; two-job ceiling; diagnostic XEX; strict separation of compile, host and hardware status | Run hardware **in parallel**, not as a gate; spend effort on Azahar; make reviews proportional to decisions; shrink `Platform` to present/audio/pad/log; treat our endian helpers as test-only; correct `vulkan4xenon.md`'s "coverage" framing | JIT, Vulkan4Xenon renderer, xSDK audio sink, game browser and UI, rebuilding the SDK from source (until a hardware anomaly or release), frontend performance tweaks | Further frontend hardening rounds; multi-round publication reviews for scaffolding; per-round report sets |

**Questions that matter most for you:**
1. **Hardware cadence.** Is an unsigned-code-capable console ready, and roughly how often can you run
   a XEX and return its log? This decides how fast E3b and every later gate can move.
2. **Your definition of success.** If full-speed commercial 3D play proves out of reach, would
   homebrew or lighter titles at reduced speed still be worth pursuing? This sets the stop/pivot rule
   above.
3. **Prior work.** The installed SDK lives under `/opt/ctr360-xsdk` and belongs to another project's
   environment. If an earlier 3DS-on-360 effort ("ctr360") produced results, they could save repeated
   experiments.
4. **Patch policy.** Is carrying a small, documented Azahar patch queue acceptable? It would hold the
   big-endian fixes, the static libretro target and Old-3DS FCRAM sizing. It keeps upstream
   identifiable, as the brief requires.

**Verdict:** the foundation is sound and worth keeping, but it was over-polished. The direction was
too frontend-heavy before any contact with Azahar. Whether the emulator is viable is still unknown.
The next phase should test Azahar itself, mostly without the console, and stop to reassess once E3b
and E4 report.

---

## Codex verification note

Codex independently checked the representative source for D1, D2 and D3 at the pinned revisions:
the explicit B/G/R/0 framebuffer bytes, native-endian FastInterp memory copies versus `_le` memory
accessors, and the documented shader restrictions versus Azahar's generated shaders/descriptors.
These are source-level integration hazards; no new Xbox runtime experiment was performed.

I agree that the next effort should move to Azahar integration and viability probes, with hardware
feedback in parallel. The toolchain/frontend work did reduce foundation risk, while the decisive
CPU, GPU and memory questions remain open. The statement that full speed for *any* title requires
both a JIT and hardware graphics should remain a workload-dependent hypothesis, not an established
universal requirement. Removing already-working abstractions should also remain optional, rather
than become another cleanup milestone before E1.
