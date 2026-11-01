# Foundation Acceptance

Date: 2026-11-01. Scope: portable libretro foundation and xSDK diagnostic
with self-tests. Opus project-lead review and Codex independent review both
accept this bounded checkpoint with the limits below. DeepSeek implemented
and tested the source. No physical-console result is claimed.

## Verification

| Check | Result |
|---|---|
| Final staged source extracted without caches, external checkouts or user data | Fresh 18-step GCC build; CTest 2/2 pass |
| Executed checks | 113 portable + 152 integration = 265 |
| Independent successful-load/callback-error probe | Exactly one unload and one deinit |
| Independent unload/reload probe | Initial null frame does not re-present prior content |
| Optimized, ASan/UBSan, PowerPC big-endian qemu | 2/2 each; final focused reruns incremental |
| Fetch direct/fallback pins and existing-work preservation | Bash and PowerShell fixtures pass |
| Compile/link limit | Shared depth-2 Ninja pool, capped scripts, low priority |
| Vendored libretro header | Byte-identical to pinned upstream |
| Target | Genuine xSDK compile/link/XEX pack with portable self-tests |

The independent clean build and lifecycle probes are captured in
`2026-11-01-staged-source.log`. Builder results and upstream provenance are
in the foundation report and adjacent logs.

## Reviewed Artifact

- File: `build/correction-xbox360/default.xex`
- Size: 2,048,000 bytes; signature `XEX2`
- SHA-256: `b44b5c3e31c8d32910e53f9b6e6dbc9265b9cde0fb4a06d0ed3412f5647b632c`
- Manifest: `build/correction-xbox360/build-manifest.txt`
- SDK source: `8c58c7a3fb37bb261c5a11a8a1f4fa8a8bfd0d28`
- SDK archive SHA-256: `9b74f62c6ec25cb5a0f2263c66f3bab547a360efbb28c79faeee4a602159795a`

The SDK archive was reused, hash-recorded, and not independently rebuilt.
Build products, dependency checkouts, private orchestration and user ROMs
are excluded from Git. The shell scripts are recorded executable.

## Remaining Gates

Hardware status is **not tested**. Run the reviewed XEX on writable console
storage and return its printed log path and manifest, following
`docs/HARDWARE_TESTING.md`.

Azahar integration, ARM execution, PICA rendering, the target audio-device
sink, a PowerPC JIT and performance measurements remain future work. The
256 MiB FCRAM allocation within 512 MiB of unified memory remains unresolved.
The current headless test backend supports integer sample rates and one
fixed rate per WAV recording; future backends can implement fractional
rates and resampling through the double-valued AV interface.
