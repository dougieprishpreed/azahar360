# Azahar xSDK Core Census

Status: **configure pass; compile stopped at 255/1288; no core topic linked.**

The host created an immutable source snapshot with the pinned dependencies and
used GCC 15.3 for PowerPC32 with `ENABLE_GENERIC`, two jobs, two affinity CPUs,
and `nice 10`.

Configuration passed after applying the existing `tsl::robin_map` integration
glue in the isolated census snapshot. Boost serialization, Crypto++, fmt, and
Zstandard objects compiled. The first build stopped, not by timeout, when
LibreSSL `crypto/cryptlib.c` included its compatibility `syslog.h`, which uses
`#include_next <syslog.h>`; the real xSDK include set has no system
`syslog.h`.

No fake SDK header was added. The host then ran the independent BE32 layout
probe recorded in `azahar-be32.md`. Full core compilation and linking remain
unproven.
