#pragma once

#include <cstdint>
#include <optional>

namespace azahar360 {

enum class ScreenArrangement {
    stacked,
    side_by_side,
};

enum class ScalePolicy {
    fit_aspect,
    integer,
    fixed,
};

struct Viewport {
    double x = 0.0;
    double y = 0.0;
    double width = 0.0;
    double height = 0.0;
};

struct ScreenLayout {
    std::uint32_t output_width = 0;
    std::uint32_t output_height = 0;
    double scale = 0.0;
    Viewport top;
    Viewport bottom;
};

struct LayoutOptions {
    ScreenArrangement arrangement = ScreenArrangement::stacked;
    ScalePolicy scale_policy = ScalePolicy::fit_aspect;
    double fixed_scale = 1.0;
};

std::optional<ScreenLayout> CalculateScreenLayout(std::uint32_t output_width,
                                                   std::uint32_t output_height,
                                                   const LayoutOptions& options);

} // namespace azahar360
