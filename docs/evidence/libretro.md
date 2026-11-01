# libretro API Evidence

Date: 2026-11-01

Repository: <https://github.com/libretro/libretro-common>

Pinned commit: `d9597c359a5ca8399a4e244f816e7e975a92a2aa`

Vendored file: `third_party/libretro/libretro.h`

## Verified Facts

- The vendored file is unchanged from `include/libretro.h` at the pinned
  commit. Its MIT licence and copyright are at `include/libretro.h:1-28`.
- `RETRO_DEVICE_POINTER` is the touch-screen device
  (`include/libretro.h:196-197` and `include/libretro.h:270-305`).
- Pointer coordinates range from `-0x7fff` at the game image's left/top to
  `0x7fff` at its right/bottom (`include/libretro.h:270-282`). The IDs for X,
  Y, pressed, and count are at `include/libretro.h:460-466`.
- The default software format is native-endian 0RGB1555 until changed by the
  core (`include/libretro.h:9092-9102`).
- Video pitch is explicitly a byte stride (`include/libretro.h:9084-9102`).
- Audio batch data is interleaved signed 16-bit stereo and the return value is
  the number of frames processed (`include/libretro.h:9115-9125`).
- An unrecognized environment command must return `false`
  (`include/libretro.h:9074-9082`).

The frontend implements XRGB8888, RGB565, and 0RGB1555 conversion. It logs
each unsupported environment command once and leaves commands without a real
implementation unsupported.
