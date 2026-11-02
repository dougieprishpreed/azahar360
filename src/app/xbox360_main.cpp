#include "app/runtime_config.h"
#include "common/frame_input_script.h"
#include "cores/azahar/azahar_adapter.h"
#include "libretro_host/frontend.h"
#include "platform/xbox360/xbox360_platform.h"

#include <malloc.h>
#include <xsdk/log.h>

#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

#ifndef AZAHAR360_BUILD_ID
#define AZAHAR360_BUILD_ID "console-local"
#endif

#ifndef AZAHAR360_PATCH_QUEUE_SHA256
#define AZAHAR360_PATCH_QUEUE_SHA256 "unknown"
#endif

#ifndef AZAHAR360_SDK_COMMIT
#define AZAHAR360_SDK_COMMIT "unknown"
#endif

namespace {

constexpr const char* kConfigPath = "game:/azahar360.ini";

std::map<std::string, std::string> DefaultCoreOptions() {
    return {
        {"citra_use_cpu_jit", "disabled"},
        {"citra_use_fastinterp", "disabled"},
        {"citra_cpu_clock_percentage", "100"},
        {"citra_is_new_3ds", "Old 3DS"},
        {"citra_graphics_api", "Software"},
        {"citra_use_shader_jit", "disabled"},
        {"citra_use_hw_shader", "disabled"},
        {"citra_resolution_factor", "1"},
        {"citra_audio_emulation", "hle"},
        {"citra_use_disk_shader_cache", "disabled"},
        {"citra_use_libretro_save_path", "Azahar Default"},
    };
}

void LogMemoryCheckpoint(const char* name, std::uint64_t frame) {
    const auto heap = mallinfo();
    xsdk_log_write("azahar360 memory: name=%s frame=%llu arena=%d used=%d",
                   name, static_cast<unsigned long long>(frame), heap.arena,
                   heap.uordblks);
}

void LogReport(const azahar360::AzaharRuntimeReport& report) {
    xsdk_log_write(
        "azahar360 runtime: powered=%s backend=%s renderer=%s model=%s "
        "hardware_shaders=%s system_fps=%.3f game_fps=%.3f speed=%.3f "
        "vblank_s=%.6f hle_svc_s=%.6f hle_ipc_s=%.6f gpu_s=%.6f "
        "swap_s=%.6f remaining_s=%.6f draws=%llu triangles=%llu "
        "vertices=%llu pixels_tested=%llu vertex_main_s=%.6f "
        "raster_main_s=%.6f",
        report.powered_on ? "yes" : "no", report.backend.c_str(),
        report.renderer.c_str(), report.system_model.c_str(),
        report.hardware_shaders_enabled ? "enabled" : "disabled",
        report.system_fps, report.game_fps, report.emulation_speed,
        report.time_vblank_interval, report.time_hle_svc,
        report.time_hle_ipc, report.time_gpu, report.time_swap,
        report.time_remaining,
        static_cast<unsigned long long>(report.draws),
        static_cast<unsigned long long>(report.triangles),
        static_cast<unsigned long long>(report.vertices),
        static_cast<unsigned long long>(report.pixels_tested),
        report.vertex_main_thread_s, report.raster_main_thread_s);
}

std::string ConfiguredString(std::uint64_t value) {
    return std::to_string(value);
}

} // namespace

