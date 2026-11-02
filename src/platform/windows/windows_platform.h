#pragma once

#include "common/frame_input_script.h"
#include "platform/host/host_platform.h"
#include "platform/platform.h"

#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <string>
#include <vector>

namespace azahar360::platform {

struct WindowsPlatformOptions {
    std::string runtime_directory = "runtime";
    std::string capture_directory = "runtime/captures";
    bool headless = false;
    bool write_wav = false;
    bool enable_xinput = false;
    bool gl_debug = false;
    std::uint64_t capture_interval = 60;
    std::uint64_t press_a_every = 0;
    std::shared_ptr<const FrameInputScript> input_script;
    std::string title = "Azahar360";
};

struct ProcessMemoryUsage {
    std::uint64_t peak_working_set = 0;
    std::uint64_t working_set = 0;
    std::uint64_t private_bytes = 0;
    std::uint64_t pagefile_commit = 0;
};

struct ProcessCpuTimes {
    std::uint64_t user_100ns = 0;
    std::uint64_t kernel_100ns = 0;
};

class WindowsPlatform final : public Platform {
public:
    explicit WindowsPlatform(WindowsPlatformOptions options);
    ~WindowsPlatform() override;

    std::uint64_t MonotonicMilliseconds() noexcept override;
    bool ReadFile(const std::string& path,
                  std::vector<std::uint8_t>& bytes) const override;
    bool WriteFile(const std::string& path,
                   const std::vector<std::uint8_t>& bytes) override;
    void Log(const std::string& message) override;
    void ConfigureAv(double sample_rate, double fps) override;
    std::size_t WriteAudio(const std::int16_t* samples,
                           std::size_t frames) override;
    void PresentFrame(const std::uint8_t* rgba, std::uint32_t width,
                      std::uint32_t height) override;
    PadState ReadPad() override;
    HardwareVideo* hardware_video() noexcept override;
    void HardwareFramePresented(std::uint32_t width, std::uint32_t height,
                                bool duplicate, bool readback) override;
    void HardwareFrameReadback(const std::uint8_t* rgba,
                               std::uint32_t width,
                               std::uint32_t height,
                               std::uint64_t frame) override;

    bool close_requested() const noexcept;
    std::uint64_t frame_count() const noexcept;
    std::uint64_t last_frame_hash() const noexcept;
    std::uint64_t audio_frame_count() const noexcept;
    std::uint64_t dropped_frame_count() const noexcept;
    ProcessMemoryUsage ReadProcessMemoryUsage() const;
    ProcessCpuTimes ReadProcessCpuTimes() const;
    void CaptureLastFrame(const std::string& name = "last-frame.ppm");

private:
    struct Impl;
    void WriteCapture(const std::string& path);
    void UpdateLastFrame(const std::uint8_t* rgba, std::uint32_t width,
                         std::uint32_t height);
    void WriteFrameArtifacts(std::uint64_t frame);

    WindowsPlatformOptions options_;
    HostPlatform host_;
    std::unique_ptr<Impl> impl_;
    std::unique_ptr<HardwareVideo> hardware_video_;
    std::vector<std::uint8_t> last_frame_;
    std::uint32_t frame_width_ = 0;
    std::uint32_t frame_height_ = 0;
    std::uint64_t capture_count_ = 0;
    std::uint64_t logged_script_frame_ = std::numeric_limits<std::uint64_t>::max();
    std::uint64_t hardware_frame_count_ = 0;
    std::uint64_t hardware_last_frame_hash_ = 0;
    bool hardware_frames_active_ = false;
};

} // namespace azahar360::platform
