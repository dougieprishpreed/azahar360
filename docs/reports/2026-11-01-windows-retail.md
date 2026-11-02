# Windows Retail Integration Report

Superseded by `2026-11-01-windows-retail-status.md`.

Status: **in progress; the retail title screen has not yet been achieved**.

This report separates source/build evidence from runtime evidence and makes no
hardware claim. The builder linked the real pinned Azahar libretro core into
`azahar360_windows.exe`, installed and booted the supplied homebrew CIA, and
started the supplied retail Super Mario 3D Land dump. The latest visible retail
state is the StreetPass A/OK prompt; no capture shows the game's title screen.

The mandatory 20% Job Object CPU gate and default-two-worker software renderer
patch were added after the user reported 100% CPU. Their implementation is
source-complete and syntax-parsed. Host validation passed with a nested
`cmd -> exe` fixture and exact hard-cap/kill-on-close queries. The first capped
full build linked the Windows app and stayed below the cap; its byte-layout test
then failed on missing include/link interfaces. Those interfaces are now in
source but have not been rebuilt. The previous uncapped run is not a valid final
performance or resource baseline.

The homebrew smoke passes with Dyncom, software rendering, and Old 3DS mode.
Windows compile/link, big-endian qemu-ppc, xSDK compilation, and physical Xbox
360 execution remain separate claims. Only Windows compile/link and the two
host runs listed in the status report have executed.

Known portability work in the review queue includes:

- Patches for generic architecture, native XRGB8888, little-endian
  NCSD/ExeFS/ExHeader fields, nested source/binary roots, MSVC warning policy,
  and bounded software workers.
- A byte-layout regression executable for the ExHeader fields and the existing
  little-endian `BitField` mapping.
- Big-endian qemu-ppc tests and an xSDK compile census, which require host-owned
  WSL operations.
- A future hardware renderer adaptation. The current build has
  `ENABLE_VULKAN=OFF`; Vulkan4Xenon has no compute, texel-buffer formats, or the
  Azahar shader operations needed by that path. RGBA8 sampled-image presentation
  itself is source-compatible with the audited V4X primitive, not a completed
  backend.

