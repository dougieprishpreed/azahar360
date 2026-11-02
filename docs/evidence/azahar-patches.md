# Azahar Patch Queue

Pinned upstream: `e3c916e41a36ae19f7daa8a98e05492873944071`.

| Patch | Purpose | Upstream locations | Host-endian behavior |
|---|---|---|---|
| `0001-generic-arch.patch` | Makes CMake's `ENABLE_GENERIC` also suppress C++ architecture-specific x86-64/ARM64 paths. | `CMakeLists.txt` around architecture detection; `src/common/arch.h` | Required on x86-64 and PowerPC to select Dyncom and interpreted shaders. |
| `0002-libretro-native-xrgb.patch` | Stores the libretro XRGB8888 pixel as a native `0x00RRGGBB` word. | `src/citra_libretro/emu_window/libretro_window.cpp` software framebuffer copy | Produces the same byte order as the previous code on little-endian and corrects byte order on big-endian. |
| `0003-ncch-le-fields.patch` | Marks NCSD/ExeFS offsets and sizes plus ExHeader segment addresses, page counts, sizes, stack, BSS, and save-data size as little-endian on-disk fields. | `src/core/file_sys/ncch_container.h`; consumers in `core/loader/ncch.cpp` | No-op on little-endian; prevents field corruption on big-endian. The existing `BitField` storage uses little-endian independently and remains unchanged. |
| `0004-nested-source-root.patch` | Resolves Azahar's generated revision inputs and vendored Boost/Zstandard paths against Azahar's project source when it is nested in the frontend project. | `CMakeModules/GenerateSCMRev.cmake`, `CMakeModules/GenerateBuildInfo.cmake`, `externals/CMakeLists.txt` | No runtime behavior; required by superproject integration. |
| `0005-msvc-input-warning.patch` | Downgrades unreferenced-local warning C4189 because it is promoted unconditionally and the libretro build disables the branches that use both locals. | `src/CMakeLists.txt`; affected source `src/input_common/main.cpp:203,220` | Windows compiler policy only; no endian or runtime behavior. |
| `0006-software-worker-cap.patch` | Replaces `hardware_concurrency` with a default two software-rasterizer workers, configurable from 1 to 32 through `AZAHAR360_SOFTWARE_THREADS`. | `src/video_core/renderer_software/sw_rasterizer.cpp` | Portable CPU resource policy; no rendering behavior change. |
| `0007-profile.patch` | Adds env-gated counters/timers for draws, submitted triangles, shaded vertices, locally accumulated tested pixels, vertex loader/shader time, and `ProcessTriangle` time including waits. | `src/video_core/profile.h`, `src/video_core/pica/pica_core.cpp`, `src/video_core/renderer_software/sw_rasterizer.cpp` | Behavior-neutral when disabled; no per-pixel atomics. |
| `0008-raster-banding.patch` | Adds small-triangle inline rasterization and one contiguous task per worker band; `AZAHAR360_SW_BANDING=0` restores upstream behavior. | `src/video_core/renderer_software/sw_rasterizer.cpp` | Pixel/hash output matched across 180 retail boot frames. |
| `0009-v1-census.patch` | Adds unique fragment/vertex configuration counts and Vulkan-profile GLSL body dumps under `AZAHAR360_CENSUS`. | `src/video_core/census.*`, `pica/pica_core.cpp`, `video_core/CMakeLists.txt` | Behavior-neutral when disabled; generated shaders stay under ignored build output. |
| `0010-pica-and-gsp-byte-order.patch` | Decodes command words, selected vertex attributes, 16-bit indices, and GSP hardware-register byte buffers explicitly as little-endian; gives PICA host-native register BitFields a `KeepTag` alias. | PICA core/register/vertex-loader headers; `gsp_gpu.cpp` | No-op on little-endian; corrects selected BE graphics paths and host-native PICA register decoding. |
| `0011-wire-enums-and-dsp-memory.patch` | Gives DSP/APT enums native integral bases, stores plain wire fields as `enum_le`, and replaces the constructed DSP anonymous aggregate with aligned byte-storage accessors and bounds assertions. | APT applet manager, DSP shared memory/HLE | Preserves LE layout; makes the selected wire fields and DSP regions valid on BE. |
| `0012-portability-helpers.patch` | Adds portable `strerror_r` result handling, a truthful dynamic-loader fallback, fmt formatting for endian wrappers, wrapper serialization, declared entropy helper, and native `u32` BitField storage for 3GX flags. | Common error/swap/random and `plugin_3gx.h` | Windows remains on its existing code paths; offline console can build without OpenSSL and unsupported OS facilities. |
| `0013-offline-network-profile.patch` | Adds the xSDK-only offline network profile: no LibreSSL target, OpenSSL-free httplib, truthful HTTP:C failure, NUS failure, no Cemuhook UDP, and declared entropy for core random callers. | External CMake, core/network/input CMake and HTTP/NUS/SSL/AM sources | Windows default remains online-capable; console keeps real services and error paths without network transport. |
| `0014-network-capability-guards.patch` | Guards IPv6, `ifaddrs`, `sockatmark`, and unused interface headers by actual capability. | SOC and artic client | No-op where features exist; truthful unsupported/error paths where xSDK omits them. |
| `0015-ipc-result-native-unions.patch` | Gives native-word IPC headers, buffer descriptors, and `Result` fields explicit `KeepTag` storage while retaining their 4-byte layouts. | `core/hle/ipc.h`, `core/hle/result.h` | No-op on little-endian; fixes BE header construction/parsing and result field views without changing guest byte buffers. |
| `0016-hle-boot-frame-input-le.patch` | Uses native `KeepTag` fields for IPC-populated FS mode and APT/CECD/CSND flags, and little-endian storage for guest-shared GSP command/framebuffer and HID state. | FileSys, APT, CECD, CSND, GSP, and HID boot/frame/input structures | Preserves 32-bit host word sizes; fixes selected BE boot, frame, and input paths while leaving CFG and the APT shared-font header for BE1 evidence. |
| `externals/enet/0001-capability-fallbacks.patch` | Uses `fcntl` without requiring `sys/ioctl.h`, probes non-reentrant `gethostbyaddr`, and falls back to numeric host formatting. | Pinned enet submodule | No-op on hosts with the probes; keeps IPv4 enet code buildable on xSDK. |
| `externals/libressl/0001-syslog-feature-guard.patch` | Includes the system syslog header only when `HAVE_SYSLOG` is set and supplies the existing constants otherwise. | Pinned LibreSSL submodule | Retained as a capability-tested submodule patch; the console offline profile does not build LibreSSL. |

