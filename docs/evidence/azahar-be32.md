# Azahar BE32 Layout Probe

Status: **PASS for the on-disk ExHeader layout test only.**

The corrected `tests/azahar_portability_tests.cpp` was copied without content
changes to the host staging area and compiled with isolated PowerPC GCC 14.2,
C++20, against the real pinned `ncch_container.h` plus Boost and fmt include
paths. It ran under `qemu-ppc -L /usr/powerpc-linux-gnu` and printed:

```text
Azahar ExHeader endian checks: PASS
```

This verifies the patched NCCH/NCSD/ExHeader field widths and the existing
little-endian `BitField` mapping on a 32-bit big-endian host. It did not link
or run `citra_common`, the full Azahar core, ARM instructions, loading, or a
game frame.

The test now includes both the outer `ExHeader_Header::system_info` offset and
the inner `ExHeader_SystemInfo::save_data_size` offset; the earlier fixture
omitted the outer offset.

## Selected P1-P4 host probe

The host copied the stable P1-P4 source batch and compiled the expanded test
with the actual xSDK GCC 15.3 headers. `readelf` identified an ELF32,
big-endian PowerPC relocatable object with the expected `0x100` flags. The same
source compiled and linked with the isolated PowerPC Linux GCC 14 wrapper and
ran under `qemu-ppc -L /usr/powerpc-linux-gnu` with exit 0:

```text
Azahar portability checks: PASS
```

Coverage includes DSP and APT wire fields, native PICA register words,
little-endian PICA command/vertex/index reads, and the real NCCH/ExHeader
layout checks. The exact test hash, source hashes, logs and ELF metadata are in
host-owned `build/host-be-layout-probe-v2`.

This is selected-path validation, not whole-core or guest execution.

### Native IPC/Result probe

The host compiled and ran the same focused golden translation unit against the
frozen pre-0015 headers and then against only the copied 0015 headers. On the
old source it reproduced the BE defect:

```text
MakeHeader=0x83003412 parsed_command=0x8300
Result static_error=1 member_error=0
```

With patch 0015 it printed the expected native words and fields:

```text
MakeHeader=0x12340083 parsed_command=0x1234
Result static_error=1 member_error=1
```

This confirms the selected native IPC header and Result-field storage rule. It
does not cover the full HLE IPC call graph. Patch 0016's GSP/HID wire changes
and remaining guest execution still require the host's full-core BE1 run.
