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

## Next Work

Run the XEX on the user's hardware and return the exact log path printed by
the title plus the manifest. Only a physical-console log advances the hardware
gate. The next software gate is a bounded Azahar/xSDK configure audit.

## Strategic Review

Read `docs/reports/2026-11-01-comprehensive-review.md` before the next
implementation phase. Opus's fresh assessment recommends freezing frontend
hardening and beginning Azahar host integration, big-endian/32-bit checks,
xSDK compile probes and a shader census without waiting for a console log.
Hardware feedback should run in parallel and gate only hardware claims.
These are review recommendations; this review session changed documentation,
not emulator code.
