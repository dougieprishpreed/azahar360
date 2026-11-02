#pragma once

#include "platform/hardware_video.h"

#include <functional>
#include <memory>
#include <string>

namespace azahar360::platform {

std::unique_ptr<HardwareVideo> CreateWindowsOpenGLVideo(
    void* native_window, void* native_device_context, bool headless,
    bool debug_context, std::function<void(const std::string&)> logger);

} // namespace azahar360::platform
