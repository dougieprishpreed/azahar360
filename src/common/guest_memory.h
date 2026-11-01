#pragma once

#include "common/endian.h"

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <utility>
#include <vector>

namespace azahar360 {

class GuestMemory {
public:
    GuestMemory() = default;
    explicit GuestMemory(std::vector<std::uint8_t> bytes) : bytes_(std::move(bytes)) {}
    GuestMemory(std::initializer_list<std::uint8_t> bytes) : bytes_(bytes) {}

    template <typename T>
    bool ReadLe(std::size_t offset, T& value) const noexcept {
        return LoadLittleEndian(bytes_.data(), bytes_.size(), offset, value);
    }

    template <typename T>
    bool WriteLe(std::size_t offset, T value) noexcept {
        return StoreLittleEndian(bytes_.data(), bytes_.size(), offset, value);
    }

    const std::uint8_t* data() const noexcept { return bytes_.data(); }
    std::size_t size() const noexcept { return bytes_.size(); }

private:
    std::vector<std::uint8_t> bytes_;
};

} // namespace azahar360