int main() {
    xsdk_log_write("azahar360 console: build_id=%s sdk=%s patch_queue=%s",
                   AZAHAR360_BUILD_ID, AZAHAR360_SDK_COMMIT,
                   AZAHAR360_PATCH_QUEUE_SHA256);
    xsdk_log_write("azahar360 console: log_path=%s",
                   xsdk_log_path() == nullptr ? "(null)" : xsdk_log_path());

    try {
        azahar360::RuntimeConfig config;
        std::string error;
        if (!azahar360::LoadRuntimeConfig(kConfigPath, config, error)) {
            xsdk_log_write("azahar360 console: config error: %s", error.c_str());
            return 2;
        }
        const std::string thread_count = ConfiguredString(config.software_threads);
        if (setenv("AZAHAR360_SOFTWARE_THREADS", thread_count.c_str(), 1) != 0) {
            xsdk_log_write(
                "azahar360 console: failed to set software rasterizer workers");
            return 2;
        }

        std::filesystem::create_directories(config.user_directory);
        if (!azahar360::ConfigureAzaharUserDirectory(config.user_directory,
                                                     error)) {
            xsdk_log_write("azahar360 console: user path error: %s",
                           error.c_str());
            return 2;
        }

        std::shared_ptr<azahar360::FrameInputScript> input_script;
        if (!config.input_script.empty()) {
            input_script = std::make_shared<azahar360::FrameInputScript>();
            if (!input_script->LoadFile(config.input_script, error)) {
                xsdk_log_write("azahar360 console: input script error: %s",
                               error.c_str());
                return 2;
            }
        }

        std::string boot_path = config.content;
        if (config.content.ends_with(".cia")) {
            const auto installed = azahar360::InstallAzaharCia(
                config.content, config.user_directory);
            xsdk_log_write(
                "azahar360 console: CIA install status=%s title=%016llX",
                installed.status.c_str(),
                static_cast<unsigned long long>(installed.title_id));
            if (!installed.success) {
                return 3;
            }
            boot_path = installed.title_path;
        }

        azahar360::platform::Xbox360PlatformOptions platform_options;
        platform_options.runtime_directory = config.user_directory;
        platform_options.input_script = input_script;
        azahar360::platform::Xbox360Platform platform(platform_options);
        LogMemoryCheckpoint("process-start", 0);

        azahar360::LibretroHostOptions host_options;
        host_options.system_directory = "game:/azahar360-runtime/system";
        host_options.save_directory = "game:/azahar360-runtime/saves";
        host_options.content_directory = "game:/";
        host_options.options = DefaultCoreOptions();
        host_options.minimum_log_level = RETRO_LOG_INFO;
        host_options.validate_options = true;

        azahar360::LibretroHost host(platform, std::move(host_options));
        if (!host.Initialize(azahar360::GetAzaharCoreInterface())) {
            xsdk_log_write("azahar360 console: core initialization failed: %s",
                           host.last_error().c_str());
            return 4;
        }
        LogMemoryCheckpoint("after-retro-init", platform.frame_count());

        if (!host.LoadGame(boot_path)) {
            xsdk_log_write("azahar360 console: content load failed: %s",
                           host.last_error().c_str());
            return 4;
        }
        const auto loaded_report = azahar360::ReportAzaharRuntime(false);
        LogReport(loaded_report);
        if (!loaded_report.powered_on) {
            xsdk_log_write(
                "azahar360 console: content did not power on after loading");
            host.Shutdown();
            return 4;
        }
        xsdk_log_write(
            "azahar360 console: loaded content=%s video=%ux%u fps=%.3f "
            "audio_hz=%.3f",
            boot_path.c_str(), host.geometry().base_width,
            host.geometry().base_height, host.av_info().timing.fps,
            host.av_info().timing.sample_rate);

        while (!platform.exit_requested()) {
            if (!host.RunFrame()) {
                xsdk_log_write("azahar360 console: runtime failed: %s",
                               host.last_error().c_str());
                host.Shutdown();
                return 5;
            }

            const auto frame = platform.frame_count();
            if (config.hash_interval != 0 &&
                frame % config.hash_interval == 0) {
                xsdk_log_write(
                    "azahar360 console: frame=%llu hash=%016llX",
                    static_cast<unsigned long long>(frame),
                    static_cast<unsigned long long>(
                        platform.last_frame_hash()));
            }
            if (config.log_interval_frames != 0 &&
                frame % config.log_interval_frames == 0) {
                LogReport(azahar360::ReportAzaharRuntime(true));
                LogMemoryCheckpoint("interval", frame);
            }
            if ((input_script && input_script->ShouldStop(frame)) ||
                (config.max_frames != 0 && frame >= config.max_frames)) {
                break;
            }
        }

        LogReport(azahar360::ReportAzaharRuntime(true));
        LogMemoryCheckpoint("exit", platform.frame_count());
        xsdk_log_write(
            "azahar360 console: final frames=%llu hash=%016llX "
            "audio_accepted=%llu audio_dropped=%llu dropped_frames=%llu",
            static_cast<unsigned long long>(platform.frame_count()),
            static_cast<unsigned long long>(platform.last_frame_hash()),
            static_cast<unsigned long long>(host.audio_frames_accepted()),
            static_cast<unsigned long long>(platform.audio_frames_dropped()),
            static_cast<unsigned long long>(platform.dropped_frame_count()));
        azahar360::FlushAzaharCensus();
        host.Shutdown();
        return 0;
    } catch (const std::exception& exception) {
        xsdk_log_write("azahar360 console: fatal: %s", exception.what());
        azahar360::FlushAzaharCensus();
        return 1;
    } catch (...) {
        xsdk_log_write("azahar360 console: fatal: unknown exception");
        azahar360::FlushAzaharCensus();
        return 1;
    }
}
