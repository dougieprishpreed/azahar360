#pragma once

#include "platform/platform.h"

#include <cstddef>
#include <cstdint>
#include <fstream>
#include <mutex>
#include <string>
#include <vector>

namespace azahar360::platform {

struct HostPlatformOptions {
    std::string root_directory = "runtime";
    bool write_ppm = false;
    bool write_wav = false;
    PadState initial_pad;
};

class HostPlatform final : public Platform {
public:
    explicit HostPlatform(HostPlatformOptions options);
    ~HostPlatform() override;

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

    void SetPad(const PadState& pad);
    std::uint64_t frame_count() const noexcept { return frame_count_; }
    std::uint64_t last_frame_hash() const noexcept { return last_frame_hash_; }
    std::uint64_t audio_frame_count() const noexcept { return audio_frame_count_; }
    std::uint64_t pad_poll_count() const noexcept { return pad_poll_count_; }
    std::uint64_t dropped_frame_count() const noexcept { return dropped_frame_count_; }

private:
    void WritePpm(const std::string& path, const std::uint8_t* rgba,
                  std::uint32_t width, std::uint32_t height);
    void WriteWavHeader();
    void OpenWav();

    HostPlatformOptions options_;
    PadState pad_;
    std::uint64_t frame_count_ = 0;
    std::uint64_t last_frame_hash_ = 0;
    std::uint64_t audio_frame_count_ = 0;
    std::uint64_t pad_poll_count_ = 0;
    std::uint64_t dropped_frame_count_ = 0;
    std::uint32_t sample_rate_ = 0;
    std::string wav_path_;
    std::mutex log_mutex_;
    std::ofstream log_file_;
    std::ofstream wav_file_;
    bool wav_open_ = false;
};

} // namespace azahar360::platform
