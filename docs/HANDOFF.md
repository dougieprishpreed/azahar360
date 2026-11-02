# Handoff

## State

This is the initial reviewed foundation checkpoint. Opus accepted the bounded
slice with explicit limitations, and Codex independently verified the staged
source in a clean directory. See `docs/reports/2026-11-01-acceptance.md` and
use `git log -1` for this checkout's published commit.

The review corrections implement exact libretro signatures, early
environment negotiation, process-wide callback routing with exception
containment, session-owned options/state, frame-relative persistent touch,
positional input mapping, nonlossy audio draining, overflow guards,
exact-SHA fetching, target provenance checks, shared Ninja pools, and target
self-tests.

## Pinned Inputs

| Input | Commit | Licence |
|---|---|---|
| Azahar | `e3c916e41a36ae19f7daa8a98e05492873944071` | GPL-2.0-or-later |
| xSDK | `8c58c7a3fb37bb261c5a11a8a1f4fa8a8bfd0d28` | MIT plus notices |
| Vulkan4Xenon | `df25dc50e6296d89822626b433f4080db05bccc8` | MIT |
| libretro-common | `d9597c359a5ca8399a4e244f816e7e975a92a2aa` | MIT header |

The installed xSDK source HEAD matches that commit. The reused archive was
not independently rebuilt or cryptographically tied to the source revision;
its recorded SHA-256 is:
`9b74f62c6ec25cb5a0f2263c66f3bab547a360efbb28c79faeee4a602159795a`.

## Review Focus

- Exact `retro_*` ABI and mapping to a real core.
- Immediate `set_environment` negotiation and per-session core options.
- Process-wide active-host rejection and callback exception behavior.
- Frame-relative pointer coordinates independent of frontend scaling.
- Physical Xbox by-position mapping and both analog Y signs.
- Partial and zero-accepting audio sink ordering with no silent data loss.
- Complete frame-span/ring/audio-capacity overflow rejection.
- Exact-SHA fetch and installed-xSDK provenance refusal.
- Portable test execution embedded in the real diagnostic XEX.

## Current Artifact

`build/correction-xbox360/default.xex` is a real xSDK build containing the
portable and integration self-tests. It has not been run on a console.
`build/correction-xbox360/build-manifest.txt` records provenance and artifact
hashes.

The shared Windows evidence is separate. The latest portable regression passed
CTest 3/3 and its 300-frame homebrew smoke retained
`0x86B774434505AC55`; the host-viewed Windows GL gameplay result reached
controllable World 1-1 movement and jump. See
`docs/reports/2026-11-01-windows-retail-status.md`.

The console game-capable source target is present but has not been linked. It
uses the pinned Azahar pin, patches 0001-0016, the xSDK offline network
profile, a real software-frame texture/quad presentation path, a headless BE
runner, and `tools/build/stage_xbox360.sh`. Its build manifest and map must be
produced by the host's full game link before any staging claim is made.

## Next Work

Take a fresh game snapshot, configure with the full Azahar/Xbox 360 target,
then complete the ELF/XEX link with keep-going diagnostics. Stage only the
result whose manifest says `variant=game`, whose XEX begins with `XEX2`, and
whose SHA-256 matches the manifest. Run the bounded BE headless homebrew test
when practical. Only a physical-console log advances the hardware gate.

## Historical Strategic Review

Read `docs/reports/2026-11-01-comprehensive-review.md` before the next
implementation phase. Opus's fresh assessment recommends freezing frontend
hardening and beginning Azahar host integration, big-endian/32-bit checks,
xSDK compile probes and a shader census without waiting for a console log.
Hardware feedback should run in parallel and gate only hardware claims.
These are review recommendations; this review session changed documentation,
not emulator code.

## Windows Retail Result

Windows compile/link, the real in-tree static core, golden homebrew smoke, and
controllable retail World 1-1 gameplay are verified in
`docs/reports/2026-11-01-windows-retail-status.md`. Host-reviewed GL captures
show Mario traversing the level and jumping.

The validated comfort policy selects two logical CPUs on distinct physical
cores, uses BelowNormal and kill-on-close, and supplies a hard CPU-rate
fallback. Build and emulator launches continue through
`tools/build/build_windows_azahar.ps1` and `tools/run_windows_emulator.ps1`.
The earlier 100% CPU run, session `40439`, and pre-launcher behavior are
historical details in the dated report, not current execution state.
