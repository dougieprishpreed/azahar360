#pragma once

#include "common/audio_ring.h"
#include "common/input_mapping.h"
#include "common/video.h"
#include "libretro_host/core_interface.h"
#include "platform/platform.h"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace azahar360 {

struct LibretroHostOptions {
    std::string system_directory;
    std::string save_directory;
    std::string content_directory;
    std::map<std::string, std::string> options;
    retro_log_level minimum_log_level = RETRO_LOG_INFO;
    bool validate_options = false;
    std::function<bool(std::uint64_t)> hardware_readback_requested;
    TouchMapping touch_mapping;
    std::size_t audio_ring_frames = 8192;
};

struct CoreOptionInfo {
    std::set<std::string> values;
};

class LibretroHost {
public:
    LibretroHost(platform::Platform& platform, LibretroHostOptions options);
    ~LibretroHost();

    LibretroHost(const LibretroHost&) = delete;
    LibretroHost& operator=(const LibretroHost&) = delete;

    bool Initialize(const CoreInterface& core);
    bool LoadGame(const std::string& path);
    bool RunFrame();
    bool Reset();
    void UnloadGame();
    void Shutdown();

    bool initialized() const noexcept { return initialized_; }
    bool loaded() const noexcept { return loaded_; }
    bool shutdown_requested() const noexcept { return shutdown_requested_; }
    bool callback_failed() const noexcept {
        return callback_failed_.load(std::memory_order_acquire);
    }
    std::string last_error() const;
    std::size_t unsupported_environment_count() const noexcept {
        return unsupported_environment_count_;
    }
    std::uint64_t duplicate_frame_count() const noexcept {
        return duplicate_frame_count_;
    }
    std::uint64_t frame_count() const noexcept { return frame_count_; }
    std::uint64_t audio_frames_accepted() const noexcept {
        return audio_frames_accepted_;
    }
    std::uint64_t audio_overrun_frames() const noexcept {
        return audio_overrun_frames_;
    }
    std::uint64_t audio_sink_short_frames() const noexcept {
        return audio_sink_short_frames_;
    }
    const retro_system_av_info& av_info() const noexcept { return av_info_; }
    const retro_game_geometry& geometry() const noexcept { return geometry_; }
    const std::map<std::string, CoreOptionInfo>& registered_options() const noexcept {
        return registered_options_;
    }
    const std::map<std::string, std::string>& effective_options() const noexcept {
        return session_options_;
    }

private:
    bool Environment(unsigned command, void* data);
    void VideoRefresh(const void* data, unsigned width, unsigned height,
                      std::size_t pitch);
    void AudioSample(std::int16_t left, std::int16_t right);
    std::size_t AudioBatch(const std::int16_t* data, std::size_t frames);
    void InputPoll();
    std::int16_t InputState(unsigned port, unsigned device, unsigned index,
                            unsigned id);
    void HandleHardwareFrame(const void* data, unsigned width,
                             unsigned height);

    static bool EnvironmentCallback(unsigned command, void* data) noexcept;
    static void VideoRefreshCallback(const void* data, unsigned width,
                                     unsigned height,
                                     std::size_t pitch) noexcept;
    static void AudioSampleCallback(std::int16_t left,
                                    std::int16_t right) noexcept;
    static std::size_t AudioBatchCallback(const std::int16_t* data,
                                          std::size_t frames) noexcept;
    static void InputPollCallback() noexcept;
    static std::int16_t InputStateCallback(unsigned port, unsigned device,
                                           unsigned index,
                                           unsigned id) noexcept;
    static std::uintptr_t RETRO_CALLCONV HardwareFramebufferCallback() noexcept;
    static retro_proc_address_t RETRO_CALLCONV
    HardwareProcAddressCallback(const char* name) noexcept;
    static void LogCallback(enum retro_log_level level, const char* format, ...) noexcept;

    bool StoreLegacyVariables(const retro_variable* variables);
    bool StoreCoreOptions(const retro_core_option_definition* options);
    bool StoreCoreOptionsV2(const retro_core_options_v2* options);
    bool ValidateConfiguredOptions();
    std::size_t AcceptAudio(const std::int16_t* samples, std::size_t frames);
    void DrainAudio();
    void ReportAudioOverrun();
    void ReportAudioSinkShort();
    void ConfigureAv(const retro_system_av_info& av_info);
    void RecordUnsupported(unsigned command);
    void SetError(const std::string& message);
    void MarkCallbackFailure(const char* operation) noexcept;
    void LogThreadSafe(const std::string& message) noexcept;
    void ResetContentState();
    void ResetSessionState();
    void ReleaseActiveHost();

    platform::Platform& platform_;
    LibretroHostOptions options_;
    std::map<std::string, std::string> configured_options_;
    std::map<std::string, std::string> session_options_;
    std::map<std::string, CoreOptionInfo> registered_options_;
    CoreInterface core_{};
    std::string core_name_;
    retro_system_info system_info_{};
    retro_system_av_info av_info_{};
    retro_game_geometry geometry_{};
    retro_hw_render_callback hardware_render_{};
    std::uint32_t hardware_width_ = 0;
    std::uint32_t hardware_height_ = 0;
    bool initialized_ = false;
    bool loaded_ = false;
    bool hardware_requested_ = false;
    bool hardware_context_created_ = false;
    bool hardware_context_reset_called_ = false;
    bool shutdown_requested_ = false;
    bool has_system_info_ = false;
    std::atomic<bool> callback_failed_{false};
    mutable std::mutex error_mutex_;
    std::string last_error_;
    std::mutex environment_mutex_;
    std::mutex log_mutex_;
    std::string last_content_path_;
    std::vector<std::uint8_t> content_bytes_;
    PixelFormat pixel_format_ = PixelFormat::rgb1555;
    std::optional<RgbaFrame> last_frame_;
    SpscRingBuffer<std::int16_t> audio_ring_;
    std::vector<std::int16_t> audio_scratch_;
    PadState pad_;
    VirtualTouchCursor touch_cursor_;
    TouchMapping touch_mapping_;
    std::set<unsigned> unsupported_environment_;
    std::size_t unsupported_environment_count_ = 0;
    std::uint64_t duplicate_frame_count_ = 0;
    std::uint64_t frame_count_ = 0;
    std::uint64_t audio_frames_accepted_ = 0;
    std::uint64_t audio_overrun_frames_ = 0;
    std::uint64_t audio_sink_short_frames_ = 0;
    std::uint64_t logged_overrun_frames_ = 0;
    std::uint64_t logged_sink_short_frames_ = 0;
};

} // namespace azahar360
