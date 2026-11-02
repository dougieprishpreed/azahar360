# Architecture

The foundation separates a portable libretro frontend from target hardware:

```text
synthetic core -> exact CoreInterface -> LibretroHost -> Platform
                                            |             |
                                    portable primitives  host sinks
                                                        or Xbox 360 target
```

## Core Lifecycle

`CoreInterface` mirrors the libretro C signatures, including function-form
`api_version`, `get_system_info`, `get_system_av_info`, and
`set_controller_port_device`. A test or real core can fill the table from its
exported `retro_*` functions. The host copies the table and core name.

Only one host is active process-wide. The active host is published with an
atomic pointer before `set_environment`, because real cores such as Azahar
negotiate options and logging from inside that callback. A second concurrent
initialization fails before touching another core.

`need_fullpath=false` content is read through `Platform`, copied into a
buffer that stays alive through unload, and passed as `retro_game_info::data`.
Full-path cores receive only the path. AV information is requested after a
successful load and configures the platform sink.

Configured options are copied separately from per-session defaults.
Libretro V2 defaults use the first declared value when no default is supplied.
Legacy `Description; first|second` values use `first`, not the description.
Reinitialization resets defaults, frames, audio, input, and counters while
preserving options explicitly supplied by the frontend.

## Callback Safety

Every C callback is a `noexcept` trampoline with a catch-all boundary. A
thrown sink, allocation, conversion, environment, or logging failure marks
the host failed and is returned through `RunFrame`/initialization as a
truthful error. Logging is serialized.

Logging and immutable environment queries may arrive from a core worker
thread. Video, audio, input polling, and environment commands that mutate
session state remain on the emulation thread.

## Video And Touch

libretro XRGB8888, RGB565, and 0RGB1555 are converted to RGBA8. Native-endian
packed words are copied with `memcpy`; pitch, complete final-row span, and
output allocation are overflow-checked. A null video callback presents the
previous frame when dimensions match.

Under libretro, the core composes both 3DS screens into one video frame. The
frontend scales that complete image; the two-screen layout calculator is not
used for presentation or input on this path.

The right stick moves a persistent virtual cursor. Its normalized position
is clamped in the core's last presented frame, and pointer X/Y use libretro's
`[-32767, 32767]` coordinates over that game image. Frontend scaling and
letterboxing do not change the reported pointer coordinates. The layout
calculator remains a tested helper for a future non-libretro presentation
path.

## Input

`PadState` describes physical Xbox buttons and XInput axes: +Y is up for both
sticks. Positional mapping is deliberate:

| Xbox physical | libretro logical |
|---|---|
| A (bottom) | B |
| B (right) | A |
| X (left) | Y |
| Y (top) | X |

D-pad, shoulders, Start/Select, both analog sticks, R3 touch activation, and
the 16-bit `RETRO_DEVICE_ID_JOYPAD_MASK` are implemented. Libretro Y values
invert the XInput direction so +Y is down.

## Audio

The SPSC ring stores interleaved signed-16 stereo samples. It checks
capacity overflow, peeks without committing, and moves only complete stereo
frames. Partial or zero-accepting sinks leave samples queued for the next
drain. Ring overruns and sink-short events are counted and rate-limited in
logs; frontend scratch storage is allocated once.

The host WAV uses the sample rate reported by the core. xSDK audio is a
different contract: 256-frame six-channel big-endian-float buffers, requiring
a future target conversion sink.

The supplied headless `HostPlatform` currently accepts positive integer
sample rates. WAV recording keeps one rate for the file and reports an error
if it changes after PCM has been written. Fractional-rate support and
resampling remain backend work; `LibretroHost` forwards double-valued AV
rates through the platform interface.

## Target Boundary

The Xbox 360 diagnostic uses verified xSDK logging, controller, and
monotonic-time APIs. It links the synthetic core and portable test library and
remains available when `AZAHAR360_WITH_AZAHAR=OFF`.

The game-capable target replaces that diagnostic composition with the shared
libretro host and pinned Azahar adapter. `src/platform/xbox360` owns the xSDK
logging, file, pad, GPU, texture, shader, fence, and presentation calls; no
Win32 or xSDK type enters the shared frontend headers. The shared platform
contract remains RGBA8 plus `PadState`.

The console configuration uses GENERIC/Dyncom, software rendering, Old 3DS,
interpreted shaders, and two software rasterizer workers. A software RGBA8
frame is converted to `0xAARRGGBB`, uploaded into a padded 512x512
`A8R8G8B8` texture, drawn as a textured quad, and resolved into the GPU address
returned by `xsdk_present_begin`. The texture is not overwritten until the
previous GPU fence is complete.

The `AZAHAR360_OFFLINE_NETWORK` profile is forced on only by the xSDK toolchain.
It removes LibreSSL/OpenSSL and HTTP transport while retaining real HTTP:C
service registration with a truthful failure state. NUS uses its existing
failure result and Cemuhook UDP is compiled out. Real IPv4 SOC/enet code stays
subject to actual socket capability. This profile is labelled console behavior,
not a generic network fallback.

Known target risks remain Azahar's C++20 dependency graph, its unconditional
256 MiB FCRAM allocation, the 32-bit big-endian PowerPC ABI, xSDK memory
headroom, and the absence of a PICA hardware renderer.

## Windows Integration

`AZAHAR360_WITH_AZAHAR` adds the pinned Azahar project as a nested CMake build,
then creates a static libretro overlay from `citra_libretro.cpp` and the
`citra_libretro_common` object set. The upstream shared target is not a
prerequisite. Reviewed patches correct nested project roots, force generic C++
architecture paths, preserve on-disk little-endian fields, and bound the
software renderer's worker count.

The adapter is the only project code that calls Azahar internals. It installs
CIAs through `Service::AM`, returns the installed `.app` path, verifies the
running CPU with `dynamic_cast<Core::ARM_DynCom*>`, verifies the software
renderer, and reports `PerfStats`.

The shared libretro host continues to emit portable RGBA8 frames and
`PadState`. Win32 window creation, letterboxed GDI presentation, PSAPI memory
counters, XInput, mouse touch, WAV output, and frame capture remain isolated
under `src/platform/windows`. This RGBA contract can feed a future
Vulkan4Xenon staged texture upload, but the current build compiles Azahar with
`ENABLE_VULKAN=OFF`. Full Azahar hardware Vulkan remains a separate adaptation:
the pinned V4X layer lacks compute, texel buffers, and shader operations used by
Azahar's renderer.

The mandatory Windows launcher creates tasks suspended and assigns the whole
process tree to a Job Object before resume. Its default policy queries processor
topology, selects two logical CPUs on distinct physical cores, and applies a
verified job affinity limit with kill-on-close and BelowNormal priority. The
emulator wrapper defaults to one software worker under that two-core budget.
The prior hard 20% CPU-rate limit remains a bounded fallback.

Physical keyboard input is restricted to a foreground emulator window.
Headless runs have no physical input, and XInput is opt-in outside headless
mode. A portable frame-keyed script supplies held buttons/axes and capture
events for repeatable navigation. The application paces presented frames to
the core's reported rate by default and exposes unthrottled measurement mode.

Opt-in profiling separates vertex loader/shader time from software
`ProcessTriangle` time including worker waits, publishes counters once per
draw/task, and records process CPU and memory checkpoints. The default
small-triangle/banded raster schedule preserves frame hashes in the measured
180-frame corpus. An opt-in V1 census records unique fragment and vertex
configuration hashes plus GLSL bodies under ignored build output.
