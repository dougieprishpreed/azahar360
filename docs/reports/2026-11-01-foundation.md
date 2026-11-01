# Azahar360 Foundation Correction Report

Date: 2026-11-01

Status: ready for host review. The builder did not commit, push, publish,
deploy, or mark this work accepted.

## Files

Review surface (all new and uncommitted):

```text
.gitignore
AGENTS.md
CMakeLists.txt
LICENSE
README.md
cmake/toolchains/powerpc-linux-gnu.cmake
docs/*.md
docs/evidence/*.md
docs/reports/*.log
docs/reports/2026-11-01-foundation.md
src/common/*
src/cores/test_core/*
src/libretro_host/*
src/platform/host/*
src/platform/platform.h
src/platform/xbox360/diagnostic.cpp
tests/*.cpp
tests/*.h
tests/fetch_pin_fixture.ps1
third_party/libretro/*
tools/build/*.ps1
tools/build/*.sh
```

`.orchestration/`, `external/`, generated `build*/` trees, and `rom/` are
ignored and are not part of the proposed commit.

## Corrections

| Finding | Implemented correction and regression |
|---|---|
| F1 | Publishes the active host before `set_environment`. The synthetic core negotiates V2 options, legacy options, controller info, and logging from that callback. Tests prove post-init option visibility. |
| F2 | `CoreInterface` now has the exact libretro signatures. The host copies the table/name, reads `need_fullpath` content through `Platform`, keeps it alive, queries AV after load, stores geometry/AV, configures the sink, supports system-AV updates, and uses the core-reported WAV rate (32,728 Hz regression). |
| F3 | Replaced output-layout touch math with a persistent virtual cursor normalized to the core's last presented video frame. Pointer coordinates exclude frontend letterboxing and are tested at edges/center/clamp. Right analog is implemented. |
| F4 | Defined Xbox physical button positions and XInput axis signs. Positional A/B/X/Y mapping, both analog Y directions, and integration values are tested. |
| F5 | `GET_INPUT_BITMASKS` accepts null data and `RETRO_DEVICE_ID_JOYPAD_MASK` is implemented and tested. |
| F6 | Audio draining now peeks, commits only accepted stereo frames, retains partial/zero-accepted data, counts ring overruns and sink shorts, and uses member scratch storage. Partial and zero-accepting sink tests verify order and eventual delivery. |
| F7 | Replaced `thread_local` routing with a process-wide atomic active host. Concurrent initialization is rejected and tested. |
| F8 | Every callback trampoline and log callback is `noexcept` with catch-all handling. Callback exceptions set host failure. A throwing log sink test proves initialization reports failure. |
| F9 | Supported GET/SET environment paths now reject missing data. The null `GET_SYSTEM_DIRECTORY` path is tested; bitmask is the deliberate null-data exception. |
| F10 | Legacy `Description; first\|second` selects `first`; V2 with no default selects its first value; explicit overrides survive reinit. Session defaults are reset when the host is reused. |
| F11 | Bash and PowerShell initialize/fetch the exact SHA directly, fall back to reachable history if necessary, and refuse mismatched existing paths. A local newer-HEAD fixture tests both entry points; a fresh real Azahar fetch also resolved the pinned SHA. |
| F12 | Target build reads the installed SDK commit and refuses a mismatch. It emits a build manifest with SDK/toolchain identity, `libxsdk.a` hash, and XEX size/hash. |
| F13 | Ninja compile and link edges share one pool named `build` with depth 2. Scripts export both `JOBS` and `CMAKE_BUILD_PARALLEL_LEVEL`. |
| F14 | Debug, RelWithDebInfo, sanitizer, big-endian, fetch, target, and job logs are under `docs/reports/`. The focused follow-up reran only affected incremental builds; the preceding broad clean-pass evidence was accepted in review rather than repeated. |
| F15 | Portable libraries and callable test bodies build under both host and real xSDK. `default.xex` links them and logs PASS/FAIL counts plus the synthetic frame hash. |
| F16 | Hardware instructions point to the actual `log_path=` reported by xSDK and require the manifest and expected self-test lines. |
| F17 | No separate F17 finding exists in the supplied reviews. No work or claim is assigned to it. |
| F18 | Replaced the invalid MSVC `constexpr` byte-order fallback with a `_WIN32` branch and explicit unknown-order error. Reworded the xSDK runtime claim to match its cited feature list rather than asserting a language mode. |

## Final Focused Follow-Up

| Item | Correction and regression |
|---|---|
| Successful load plus callback failure | The host records `loaded_` immediately after `core.load_game()` returns true, then cleans up through the normal unload/deinit path. A throwing message emitted during load verifies one unload and one deinit. |
| Unload/reload stale state | Successful unload clears frame history, queued audio, cursor/pad, content bytes, AV/geometry, and content counters while retaining the initialized core, callbacks, registered options, and explicit overrides. A second-game null-first-frame test proves no prior frame is presented, and a blocked first-game sink proves no audio leaks. |
| Fetch fallback pin | Direct SHA fetch and forced full-history fallback both detach at the requested commit. The fixture covers a newer branch HEAD, fallback, and refusal to rewrite a mismatched checkout in Bash and PowerShell. |
| Target self-test failure reporting | The diagnostic uses the documented `game:/azahar360-selftest` root and catches `std::exception` and unknown exceptions around each suite, logging explicit EXCEPTION/FAIL lines and returning status 1. |
| WAV rate changes | `HostPlatform` rejects invalid/non-integral/unrepresentable rates and rejects a rate change after PCM frames were written, preserving the original header. A real WAV regression verifies the 32,728 Hz header remains unchanged and the host reports the callback failure. |

