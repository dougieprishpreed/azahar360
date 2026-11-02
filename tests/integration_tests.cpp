#include "cores/test_core/test_core.h"
#include "libretro_host/frontend.h"
#include "platform/host/host_platform.h"
#include "test_harness.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <functional>
#include <limits>
#include <ostream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {

std::size_t checks = 0;
std::size_t failures = 0;
std::ostream* test_output = nullptr;

#define CHECK(condition)                                                        \
    do {                                                                        \
        ++checks;                                                               \
        if (!(condition)) {                                                     \
            *test_output << __FILE__ << ':' << __LINE__ << ": CHECK failed: " \
                          << #condition << '\n';                                \
            ++failures;                                                         \
        }                                                                       \
    } while (false)

azahar360::LibretroHostOptions Options(const std::string& root) {
    azahar360::LibretroHostOptions options;
    options.system_directory = root + "/system";
    options.save_directory = root + "/saves";
    options.content_directory = root + "/content";
    options.options["test_null_duplicate"] = "1";
    options.options["test_pixel_format"] = "RGB565";
    return options;
}

std::uint32_t ReadLe32(const std::filesystem::path& path, std::streamoff offset) {
    std::ifstream input(path, std::ios::binary);
    if (!input) {
        return 0;
    }
    input.seekg(offset);
    unsigned char bytes[4] = {};
    input.read(reinterpret_cast<char*>(bytes), 4);
    return static_cast<std::uint32_t>(bytes[0]) |
           (static_cast<std::uint32_t>(bytes[1]) << 8U) |
           (static_cast<std::uint32_t>(bytes[2]) << 16U) |
           (static_cast<std::uint32_t>(bytes[3]) << 24U);
}

azahar360::PadState TestPad() {
    azahar360::PadState pad;
    pad.a = true;
    pad.b = true;
    pad.x = true;
    pad.y = true;
    pad.start = true;
    pad.left_bumper = true;
    pad.left_x = 0.75F;
    pad.left_y = 1.0F;
    pad.right_x = 1.0F;
    pad.right_y = 1.0F;
    pad.touch_button = true;
    return pad;
}

class ForwardingPlatform : public azahar360::platform::Platform {
public:
    explicit ForwardingPlatform(azahar360::platform::HostPlatformOptions options)
        : inner_(std::move(options)) {}

    std::uint64_t MonotonicMilliseconds() noexcept override {
        return inner_.MonotonicMilliseconds();
    }
    bool ReadFile(const std::string& path,
                  std::vector<std::uint8_t>& bytes) const override {
        return inner_.ReadFile(path, bytes);
    }
    bool WriteFile(const std::string& path,
                   const std::vector<std::uint8_t>& bytes) override {
        return inner_.WriteFile(path, bytes);
    }
    void Log(const std::string& message) override { inner_.Log(message); }
    void ConfigureAv(double sample_rate, double fps) override {
        inner_.ConfigureAv(sample_rate, fps);
    }
    std::size_t WriteAudio(const std::int16_t* samples,
                           std::size_t frames) override {
        return inner_.WriteAudio(samples, frames);
    }
    void PresentFrame(const std::uint8_t* rgba, std::uint32_t width,
                      std::uint32_t height) override {
        inner_.PresentFrame(rgba, width, height);
    }
    azahar360::PadState ReadPad() override { return inner_.ReadPad(); }

    std::uint64_t frame_count() const noexcept { return inner_.frame_count(); }
    std::uint64_t last_frame_hash() const noexcept {
        return inner_.last_frame_hash();
    }
    std::uint64_t audio_frame_count() const noexcept {
        return inner_.audio_frame_count();
    }
    std::uint64_t pad_poll_count() const noexcept {
        return inner_.pad_poll_count();
    }
    std::uint64_t dropped_frame_count() const noexcept {
        return inner_.dropped_frame_count();
    }

protected:
    azahar360::platform::HostPlatform inner_;
};

class ThrowingLogPlatform final : public ForwardingPlatform {
public:
    explicit ThrowingLogPlatform(
        azahar360::platform::HostPlatformOptions options)
        : ForwardingPlatform(std::move(options)) {}

