# xSDK Audit And Target Result

Date: 2026-11-01

Repository: <https://github.com/xenosworks/xsdk>

Pinned and installed commit:
`8c58c7a3fb37bb261c5a11a8a1f4fa8a8bfd0d28`

Installed paths:

- source: `/opt/ctr360-xsdk/xsdk`
- prebuilt library: `/opt/ctr360-xsdk/xsdk/build/libxsdk.a`
- toolchain: `/opt/ctr360-xsdk/toolchain`

## Verified Facts

- Licence is MIT (`LICENSE:1-20`). `README.md:106-110` records MIT and
  3-clause BSD notices for borrowed material. No conflicting xSDK licence was
  found for the diagnostic.
- The documented toolchain is GCC 15, binutils, and newlib; the installed
  compiler identifies as GCC 15.3.0. See `README.md:58-61`.
- The target runtime documents threading, atomics, chrono, filesystem, and
  format at `README.md:24-26`; filesystem behavior and drive syntax are
  detailed at `docs/GUIDE.md:369-389`.
- ELF-to-XEX integration is `xsdk_add_xex()` at `cmake/xsdk.cmake:73-95`,
  which invokes `tools/elf2xex.py`.
- Controller types and button constants are at
  `include/xsdk/kernel.h:88-122`; `XamInputGetState` is declared at
  `include/xsdk/kernel.h:728`.
- Monotonic/Xenon time primitives include `KeQueryPerformanceFrequency` and
  `KeQuerySystemTime` at `include/xsdk/kernel.h:376-380`. The diagnostic uses
  newlib `clock_gettime(CLOCK_MONOTONIC)`, whose implementation is described
  at `src/time.c:13-70`.
- Persistent logging uses `xsdk_log_write` and `xsdk_log_path` at
  `include/xsdk/log.h:13-24`. The log is `<title>.log` beside the XEX per
  `docs/GUIDE.md:386-389`.
- Audio is not plain stereo: a frame is 256 samples of six channels at
  48 kHz, interleaved by channel and represented as big-endian floats
  (`include/xsdk/audio.h:12-18`). The queue API is at
  `include/xsdk/audio.h:51-64`.
- File paths include `game:`, `hdd:`, `usb:`, memory units, and `dvd:` as
  documented at `docs/GUIDE.md:369-389`.
- `mmap` and `mprotect` are documented at `README.md:27-30`; instruction
  flush is declared at `include/xsdk/jit.h:13-14`.

## Cross-Compiler ABI Dump

Command:

```text
/opt/ctr360-xsdk/toolchain/bin/powerpc-xsdk-elf-gcc \
  -dM -E -mcpu=cell -x c /dev/null
```

Relevant output:

```text
#define __BYTE_ORDER__ __ORDER_BIG_ENDIAN__
#define __FLOAT_WORD_ORDER__ __ORDER_BIG_ENDIAN__
#define __SIZEOF_LONG__ 4
#define __SIZEOF_POINTER__ 4
#define __VEC_ELEMENT_REG_ORDER__ __ORDER_BIG_ENDIAN__
#define __XSDK__ 1
```

The diagnostic ELF reports ELF32, 2's-complement big-endian, PowerPC.
`docs/HARDWARE.md:4395-4399` records that titles run in 32-bit mode.

## Built Artifact

- source: `src/platform/xbox360/diagnostic.cpp`
- output: `build/correction-xbox360/default.xex`
- size: 2,048,000 bytes
- SHA-256:
  `b44b5c3e31c8d32910e53f9b6e6dbc9265b9cde0fb4a06d0ed3412f5647b632c`
- linked `libxsdk.a` SHA-256:
  `9b74f62c6ec25cb5a0f2263c66f3bab547a360efbb28c79faeee4a602159795a`
- compile: GCC 15.3.0, two jobs maximum, low priority
- packer: verified `tools/elf2xex.py` at the pinned commit

The binary contains the build ID `foundation-2026-11-01` and xSDK commit
`8c58c7a3fb37bb261c5a11a8a1f4fa8a8bfd0d28` in its string table. It also
contains the portable and integration self-test log markers and links the
foundation libraries into the target.

The post-link Xenia scan reported 38 instructions it skips, including
standard C++ runtime and optimizer code. This concerns Xenia compatibility,
not a physical-console result; no Xenia execution is used as evidence.

## Hardware Status

**Not tested.** The XEX has never been launched on a physical Xbox 360 in this
work. Only the build and packer completed.

## Mismatch Risks

- Installed SDK and toolchain match the pinned checkout, but the prebuilt
  `libxsdk.a` was not rebuilt or separately provenance-hashed.
- Azahar's C++20/dependency/runtime footprint is far larger than this C++17
  diagnostic.
- xSDK audio's six-channel big-endian-float frame does not match libretro's
  interleaved stereo signed-16 contract.
