#pragma once

#include "common/frame_input_script.h"
#include "platform/platform.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace azahar360::platform {

struct Xbox360PlatformOptions {
    std::string runtime_directory = "game:/azahar360-user";
    std::shared_ptr<const FrameInputScript> input_script;
};

class Xbox360Platform final : public Platform {
public:
    explicit Xbox360Platform(Xbox360PlatformOptions options);
    ~Xbox360Platform() override;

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

    bool exit_requested() const noexcept { return exit_requested_; }
    std::uint64_t frame_count() const noexcept { return frame_count_; }
    std::uint64_t last_frame_hash() const noexcept { return last_frame_hash_; }
    std::uint64_t audio_frames_dropped() const noexcept {
        return audio_frames_dropped_;
    }
    std::uint64_t dropped_frame_count() const noexcept {
        return dropped_frame_count_;
    }

    void Close() noexcept;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
    Xbox360PlatformOptions options_;
    std::vector<std::uint8_t> last_frame_;
    std::uint32_t frame_width_ = 0;
    std::uint32_t frame_height_ = 0;
    std::uint64_t frame_count_ = 0;
    std::uint64_t last_frame_hash_ = 0;
    std::uint64_t audio_frames_dropped_ = 0;
    std::uint64_t dropped_frame_count_ = 0;
    std::uint64_t back_start_since_ms_ = 0;
    std::uint64_t logged_script_frame_ =
        static_cast<std::uint64_t>(-1);
    double sample_rate_ = 0.0;
    double fps_ = 0.0;
    bool exit_requested_ = false;
    bool audio_warning_logged_ = false;
    bool closed_ = false;
};

} // namespace azahar360::platform