    void Log(const std::string& message) override {
        if (message.find("__throw_log__") != std::string::npos) {
            throw std::runtime_error("injected log sink failure");
        }
        ForwardingPlatform::Log(message);
    }
};

class PartialAudioPlatform final : public ForwardingPlatform {
public:
    PartialAudioPlatform(azahar360::platform::HostPlatformOptions options,
                         std::size_t frames_per_call)
        : ForwardingPlatform(std::move(options)),
          frames_per_call_(frames_per_call) {}

    std::size_t WriteAudio(const std::int16_t* samples,
                           std::size_t frames) override {
        const auto accepted = std::min(frames, frames_per_call_);
        if (accepted != 0) {
            accepted_samples_.insert(accepted_samples_.end(), samples,
                                     samples + accepted * 2U);
        }
        return inner_.WriteAudio(samples, accepted);
    }

    const std::vector<std::int16_t>& accepted_samples() const noexcept {
        return accepted_samples_;
    }

private:
    std::size_t frames_per_call_;
    std::vector<std::int16_t> accepted_samples_;
};

class ControlledAudioPlatform final : public ForwardingPlatform {
public:
    explicit ControlledAudioPlatform(
        azahar360::platform::HostPlatformOptions options)
        : ForwardingPlatform(std::move(options)) {}

    void AllowAudio(bool allow) noexcept { allow_audio_ = allow; }

    std::size_t WriteAudio(const std::int16_t* samples,
                           std::size_t frames) override {
        if (!allow_audio_) {
            return 0;
        }
        accepted_samples_.insert(accepted_samples_.end(), samples,
                                 samples + frames * 2U);
        return inner_.WriteAudio(samples, frames);
    }

    const std::vector<std::int16_t>& accepted_samples() const noexcept {
        return accepted_samples_;
    }

private:
    bool allow_audio_ = false;
    std::vector<std::int16_t> accepted_samples_;
};

class RecordingHardwareVideo final : public azahar360::platform::HardwareVideo {
public:
    std::function<void(const std::string&)> record;
    std::function<void()> on_destroy;
    bool create_succeeds = true;
    azahar360::platform::HardwareContextRequest context_request;
    unsigned create_count = 0;
    unsigned resize_count = 0;
    unsigned present_count = 0;
    unsigned readback_present_count = 0;
    unsigned duplicate_present_count = 0;
    unsigned destroy_count = 0;
    std::uint32_t last_width = 0;
    std::uint32_t last_height = 0;

    bool CreateContext(
        const azahar360::platform::HardwareContextRequest& request,
        std::string& error) override {
        ++create_count;
        context_request = request;
        Record("create");
        if (!create_succeeds) {
            error = "injected context creation failure";
        }
        return create_succeeds;
    }

    void ResizeFramebuffer(std::uint32_t, std::uint32_t) override {
        ++resize_count;
        Record("resize");
    }

    std::uintptr_t CurrentFramebuffer() noexcept override { return 119; }

    void* GetProcAddress(const char* name) noexcept override {
        if (name != nullptr &&
            std::string(name) == "glSyntheticProcedure") {
            return &procedure_marker_;
        }
        return nullptr;
    }

    void PresentHardwareFrame(std::uint32_t width, std::uint32_t height,
                              bool duplicate, bool readback) override {
        ++present_count;
        if (duplicate) {
            ++duplicate_present_count;
        }
        if (readback) {
            ++readback_present_count;
        }
        last_width = width == 0 ? last_width : width;
        last_height = height == 0 ? last_height : height;
        Record(duplicate ? "present-duplicate" : "present-valid");
    }

    bool LastReadback(std::vector<std::uint8_t>& rgba, std::uint32_t& width,
                      std::uint32_t& height) const override {
        if (last_width == 0 || last_height == 0) {
            return false;
        }
        width = last_width;
        height = last_height;
        rgba.assign(static_cast<std::size_t>(width) * height * 4U, 0x7FU);
        return true;
    }

    void DestroyContext() noexcept override {
        ++destroy_count;
        Record("destroy");
        if (on_destroy) {
            on_destroy();
        }
    }

private:
    static int procedure_marker_;

    void Record(const char* event) {
        if (record) {
            record(event);
        }
    }
};

