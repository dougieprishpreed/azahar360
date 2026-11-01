# Azahar Audit

Date: 2026-11-01

Repository: <https://github.com/azahar-emu/azahar>

Pinned commit: `e3c916e41a36ae19f7daa8a98e05492873944071`

All paths below refer to that commit.

## Verified Facts

- The tree does contain an in-tree libretro core under `src/citra_libretro/`.
  Its CMake target sources include `citra_libretro.cpp`, environment helpers,
  input helpers, and the libretro window.
- The core declares the expected 3DS controls and calls
  `RETRO_ENVIRONMENT_SET_PIXEL_FORMAT` with XRGB8888 at
  `src/citra_libretro/citra_libretro.cpp:120-140` and
  `src/citra_libretro/citra_libretro.cpp:565-568`.
- The libretro renderer switch contains OpenGL, Vulkan, and a software path at
  `src/citra_libretro/citra_libretro.cpp:440-478`. The root CMake options expose
  software, OpenGL, and Vulkan renderers at `CMakeLists.txt:149-152`;
  `src/video_core/video_core.cpp:25-57` dispatches all three.
- CPU backend directories/files present at this commit include Dyncom,
  FastInterp, and Dynarmic under `src/core/arm/`. In particular,
  `src/core/arm/fastinterp/fastinterp.cpp` and
  `src/core/arm/fastinterp/fastinterp_decode.cpp` exist. The plan's earlier
  claim that FastInterp was unverified is corrected: it exists here, though
  target suitability is not established.
- The project requires C++20: `CMakeLists.txt:382-383`.
- Dependencies and integration options include Boost, Crypto++, fmt,
  Dynarmic/Xbyak, SDL2, FFmpeg, teakra, zstd, libenet, cubeb, nlohmann JSON,
  OpenSSL, lodepng, OpenAL, SPIR-V Tools/Headers, glslang, sirit, and Vulkan
  memory allocator. See `externals/CMakeLists.txt:22-131`,
  `externals/CMakeLists.txt:192-213`, and
  `externals/CMakeLists.txt:317-499`; the top-level feature switches are at
  `CMakeLists.txt:110-160`.
- FCRAM constants are defined at `src/core/memory.h:179-184`: Old 3DS is
  128 MiB and New 3DS is 256 MiB. The backing array is allocated at
  `src/core/memory.cpp:101-108` using `FCRAM_N3DS_SIZE` unconditionally, plus
  the 4 MiB New 3DS extra-RAM array, VRAM, and DSP RAM. This is a material
  memory risk on a 512 MiB console.
- Guest memory reads/writes use `u16_le`, `u32_le`, and `u64_le` through the
  page table at `src/core/memory.cpp:1046-1075` and
  `src/core/memory.cpp:1096-1121`.

## Fastmem Status

No symbol or configuration spelling matching `fastmem`, `fast_mem`, or
`FastMem` was found in `src/core`, `src/common`, or `src/video_core` at this
commit. The implementation observed is a page-table mapping model
(`src/core/memory.h:267-285` and `src/core/memory.cpp:511-553`). This does
not prove all platform allocators or translated backends are portable; it
only records that no named fastmem switch was found in the bounded audit.

## Rough Portability Inventory

These counts are search aids, not proofs of defects:

- 71 files under `src/` contain a `u16_le`, `u32_le`, or `u64_le` spelling.
- 339 `memcpy` matches were counted across `src/core/memory.cpp`,
  `src/core/file_sys`, and `src/core/hle`.
- The code assumes a 64-bit host in broad ways outside guest-memory helpers;
  no exhaustive raw-pointer/container audit has been completed.

## UNVERIFIED

- Which CPU backend is selected and works in the libretro configuration on
  every host.
- The smallest dependency subset that configures without Qt/SDL frontends.
- Whether software-renderer output can be compiled with the xSDK libstdc++
  runtime and dependency set.
- Actual memory use while loading an Old-3DS program.
