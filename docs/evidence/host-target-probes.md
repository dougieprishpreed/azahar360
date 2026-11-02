# Host Target Probe Summary

These host-run checks remain separate from Windows runtime evidence.

## xSDK Core Census

- Configure passed for the pinned GENERIC/libretro/software graph.
- Compiler: GCC 15.3.0, `-mcpu=cell`, PowerPC32 big-endian ABI.
- Build stopped at 255/1288 units because LibreSSL's compatibility
  `syslog.h` uses `#include_next <syslog.h>`, which the real xSDK headers do
  not provide.
- Boost serialization, Crypto++, fmt, and Zstandard objects made progress;
  Zstandard linked. The Azahar core and final emulator link were not reached.

## BE32 Layout

The actual patched NCCH/ExHeader header test compiled with isolated PowerPC
GCC 14.2 and passed under qemu-ppc. The same translation unit also compiled
with the real xSDK GCC 15.3 headers to an ELF32 MSB PowerPC object. This proves
only the selected on-disk structures and little-endian field mapping, not the
whole core or guest execution.

## Affinity Launcher

The host queried mask `0xA00`, two logical CPUs from two distinct physical
cores, BelowNormal priority, and kill-on-close. A nested
`cmd -> PowerShell -> emulator --help` fixture kept descendants in the same
job and left no orphan after job close.
