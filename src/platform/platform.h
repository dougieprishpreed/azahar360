#pragma once

#include "common/input_mapping.h"
#include "platform/hardware_video.h"

#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace azahar360::platform {

using Mutex = std::mutex;
using ConditionVariable = std::condition_variable;
using Thread = std::thread;

class Platform {
public:
    virtual ~Platform() = default;

    virtual std::uint64_t MonotonicMilliseconds() noexcept = 0;

    virtual bool ReadFile(const std::string& path,
                          std::vector<std::uint8_t>& bytes) const = 0;
    virtual bool WriteFile(const std::string& path,
                           const std::vector<std::uint8_t>& bytes) = 0;

    virtual void Log(const std::string& message) = 0;
    virtual void ConfigureAv(double sample_rate, double fps) = 0;

    // Interleaved signed 16-bit stereo. Returns the number of frames accepted.
    virtual std::size_t WriteAudio(const std::int16_t* samples,
                                   std::size_t frames) = 0;

    // RGBA8 bytes in R, G, B, A channel order. The pointer remains valid only for
    // the duration of this call.
    virtual void PresentFrame(const std::uint8_t* rgba, std::uint32_t width,
                              std::uint32_t height) = 0;

    virtual PadState ReadPad() = 0;
    virtual HardwareVideo* hardware_video() noexcept { return nullptr; }

    // Hardware frames are already presented by HardwareVideo. These hooks let
    // a host platform apply the same frame-indexed capture policy without
    // exposing graphics API types.
    virtual void HardwareFramePresented(std::uint32_t /*width*/,
                                        std::uint32_t /*height*/,
                                        bool /*duplicate*/,
                                        bool /*readback*/) {}
    virtual void HardwareFrameReadback(const std::uint8_t* /*rgba*/,
                                       std::uint32_t /*width*/,
                                       std::uint32_t /*height*/,
                                       std::uint64_t /*frame*/) {}
};

} // namespace azahar360::platform
