# Azahar360 experimental Xbox 360 build

This package contains the experimental Azahar360 title and its own test
configuration. It is not an officially supported Azahar frontend and no
hardware run is claimed by the person who built it.

1. Copy this entire folder to `hdd:` or a writable `usb:` location.
2. Copy `azahar360.ini.sample` to `azahar360.ini`.
3. Edit `content=` so it names your own retail dump on the same drive. The
   directory and file names are examples, not included content.
4. Launch `default.xex` with your usual XEX launcher.
5. Read `default.log` beside the XEX after the run. The xSDK logger writes to
   `game:\` first and may fall back to a writable device listed by the SDK.

The console build uses Dyncom, the generic interpreter, the software
rasterizer, Old 3DS mode, and two software rasterizer workers. It presents the
RGBA8 software frame through an xSDK GPU texture and textured quad. Audio is
accepted and counted but is not rendered. HTTP/TLS/NUS and Cemuhook networking
are compiled out; games see truthful transport failures. IPv4 SOC/enet code
remains available where the xSDK exposes the required BSD socket support.

Use Back+Start held for two seconds to request shutdown, or set a positive
`max_frames` for a bounded run. `max_frames=0` means run until that button
combination is held. `software_threads` is limited to 1 through 32.

This package does not include a ROM, title key, system firmware, console save,
or other proprietary content.
