#include "common/video.h"

#include <cstring>
#include <limits>

namespace azahar360 {
namespace {

template <typename T>
T LoadNativeWord(const std::uint8_t* address) noexcept {
    T value = 0;
    std::memcpy(&value, address, sizeof(value));
    return value;
}

std::uint8_t Expand5(std::uint32_t value) noexcept {
    return static_cast<std::uint8_t>((value << 3U) | (value >> 2U));
}

std::uint8_t Expand6(std::uint32_t value) noexcept {
    return static_cast<std::uint8_t>((value << 2U) | (value >> 4U));
}

} // namespace

std::uint64_t RgbaFrame::Fnv1a() const noexcept {
    std::uint64_t hash = 1469598103934665603ULL;
    for (const auto byte : pixels) {
        hash ^= byte;
        hash *= 1099511628211ULL;
    }
    return hash;
}

std::optional<RgbaFrame> ConvertFrame(const void* data, std::uint32_t width,
                                      std::uint32_t height, std::size_t pitch,
                                      PixelFormat format) {
    if (data == nullptr || width == 0 || height == 0) {
        return std::nullopt;
    }

    const std::size_t bytes_per_pixel = format == PixelFormat::xrgb8888 ? 4U : 2U;
    const std::size_t row_bytes = static_cast<std::size_t>(width) * bytes_per_pixel;
    if (row_bytes / bytes_per_pixel != width || pitch < row_bytes) {
        return std::nullopt;
    }
    if (static_cast<std::size_t>(height - 1U) >
        std::numeric_limits<std::size_t>::max() / pitch) {
        return std::nullopt;
    }
    const auto last_row_offset =
        static_cast<std::size_t>(height - 1U) * pitch;
    if (row_bytes >
        std::numeric_limits<std::size_t>::max() - last_row_offset) {
        return std::nullopt;
    }
    if (static_cast<std::size_t>(width) > std::numeric_limits<std::size_t>::max() / 4U ||
        static_cast<std::size_t>(height) >
            std::numeric_limits<std::size_t>::max() /
                (static_cast<std::size_t>(width) * 4U)) {
        return std::nullopt;
    }

    RgbaFrame frame;
    frame.width = width;
    frame.height = height;
    frame.pixels.resize(static_cast<std::size_t>(width) * height * 4U);
    const auto* source = static_cast<const std::uint8_t*>(data);

    for (std::uint32_t y = 0; y < height; ++y) {
        const auto* row = source + static_cast<std::size_t>(y) * pitch;
        for (std::uint32_t x = 0; x < width; ++x) {
            std::uint8_t red = 0;
            std::uint8_t green = 0;
            std::uint8_t blue = 0;
            if (format == PixelFormat::xrgb8888) {
                const auto pixel = LoadNativeWord<std::uint32_t>(row + x * 4U);
                red = static_cast<std::uint8_t>((pixel >> 16U) & 0xFFU);
                green = static_cast<std::uint8_t>((pixel >> 8U) & 0xFFU);
                blue = static_cast<std::uint8_t>(pixel & 0xFFU);
            } else {
                const auto pixel = LoadNativeWord<std::uint16_t>(row + x * 2U);
                if (format == PixelFormat::rgb565) {
                    red = Expand5((pixel >> 11U) & 0x1FU);
                    green = Expand6((pixel >> 5U) & 0x3FU);
                    blue = Expand5(pixel & 0x1FU);
                } else {
                    red = Expand5((pixel >> 10U) & 0x1FU);
                    green = Expand5((pixel >> 5U) & 0x1FU);
                    blue = Expand5(pixel & 0x1FU);
                }
            }
            const auto destination = (static_cast<std::size_t>(y) * width + x) * 4U;
            frame.pixels[destination] = red;
            frame.pixels[destination + 1U] = green;
            frame.pixels[destination + 2U] = blue;
            frame.pixels[destination + 3U] = 255;
        }
    }
    return frame;
}

} // namespace azahar360
