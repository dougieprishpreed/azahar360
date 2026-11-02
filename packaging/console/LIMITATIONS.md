## Technical limitations

- Graphics use the CPU software rasterizer and the xSDK GPU only to present
  the completed RGBA8 software frame. This is not a Vulkan4Xenon or PICA
  hardware renderer.
- Audio is consumed and counted, then dropped.
- HTTP/TLS/NUS and Cemuhook UDP are disabled in this console configuration.
- Speed is expected to be far below playable. The frame count, hashes, runtime
  report, and memory checkpoints in the xSDK log are the useful first results.
- The packaged configuration performs no network request and makes no
  proprietary-data transfer.
