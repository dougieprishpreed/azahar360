#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace azahar360 {

enum class PixelFormat {
    xrgb8888,
    rgb565,
    rgb1555,
};

struct RgbaFrame {
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    std::vector<std::uint8_t> pixels;

    std::uint64_t Fnv1a() const noexcept;
};

std::optional<RgbaFrame> ConvertFrame(const void* data, std::uint32_t width,
                                      std::uint32_t height, std::size_t pitch,
                                      PixelFormat format);

} // namespace azahar360
