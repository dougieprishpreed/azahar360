#include "common/layout.h"

#include <algorithm>
#include <cmath>

namespace azahar360 {

std::optional<ScreenLayout> CalculateScreenLayout(std::uint32_t output_width,
                                                   std::uint32_t output_height,
                                                   const LayoutOptions& options) {
    if (output_width == 0 || output_height == 0) {
        return std::nullopt;
    }

    constexpr double top_width = 400.0;
    constexpr double screen_height = 240.0;
    constexpr double bottom_width = 320.0;
    const bool stacked = options.arrangement == ScreenArrangement::stacked;
    const double bounds_width = stacked ? 400.0 : 720.0;
    const double bounds_height = stacked ? 480.0 : 240.0;

    double scale = 0.0;
    if (options.scale_policy == ScalePolicy::fit_aspect) {
        scale = std::min(static_cast<double>(output_width) / bounds_width,
                         static_cast<double>(output_height) / bounds_height);
    } else if (options.scale_policy == ScalePolicy::integer) {
        scale = std::floor(std::min(static_cast<double>(output_width) / bounds_width,
                                    static_cast<double>(output_height) / bounds_height));
    } else {
        scale = options.fixed_scale;
    }

    if (!std::isfinite(scale) || scale <= 0.0) {
        return std::nullopt;
    }

    const double content_width = bounds_width * scale;
    const double content_height = bounds_height * scale;
    if (!std::isfinite(content_width) || !std::isfinite(content_height) ||
        content_width > output_width || content_height > output_height) {
        return std::nullopt;
    }

    ScreenLayout layout;
    layout.output_width = output_width;
    layout.output_height = output_height;
    layout.scale = scale;
    const double left = (static_cast<double>(output_width) - content_width) / 2.0;
    const double top = (static_cast<double>(output_height) - content_height) / 2.0;

    if (stacked) {
        layout.top = {left + (400.0 - top_width) * scale / 2.0, top,
                      top_width * scale, screen_height * scale};
        layout.bottom = {left + (400.0 - bottom_width) * scale / 2.0,
                         top + screen_height * scale,
                         bottom_width * scale, screen_height * scale};
    } else {
        layout.top = {left, top, top_width * scale, screen_height * scale};
        layout.bottom = {left + top_width * scale, top,
                         bottom_width * scale, screen_height * scale};
    }
    return layout;
}

} // namespace azahar360
