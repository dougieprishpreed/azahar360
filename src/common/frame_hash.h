#pragma once

#include <cstddef>
#include <cstdint>

namespace azahar360 {

inline std::uint64_t HashBytes(const std::uint8_t* bytes, std::size_t size) {
    std::uint64_t hash = 1469598103934665603ULL;
    for (std::size_t index = 0; index < size; ++index) {
        hash ^= bytes[index];
        hash *= 1099511628211ULL;
    }
    return hash;
}

inline std::uint64_t HashRgba(const std::uint8_t* rgba, std::uint32_t width,
                              std::uint32_t height, std::size_t pitch) {
    std::uint64_t hash = 1469598103934665603ULL;
    const std::size_t row_bytes = static_cast<std::size_t>(width) * 4U;
    for (std::uint32_t row = 0; row < height; ++row) {
        const std::uint8_t* begin = rgba + static_cast<std::size_t>(row) * pitch;
        for (std::size_t index = 0; index < row_bytes; ++index) {
            hash ^= begin[index];
            hash *= 1099511628211ULL;
        }
    }
    return hash;
}

} // namespace azahar360
