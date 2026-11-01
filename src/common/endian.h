#pragma once

#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace azahar360 {

enum class ByteOrder {
    little,
    big,
};

constexpr ByteOrder HostByteOrder() noexcept {
#if defined(_WIN32)
    return ByteOrder::little;
#elif defined(__BYTE_ORDER__) && defined(__ORDER_BIG_ENDIAN__) && defined(__ORDER_LITTLE_ENDIAN__)
#if __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
    return ByteOrder::big;
#elif __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
    return ByteOrder::little;
#else
#error Unsupported host byte order
#endif
#else
#error Host byte order is not known
#endif
}

template <typename T>
bool LoadLittleEndian(const std::uint8_t* bytes, std::size_t size_bytes,
                      std::size_t offset, T& value) noexcept {
    static_assert(std::is_unsigned<T>::value, "guest integer types are unsigned");
    static_assert(std::is_integral<T>::value, "guest integer types are integral");
    if (bytes == nullptr || offset > size_bytes || sizeof(T) > size_bytes - offset) {
        return false;
    }

    std::uint64_t result = 0;
    for (std::size_t index = 0; index < sizeof(T); ++index) {
        result |= static_cast<std::uint64_t>(bytes[offset + index])
                  << (index * 8U);
    }
    value = static_cast<T>(result);
    return true;
}

template <typename T>
bool StoreLittleEndian(std::uint8_t* bytes, std::size_t size_bytes,
                       std::size_t offset, T value) noexcept {
    static_assert(std::is_unsigned<T>::value, "guest integer types are unsigned");
    static_assert(std::is_integral<T>::value, "guest integer types are integral");
    if (bytes == nullptr || offset > size_bytes || sizeof(T) > size_bytes - offset) {
        return false;
    }

    for (std::size_t index = 0; index < sizeof(T); ++index) {
        bytes[offset + index] = static_cast<std::uint8_t>(value >> (index * 8U));
    }
    return true;
}

} // namespace azahar360
