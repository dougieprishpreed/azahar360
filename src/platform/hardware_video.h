#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace azahar360::platform {

struct HardwareContextRequest {
    enum class Api {
        OpenGLCore,
    };
    Api api = Api::OpenGLCore;
    unsigned major = 0;
    unsigned minor = 0;
    bool depth = false;
    bool stencil = false;
    bool bottom_left_origin = false;
    bool debug = false;
};

class HardwareVideo {
public:
    virtual ~HardwareVideo() = default;
    virtual bool CreateContext(const HardwareContextRequest& request,
                               std::string& error) = 0;
    virtual void ResizeFramebuffer(std::uint32_t max_width,
                                   std::uint32_t max_height) = 0;
    virtual std::uintptr_t CurrentFramebuffer() noexcept = 0;
    virtual void* GetProcAddress(const char* name) noexcept = 0;
    virtual void PresentHardwareFrame(std::uint32_t width,
                                      std::uint32_t height, bool duplicate,
                                      bool readback) = 0;
    virtual bool LastReadback(std::vector<std::uint8_t>& rgba,
                              std::uint32_t& width,
                              std::uint32_t& height) const = 0;
    virtual void DestroyContext() noexcept = 0;
};

} // namespace azahar360::platform