The patch SHA-256 values are recorded in the Windows build manifest after
preparation. `tools/build/prepare_azahar` verifies the Azahar HEAD, every
recursive submodule gitlink, rejects unknown tracked modifications, and applies
the queue idempotently.

## SHA-256

```text
0001-generic-arch.patch           BE8766495EDD02BC8307FD7A377A2670E7EA99E698221227576C7310B6B23E4E
0002-libretro-native-xrgb.patch   2E287C60CFD60A96177454CFFB08B21ACF8843FF96A325C6F4CA046C26B64CCA
0003-ncch-le-fields.patch         264AC0987C434DC20BE2CFF616F002444A50CBE6852236F705B92FB8C2C7FA6C
0004-nested-source-root.patch     C9E40F0EF9C391ACB965A8E5D833EA741D507040126E16999B87528B0D465FEE
0005-msvc-input-warning.patch     49B429F5AD2D6BA594D1E6C8013063AB3226409D74B87BDB01DD366D715CAB3F
0006-software-worker-cap.patch    0BC106385D313584A2D84AB98B778C7443166DDEB0BA5472285BF8852C27C742
0007-profile.patch                E41CEE0445FF86D5C76890EB23685324C42DDAD9DDE6C0B7D876C7B9CBB1B14D
0008-raster-banding.patch         C6CF841FB02B4B75F145AEA1BA5328E5C34C0782FF2D25E33E76B1F9CD1D3FC7
0009-v1-census.patch              153E4B07F42408D90E29DC5C9F7AB3726CBD1A9ED0BF2889A1F4BAC3D3AC3486
0010-pica-and-gsp-byte-order.patch FC240FEB07E95956FB4E76D81929BADD83F38F169648E8489752C9A5926A716A
0011-wire-enums-and-dsp-memory.patch 4D5857DA9CAE4E99F0AFAAF4853FEE0FB2E9B4867D3C49F86345C77E2609E584
0012-portability-helpers.patch     88865C1D6CE054C6334913925153A091FB50C5C32874FF452C8EBFB3F392C2CB
0013-offline-network-profile.patch BB9F871DE9976D0FEE67FCD15234C164D6337F646C9B3C5E3B3081E061560051
0014-network-capability-guards.patch 994AF42142E0DD6CE2087DF54BE12A49D9E1CEF1BB2E2329043278A89A32478E
0015-ipc-result-native-unions.patch C2AE8E98CCAFB97C1150E4DA949884E67DC2894C4C3064C59AF1B72AA458DCC5
0016-hle-boot-frame-input-le.patch F4D017D15DB9CFBACB68AB441084DE6EC3126AFA544B08B358ABDB486218EFD6
externals/enet/0001-capability-fallbacks.patch A0BBE456397BAD49A2D38ADF0EEB90A305637D93D783D0929AD1718F874C0512
externals/libressl/0001-syslog-feature-guard.patch D134C95493D0BFB7D2545C426E10A2C7A7D034720B9DAF25F4AFE61E8168C69A
```

Submodule patches live under `patches/azahar/<submodule-path>/`. The preparation
scripts find the deepest matching pinned submodule, verify every gitlink, apply
each patch in that repository, and compare the complete changed-file set and
file hashes with a clean archive plus the queue.