int RecordingHardwareVideo::procedure_marker_ = 1;

class RecordingHardwarePlatform final : public ForwardingPlatform {
public:
    explicit RecordingHardwarePlatform(
        azahar360::platform::HostPlatformOptions options)
        : ForwardingPlatform(std::move(options)) {
        hardware_.record = [this](const std::string& event) {
            events_.push_back(event);
        };
        hardware_.on_destroy = [this] {
            destroy_snapshot_ = azahar360::GetTestCoreSnapshot();
        };
    }

    azahar360::platform::HardwareVideo* hardware_video() noexcept override {
        return &hardware_;
    }

    void HardwareFramePresented(std::uint32_t width, std::uint32_t height,
                                bool duplicate, bool readback) override {
        ++hardware_frame_count_;
        hardware_width_ = width;
        hardware_height_ = height;
        events_.push_back(duplicate ? "frame-duplicate" : "frame-valid");
        if (readback) {
            ++hardware_readback_request_count_;
        }
    }

    void HardwareFrameReadback(const std::uint8_t* rgba,
                               std::uint32_t width,
                               std::uint32_t height,
                               std::uint64_t frame) override {
        ++hardware_readback_count_;
        last_readback_frame_ = frame;
        last_readback_valid_ =
            rgba != nullptr && width == 8 && height == 4;
    }

    RecordingHardwareVideo& hardware() noexcept { return hardware_; }
    const std::vector<std::string>& events() const noexcept { return events_; }
    const azahar360::TestCoreSnapshot& destroy_snapshot() const noexcept {
        return destroy_snapshot_;
    }
    std::uint64_t hardware_frame_count() const noexcept {
        return hardware_frame_count_;
    }
    unsigned hardware_readback_count() const noexcept {
        return hardware_readback_count_;
    }
    unsigned hardware_readback_request_count() const noexcept {
        return hardware_readback_request_count_;
    }
    std::uint64_t last_readback_frame() const noexcept {
        return last_readback_frame_;
    }
    bool last_readback_valid() const noexcept { return last_readback_valid_; }

private:
    RecordingHardwareVideo hardware_;
    std::vector<std::string> events_;
    azahar360::TestCoreSnapshot destroy_snapshot_;
    std::uint64_t hardware_frame_count_ = 0;
    std::uint32_t hardware_width_ = 0;
    std::uint32_t hardware_height_ = 0;
    unsigned hardware_readback_request_count_ = 0;
    unsigned hardware_readback_count_ = 0;
    std::uint64_t last_readback_frame_ = 0;
    bool last_readback_valid_ = false;
};

void LoadSyntheticContent(azahar360::platform::Platform& platform,
                          const std::string& path) {
    const std::vector<std::uint8_t> bytes = {
        's', 'y', 'n', 't', 'h', 'e', 't', 'i', 'c',
        '-', 'c', 'o', 'n', 't', 'e', 'n', 't',
    };
    CHECK(platform.WriteFile(path, bytes));
}

} // namespace