## Tests

All compile/link commands ran sequentially, at low priority, with at most two
jobs. The test macros remain active in optimized builds.

- Focused follow-up incremental Debug: 2/2 CTest executables passed.
- Focused follow-up incremental RelWithDebInfo: 2/2 passed.
- Focused follow-up incremental ASan/UBSan: 2/2 passed.
- Focused follow-up incremental 32-bit big-endian PowerPC under qemu: 2/2 passed.
- Executed portable checks: **113 passed**.
- Executed integration checks: **152 passed**.
- Synthetic frame hash: `10724668868799760083`.

Logs:

```text
docs/reports/2026-11-01-host-debug.log
docs/reports/2026-11-01-host-relwithdebinfo.log
docs/reports/2026-11-01-sanitizer-ctest.log
docs/reports/2026-11-01-big-endian-ctest.log
docs/reports/2026-11-01-target-build.log
docs/reports/2026-11-01-fetch-existing.log
docs/reports/2026-11-01-fetch-fixture.log
docs/reports/2026-11-01-fetch-real.log
docs/reports/2026-11-01-target-mismatch.log
docs/reports/2026-11-01-powerpc-rootfree.log
docs/reports/2026-11-01-environment.log
docs/reports/2026-11-01-job-ceiling.log
docs/reports/2026-11-01-test-counts.log
docs/reports/2026-11-01-powershell-host.log
docs/reports/2026-11-01-shell-host.log
docs/reports/2026-11-01-script-syntax.log
docs/reports/2026-11-01-git-status.log
docs/reports/2026-11-01-git-dry-run.log
```

The portable suite covers endian/guest bounds, known byte patterns, 64-bit
unaligned access, ring wrap/full/empty/peek/partial access, SIZE_MAX ring
rejection, INI, paths, RGB565/XRGB8888/0RGB1555 pitch conversion, full-span
overflow rejection, layout overflow, positional buttons, bitmask, both stick
signs, persistent cursor movement/clamp, and frame-edge pointer coordinates.

The integration suite covers immediate core negotiation, exact ABI calls,
option defaults/overrides, per-session reset, content bytes/full-path modes,
AV after load, WAV sample rate, null-frame duplicates, input echo, worker
thread callbacks, active-host rejection, throwing sink propagation, nonlossy
partial/zero audio sinks, ring overrun accounting, load failure cleanup, and
deterministic frame hashes. The focused additions cover successful-load plus
callback-failure cleanup, unload/reload frame and audio isolation, and WAV
mid-recording rate refusal.

## Target Artifact

```text
path:   build/correction-xbox360/default.xex
size:   2048000 bytes
sha256: b44b5c3e31c8d32910e53f9b6e6dbc9265b9cde0fb4a06d0ed3412f5647b632c
sdk:    8c58c7a3fb37bb261c5a11a8a1f4fa8a8bfd0d28
gcc:    powerpc-xsdk-elf-gcc (GCC) 15.3.0
libsdk: 9b74f62c6ec25cb5a0f2263c66f3bab547a360efbb28c79faeee4a602159795a
manifest: build/correction-xbox360/build-manifest.txt
```

The XEX is a genuine compiler/linker/`elf2xex.py` output. Its strings include
the build ID, pinned SDK commit, and both self-test log markers. The packer's
Xenia scan reports 38 instructions Xenia skips in standard runtime/optimizer
code; no Xenia result is treated as console evidence.

The final focused target transcript is incremental (`[1/9]` through `[9/9]`):
it rebuilt changed host/test objects, relinked the real xSDK title, repacked
the XEX, and regenerated the manifest. The earlier broad target build was
accepted in review; unaffected target objects were intentionally reused.

## Environment

The host restored `gcc-multilib=4:14.2.0-1`. No further package installation
or removal was performed by this correction pass.

The isolated review wrappers identify as GCC/G++ 14.2.0 and were used through
the requested PATH for the final big-endian run. A separate reproducible
`setup_powerpc_rootfree.sh` downloaded/extracted exact
`gcc-14-powerpc-linux-gnu` and `g++-14-powerpc-linux-gnu` `14.2.0-19cross1`
archives into an ignored build tree and ran a C++ probe as `4 big probe`.

## Gates And Limits

- G0-G3: bounded primary-source audits remain pass; hashes are recorded under
  `docs/evidence/`.
- G4: pass natively and under sanitizers.
- G5: pass under 32-bit big-endian PowerPC qemu emulation. This is not
  hardware.
- Target compile/link/pack: pass with portable self-tests included.
- G6 and all later console gates: **not tested**.
- No Azahar target binary, JIT, PICA frame, game loading, or target
  performance result exists.
- Azahar C++20 dependencies, its unconditional 256 MiB FCRAM allocation, and
  the wider 32-bit/big-endian port have not been attempted.
- Vulkan4Xenon remains a restricted Vulkan 1.0 subset with no compute,
  storage/texel buffers, or geometry shaders.
- The ignored commercial ROM was not read, moved, modified, staged, or used.

## Next Slice

Run `default.xex` on the user's unsigned-code-capable console and return the
log path printed by the title plus the manifest. If all self-tests pass, start
the bounded Azahar-on-xSDK configure audit.

## Git State

`git status --short --branch` reports `No commits yet on master`. All project
files remain untracked for host review. `.orchestration/`, `external/`,
generated `build*/` trees, and `rom/` are ignored. The saved `git add` dry run
contains project source/docs/tooling only and no ROM, SDK checkout, or build
tree.
