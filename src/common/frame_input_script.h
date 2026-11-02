#pragma once

#include "common/input_mapping.h"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace azahar360 {

class FrameInputScript {
public:
    bool Parse(const std::string& text, std::string& error);
    bool LoadFile(const std::string& path, std::string& error);

    bool empty() const noexcept { return spans_.empty() && captures_.empty(); }
    void Apply(PadState& pad, std::uint64_t frame) const noexcept;
    std::vector<std::string> AppliedChanges(std::uint64_t frame) const;
    std::optional<std::string> CaptureLabel(std::uint64_t frame) const;
    bool ShouldStop(std::uint64_t frame) const noexcept;

private:
    struct Span {
        enum class Kind {
            buttons,
            left_axis,
        };
        Kind kind = Kind::buttons;
        std::uint64_t start = 0;
        std::uint64_t frames = 0;
        std::uint32_t buttons = 0;
        float x = 0.0F;
        float y = 0.0F;
        std::string source;
    };

    struct Capture {
        std::string label;
        std::uint64_t frame = 0;
    };

    std::vector<Span> spans_;
    std::vector<Capture> captures_;
    std::optional<std::uint64_t> stop_frame_;
};

} // namespace azahar360