azahar360::tests::TestSuiteResult azahar360::tests::RunIntegrationTests(
    const std::string& base, std::ostream& output) {
    test_output = &output;
    checks = 0;
    failures = 0;
    const auto suffix = std::to_string(
        std::chrono::steady_clock::now().time_since_epoch().count());
    const auto root = std::filesystem::path(base) / ("run-" + suffix);
    std::uint64_t first_run_hash = 0;

    {
        azahar360::ResetTestCore();
        azahar360::platform::HostPlatformOptions platform_options;
        platform_options.root_directory = (root / "first").string();
        platform_options.write_ppm = true;
        platform_options.write_wav = true;
        platform_options.initial_pad = TestPad();
        azahar360::platform::HostPlatform platform(platform_options);
        const auto content_path = (root / "first" / "content.bin").string();
        LoadSyntheticContent(platform, content_path);

        azahar360::LibretroHost host(
            platform, Options(platform_options.root_directory));
        CHECK(host.Initialize(*azahar360::GetTestCoreInterface()));
        CHECK(host.LoadGame(content_path));
        for (int frame = 0; frame < 3; ++frame) {
            CHECK(host.RunFrame());
        }
        CHECK(host.Reset());
        CHECK(host.frame_count() == 6);
        CHECK(host.duplicate_frame_count() == 3);
        CHECK(host.audio_frames_accepted() == 18);
        CHECK(host.unsupported_environment_count() == 1);
        CHECK(host.audio_overrun_frames() == 0);
        CHECK(host.audio_sink_short_frames() == 0);
        CHECK(platform.frame_count() == 6);
        CHECK(platform.audio_frame_count() == 18);
        CHECK(platform.pad_poll_count() == 3);
        CHECK(platform.dropped_frame_count() == 0);
        CHECK(platform.last_frame_hash() != 0);
        CHECK(host.av_info().timing.sample_rate == 32728.0);
        first_run_hash = platform.last_frame_hash();

        const auto snapshot = azahar360::GetTestCoreSnapshot();
        CHECK(snapshot.init_count == 1);
        CHECK(snapshot.load_count == 1);
        CHECK(snapshot.reset_count == 1);
        CHECK(snapshot.run_count == 3);
        CHECK(snapshot.set_controller_count == 1);
        CHECK(snapshot.system_info_query_count == 1);
        CHECK(snapshot.av_info_query_count == 1);
        CHECK(snapshot.av_queried_after_load);
        CHECK(snapshot.set_environment_negotiated);
        CHECK(snapshot.worker_environment_ok);
        CHECK(snapshot.null_environment_guard_ok);
        CHECK(snapshot.bitmask_advertised);
        CHECK(snapshot.legacy_default_ok);
        CHECK(snapshot.v2_default_ok);
        CHECK(snapshot.legacy_option_value == "alpha");
        CHECK(snapshot.v2_option_value == "delta");
        CHECK(snapshot.content_data_ok);
        CHECK(snapshot.received_content_bytes == 17);
        CHECK(snapshot.last_audio_frames_accepted == 6);
        CHECK(snapshot.has_system_directory);
        CHECK(snapshot.has_save_directory);
        for (const unsigned id : {
                 RETRO_DEVICE_ID_JOYPAD_A, RETRO_DEVICE_ID_JOYPAD_B,
                 RETRO_DEVICE_ID_JOYPAD_X, RETRO_DEVICE_ID_JOYPAD_Y}) {
            CHECK((snapshot.input_button_mask & (1U << id)) != 0);
        }
        CHECK(snapshot.left_axis_x == 24575);
        CHECK(snapshot.left_axis_y == -32767);
        CHECK(snapshot.right_axis_x == 32767);
        CHECK(snapshot.right_axis_y == -32767);
        CHECK(snapshot.pointer_pressed == 1);
        CHECK(snapshot.pointer_x > 0);
        CHECK(snapshot.pointer_y < 0);

        host.UnloadGame();
        CHECK(!host.loaded());
        host.Shutdown();
        const auto after_shutdown = azahar360::GetTestCoreSnapshot();
        CHECK(after_shutdown.unload_count == 1);
        CHECK(after_shutdown.deinit_count == 1);
        CHECK(!host.initialized());
    }

    CHECK(std::filesystem::exists(root / "first" / "logs" / "azahar360.log"));
    CHECK(std::filesystem::exists(root / "first" / "frames" / "frame-6.ppm"));
    const auto wav_path = root / "first" / "audio" / "output.wav";
    CHECK(std::filesystem::file_size(wav_path) == 116);
    CHECK(ReadLe32(wav_path, 24) == 32728);
    CHECK(ReadLe32(wav_path, 28) == 32728U * 4U);
    CHECK(ReadLe32(wav_path, 40) == 72);

    {
        azahar360::ResetTestCore();
        azahar360::platform::HostPlatformOptions platform_options;
        platform_options.root_directory = (root / "repeat").string();
        platform_options.initial_pad = TestPad();
        azahar360::platform::HostPlatform platform(platform_options);
        const auto content_path = (root / "repeat" / "content.bin").string();
        LoadSyntheticContent(platform, content_path);
        azahar360::LibretroHost host(
            platform, Options(platform_options.root_directory));
        CHECK(host.Initialize(*azahar360::GetTestCoreInterface()));
        CHECK(host.LoadGame(content_path));
        for (int frame = 0; frame < 3; ++frame) {
            CHECK(host.RunFrame());
        }
        CHECK(platform.last_frame_hash() == first_run_hash);
    }

    {
        azahar360::ResetTestCore();
        azahar360::platform::HostPlatformOptions platform_options;
        platform_options.root_directory = (root / "active").string();
        azahar360::platform::HostPlatform platform1(platform_options);
        platform_options.root_directory = (root / "active-2").string();
        azahar360::platform::HostPlatform platform2(platform_options);
        azahar360::LibretroHost host1(
            platform1, Options((root / "active").string()));
        azahar360::LibretroHost host2(
            platform2, Options((root / "active-2").string()));
        CHECK(host1.Initialize(*azahar360::GetTestCoreInterface()));
        CHECK(!host2.Initialize(*azahar360::GetTestCoreInterface()));
        CHECK(host2.last_error().find("already active") != std::string::npos);
        host1.Shutdown();
    }

    {
        azahar360::ResetTestCore();
        azahar360::platform::HostPlatformOptions platform_options;
        platform_options.root_directory = (root / "throwing").string();
        ThrowingLogPlatform platform(platform_options);
        auto options = Options(platform_options.root_directory);
        options.options["test_throw_log_callback"] = "1";
        azahar360::LibretroHost host(platform, options);
        CHECK(!host.Initialize(*azahar360::GetTestCoreInterface()));
        CHECK(host.last_error().find("callback failed") != std::string::npos);
        CHECK(!host.initialized());
    }

    {
        azahar360::ResetTestCore();
        azahar360::platform::HostPlatformOptions platform_options;
        platform_options.root_directory = (root / "partial-audio").string();
        PartialAudioPlatform platform(platform_options, 2);
        auto options = Options(platform_options.root_directory);
        options.audio_ring_frames = 4;
        azahar360::LibretroHost host(platform, options);
        const auto content_path =
            (root / "partial-audio" / "content.bin").string();
        LoadSyntheticContent(platform, content_path);
        CHECK(host.Initialize(*azahar360::GetTestCoreInterface()));
        CHECK(host.LoadGame(content_path));
        for (int frame = 0; frame < 3; ++frame) {
            CHECK(host.RunFrame());
        }
        CHECK(host.audio_overrun_frames() == 6);
        CHECK(host.audio_frames_accepted() == 12);
        CHECK(host.audio_sink_short_frames() > 0);
        CHECK(platform.accepted_samples().size() == 24);
        CHECK(platform.accepted_samples()[2] > 0);
        CHECK(platform.accepted_samples()[3] ==
              platform.accepted_samples()[2] / 2);
    }

    {
        azahar360::ResetTestCore();
        azahar360::platform::HostPlatformOptions platform_options;
        platform_options.root_directory = (root / "zero-audio").string();
        ControlledAudioPlatform platform(platform_options);
        azahar360::LibretroHost host(
            platform, Options(platform_options.root_directory));
        const auto content_path =
            (root / "zero-audio" / "content.bin").string();
        LoadSyntheticContent(platform, content_path);
        CHECK(host.Initialize(*azahar360::GetTestCoreInterface()));
        CHECK(host.LoadGame(content_path));
        CHECK(host.RunFrame());
        CHECK(host.audio_sink_short_frames() >= 6);
        CHECK(host.audio_frames_accepted() == 0);
        platform.AllowAudio(true);
        CHECK(host.RunFrame());
        CHECK(host.audio_frames_accepted() == 12);
    }

    {
        azahar360::ResetTestCore();
        azahar360::platform::HostPlatformOptions platform_options;
        platform_options.root_directory = (root / "load-failure").string();
        azahar360::platform::HostPlatform platform(platform_options);
        auto options = Options(platform_options.root_directory);
        options.options["test_load_failure"] = "1";
        azahar360::LibretroHost host(platform, options);
        CHECK(host.Initialize(*azahar360::GetTestCoreInterface()));
        CHECK(!host.LoadGame("failure.bin"));
        CHECK(!host.initialized());
        const auto snapshot = azahar360::GetTestCoreSnapshot();
        CHECK(snapshot.deinit_count == 1);
        CHECK(snapshot.unload_count == 0);
    }

    {
        azahar360::ResetTestCore();
        azahar360::platform::HostPlatformOptions platform_options;
        platform_options.root_directory =
            (root / "load-callback-failure").string();
        ThrowingLogPlatform platform(platform_options);
        auto options = Options(platform_options.root_directory);
        options.options["test_callback_failure_during_load"] = "1";
        const auto content_path =
            (root / "load-callback-failure" / "content.bin").string();
        LoadSyntheticContent(platform, content_path);
        azahar360::LibretroHost host(platform, options);
        CHECK(host.Initialize(*azahar360::GetTestCoreInterface()));
        CHECK(!host.LoadGame(content_path));
        const auto snapshot = azahar360::GetTestCoreSnapshot();
        CHECK(snapshot.load_count == 1);
        CHECK(snapshot.unload_count == 1);
        CHECK(snapshot.deinit_count == 1);
        CHECK(host.last_error().find("callback failed") != std::string::npos);
        CHECK(!host.initialized());
    }

    {
        azahar360::ResetTestCore();
        azahar360::platform::HostPlatformOptions platform_options;
        platform_options.root_directory = (root / "reload").string();
        ControlledAudioPlatform platform(platform_options);
        auto options = Options(platform_options.root_directory);
        options.options["test_null_second_load"] = "1";
        const auto content_path = (root / "reload" / "content.bin").string();
        LoadSyntheticContent(platform, content_path);
        azahar360::LibretroHost host(platform, options);
        CHECK(host.Initialize(*azahar360::GetTestCoreInterface()));
        CHECK(host.LoadGame(content_path));
        CHECK(host.RunFrame());
        CHECK(platform.frame_count() == 2);
        CHECK(host.audio_frames_accepted() == 0);
        host.UnloadGame();
        CHECK(host.frame_count() == 0);
        CHECK(host.audio_frames_accepted() == 0);
        platform.AllowAudio(true);
        CHECK(host.LoadGame(content_path));
        CHECK(host.RunFrame());
        CHECK(platform.frame_count() == 2);
        CHECK(host.frame_count() == 0);
        CHECK(host.duplicate_frame_count() == 0);
        CHECK(host.audio_frames_accepted() == 6);
    }

    {
        azahar360::ResetTestCore();
        azahar360::platform::HostPlatformOptions platform_options;
        platform_options.root_directory = (root / "fullpath").string();
        azahar360::platform::HostPlatform platform(platform_options);
        auto options = Options(platform_options.root_directory);
        options.options["test_need_fullpath"] = "1";
        azahar360::LibretroHost host(platform, options);
        CHECK(host.Initialize(*azahar360::GetTestCoreInterface()));
        CHECK(host.LoadGame("path-only-content.bin"));
        CHECK(azahar360::GetTestCoreSnapshot().content_data_ok);
    }

    {
        azahar360::ResetTestCore();
        azahar360::platform::HostPlatformOptions platform_options;
        platform_options.root_directory = (root / "av-update").string();
        azahar360::platform::HostPlatform platform(platform_options);
        auto options = Options(platform_options.root_directory);
        options.options["test_update_av"] = "1";
        azahar360::LibretroHost host(platform, options);
        const auto content_path = (root / "av-update" / "content.bin").string();
        LoadSyntheticContent(platform, content_path);
        CHECK(host.Initialize(*azahar360::GetTestCoreInterface()));
        CHECK(host.LoadGame(content_path));
        CHECK(host.RunFrame());
        CHECK(host.av_info().timing.sample_rate == 44100.0);
        CHECK(host.av_info().timing.fps == 60.0);
        CHECK(host.geometry().base_width == 16);
        CHECK(host.geometry().base_height == 8);
    }

    {
        azahar360::ResetTestCore();
        azahar360::platform::HostPlatformOptions platform_options;
        platform_options.root_directory = (root / "wav-rate").string();
        platform_options.write_wav = true;
        const auto wav_path = root / "wav-rate" / "audio" / "output.wav";
        {
            azahar360::platform::HostPlatform platform(platform_options);
            bool invalid_rejected = false;
            try {
                platform.ConfigureAv(0.0, 60.0);
            } catch (const std::invalid_argument&) {
                invalid_rejected = true;
            }
            CHECK(invalid_rejected);

            auto options = Options(platform_options.root_directory);
            options.options["test_update_av"] = "1";
            const auto content_path =
                (root / "wav-rate" / "content.bin").string();
            LoadSyntheticContent(platform, content_path);
            azahar360::LibretroHost host(platform, options);
            CHECK(host.Initialize(*azahar360::GetTestCoreInterface()));
            CHECK(host.LoadGame(content_path));
            CHECK(!host.RunFrame());
            CHECK(host.last_error().find("sample rate change") !=
                  std::string::npos);
        }
        CHECK(ReadLe32(wav_path, 24) == 32728);
    }

    {
        azahar360::ResetTestCore();
        azahar360::platform::HostPlatformOptions platform_options;
        platform_options.root_directory = (root / "hw-unavailable").string();
        azahar360::platform::HostPlatform platform(platform_options);
        auto options = Options(platform_options.root_directory);
        options.options["test_hw_context"] = "open_gl_core";
        const auto content_path =
            (root / "hw-unavailable" / "content.bin").string();
        LoadSyntheticContent(platform, content_path);
        azahar360::LibretroHost host(platform, std::move(options));
        CHECK(host.Initialize(*azahar360::GetTestCoreInterface()));
        CHECK(!host.LoadGame(content_path));
        const auto snapshot = azahar360::GetTestCoreSnapshot();
        CHECK(snapshot.hw_render_request_count == 1);
        CHECK(!snapshot.hw_render_accepted);
        CHECK(snapshot.context_reset_count == 0);
        CHECK(snapshot.context_destroy_count == 0);
    }

    for (const std::string context_name : {"vulkan", "open_gl_es"}) {
        azahar360::ResetTestCore();
        azahar360::platform::HostPlatformOptions platform_options;
        platform_options.root_directory =
            (root / ("hw-reject-" + context_name)).string();
        RecordingHardwarePlatform platform(platform_options);
        auto options = Options(platform_options.root_directory);
        options.options["test_hw_context"] = context_name;
        const auto content_path =
            (root / ("hw-reject-" + context_name) / "content.bin").string();
        LoadSyntheticContent(platform, content_path);
        azahar360::LibretroHost host(platform, std::move(options));
        CHECK(host.Initialize(*azahar360::GetTestCoreInterface()));
        CHECK(!host.LoadGame(content_path));
        const auto snapshot = azahar360::GetTestCoreSnapshot();
        CHECK(snapshot.hw_render_request_count == 1);
        CHECK(!snapshot.hw_render_accepted);
        CHECK(platform.hardware().create_count == 0);
        CHECK(snapshot.context_reset_count == 0);
        CHECK(snapshot.context_destroy_count == 0);
    }

    {
        azahar360::ResetTestCore();
        azahar360::platform::HostPlatformOptions platform_options;
        platform_options.root_directory = (root / "hw-lifecycle").string();
        RecordingHardwarePlatform platform(platform_options);
        auto options = Options(platform_options.root_directory);
        options.options["test_hw_context"] = "open_gl_core";
        options.options["test_hw_null_duplicate"] = "1";
        options.hardware_readback_requested = [](std::uint64_t frame) {
            return frame == 1;
        };
        const auto content_path =
            (root / "hw-lifecycle" / "content.bin").string();
        LoadSyntheticContent(platform, content_path);
        azahar360::LibretroHost host(platform, std::move(options));
        CHECK(host.Initialize(*azahar360::GetTestCoreInterface()));
        CHECK(host.LoadGame(content_path));
        auto snapshot = azahar360::GetTestCoreSnapshot();
        CHECK(snapshot.hw_render_accepted);
        CHECK(snapshot.hw_callbacks_filled);
        CHECK(snapshot.hw_framebuffer_callback_ok);
        CHECK(snapshot.hw_proc_address_callback_ok);
        CHECK(snapshot.context_reset_count == 1);
        CHECK(platform.hardware().create_count == 1);
        CHECK(platform.hardware().resize_count >= 1);
        CHECK(platform.hardware().context_request.major == 4);
        CHECK(platform.hardware().context_request.minor == 3);
        CHECK(platform.hardware().context_request.bottom_left_origin);

        CHECK(host.RunFrame());
        CHECK(host.frame_count() == 2);
        CHECK(host.duplicate_frame_count() == 1);
        CHECK(platform.hardware_frame_count() == 2);
        CHECK(platform.hardware_readback_request_count() == 1);
        CHECK(platform.hardware_readback_count() == 1);
        CHECK(platform.last_readback_frame() == 1);
        CHECK(platform.last_readback_valid());
        CHECK(platform.hardware().present_count == 2);
        CHECK(platform.hardware().duplicate_present_count == 1);
        CHECK(platform.hardware().readback_present_count == 1);
        CHECK(platform.frame_count() == 0);

        host.UnloadGame();
        snapshot = azahar360::GetTestCoreSnapshot();
        CHECK(!host.loaded());
        CHECK(snapshot.context_destroy_count == 1);
        CHECK(snapshot.unload_count == 1);
        CHECK(platform.hardware().destroy_count == 0);
        host.Shutdown();
        snapshot = azahar360::GetTestCoreSnapshot();
        CHECK(snapshot.context_destroy_count == 1);
        CHECK(snapshot.unload_count == 1);
        CHECK(snapshot.deinit_count == 1);
        CHECK(platform.hardware().destroy_count == 1);
        CHECK(platform.destroy_snapshot().context_destroy_count == 1);
        CHECK(platform.destroy_snapshot().unload_count == 1);
        CHECK(platform.destroy_snapshot().deinit_count == 1);
    }

    {
        azahar360::ResetTestCore();
        azahar360::platform::HostPlatformOptions platform_options;
        platform_options.root_directory = (root / "hw-load-failure").string();
        RecordingHardwarePlatform platform(platform_options);
        auto options = Options(platform_options.root_directory);
        options.options["test_hw_context"] = "open_gl_core";
        options.options["test_load_failure"] = "1";
        const auto content_path =
            (root / "hw-load-failure" / "content.bin").string();
        LoadSyntheticContent(platform, content_path);
        azahar360::LibretroHost host(platform, std::move(options));
        CHECK(host.Initialize(*azahar360::GetTestCoreInterface()));
        CHECK(!host.LoadGame(content_path));
        const auto snapshot = azahar360::GetTestCoreSnapshot();
        CHECK(platform.hardware().create_count == 0);
        CHECK(snapshot.context_reset_count == 0);
        CHECK(snapshot.context_destroy_count == 0);
    }

    {
        azahar360::ResetTestCore();
        azahar360::platform::HostPlatformOptions platform_options;
        platform_options.root_directory = (root / "explicit").string();
        azahar360::platform::HostPlatform platform(platform_options);
        auto options = Options(platform_options.root_directory);
        options.options["test_legacy_option"] = "beta";
        azahar360::LibretroHost host(platform, options);
        const auto content_path = (root / "explicit" / "content.bin").string();
        LoadSyntheticContent(platform, content_path);
        CHECK(host.Initialize(*azahar360::GetTestCoreInterface()));
        CHECK(host.LoadGame(content_path));
        CHECK(host.RunFrame());
        CHECK(azahar360::GetTestCoreSnapshot().legacy_option_value == "beta");
        host.Shutdown();
        CHECK(host.frame_count() == 0);
        CHECK(host.Initialize(*azahar360::GetTestCoreInterface()));
        CHECK(azahar360::GetTestCoreSnapshot().legacy_option_value == "beta");
        CHECK(host.LoadGame(content_path));
        CHECK(host.RunFrame());
        CHECK(host.frame_count() == 2);
        CHECK(host.duplicate_frame_count() == 1);
    }

    {
        azahar360::platform::HostPlatformOptions platform_options;
        platform_options.root_directory = (root / "audio-overflow").string();
        azahar360::platform::HostPlatform platform(platform_options);
        auto options = Options(platform_options.root_directory);
        options.audio_ring_frames = std::numeric_limits<std::size_t>::max();
        bool rejected = false;
        try {
            azahar360::LibretroHost host(platform, options);
            (void)host;
        } catch (const std::length_error&) {
            rejected = true;
        }
        CHECK(rejected);
    }

    return {checks, failures, first_run_hash};
}
