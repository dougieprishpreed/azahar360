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
monotonic-time APIs. It also links `azahar360_common`, `azahar360_host`, the
synthetic core, and the callable portable test library. The title logs
portable and integration PASS/FAIL counts plus the synthetic frame hash.
Hardware execution remains pending.

Known target risks remain Azahar's C++20 dependency graph, its unconditional
256 MiB FCRAM allocation, and the 32-bit big-endian PowerPC ABI.
