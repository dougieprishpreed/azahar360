#include "app/runtime_config.h"
#include "common/frame_input_script.h"
#include "cores/azahar/azahar_adapter.h"
#include "libretro_host/frontend.h"
#include "platform/host/host_platform.h"

#include <cstdlib>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

namespace {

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

} // namespace

int main(int argc, char** argv) {
    try {
        const std::string config_path = argc > 1 ? argv[1] : "azahar360.ini";
        azahar360::RuntimeConfig config;
        std::string error;
        if (!azahar360::LoadRuntimeConfig(config_path, config, error)) {
            std::cerr << "config error: " << error << '\n';
            return 2;
        }
        if (config.max_frames == 0) {
            std::cerr << "headless BE runs require max_frames > 0\n";
            return 2;
        }

        const std::string thread_count = std::to_string(config.software_threads);
        if (setenv("AZAHAR360_SOFTWARE_THREADS", thread_count.c_str(), 1) != 0) {
            std::cerr << "failed to set software rasterizer worker count\n";
            return 2;
        }

        std::filesystem::create_directories(config.user_directory);
        if (!azahar360::ConfigureAzaharUserDirectory(config.user_directory,
                                                     error)) {
            std::cerr << "user path error: " << error << '\n';
            return 2;
        }

        std::shared_ptr<azahar360::FrameInputScript> input_script;
        if (!config.input_script.empty()) {
            input_script = std::make_shared<azahar360::FrameInputScript>();
            if (!input_script->LoadFile(config.input_script, error)) {
                std::cerr << "input script error: " << error << '\n';
                return 2;
            }
        }

        std::string boot_path = config.content;
        if (config.content.ends_with(".cia")) {
            const auto installed = azahar360::InstallAzaharCia(
                config.content, config.user_directory);
            std::cout << "cia_install_status=" << installed.status
                      << " title=0x" << std::hex << std::uppercase
                      << installed.title_id << std::dec << '\n';
            if (!installed.success) {
                return 3;
            }
            boot_path = installed.title_path;
        }

        azahar360::platform::HostPlatformOptions platform_options;
        platform_options.root_directory = config.user_directory;
        azahar360::platform::HostPlatform platform(platform_options);

        azahar360::LibretroHostOptions host_options;
        host_options.system_directory =
            (std::filesystem::path(config.user_directory) / "system").string();
        host_options.save_directory =
            (std::filesystem::path(config.user_directory) / "saves").string();
        host_options.content_directory =
            std::filesystem::path(boot_path).parent_path().string();
        host_options.options = DefaultCoreOptions();
        host_options.validate_options = true;
        host_options.hardware_readback_requested =
            [hash_interval = config.hash_interval,
             max_frames = config.max_frames](std::uint64_t frame) {
                return (hash_interval != 0 && frame % hash_interval == 0) ||
                       frame == max_frames;
            };

        azahar360::LibretroHost host(platform, std::move(host_options));
        if (!host.Initialize(azahar360::GetAzaharCoreInterface())) {
            std::cerr << "core initialization failed: " << host.last_error()
                      << '\n';
            return 4;
        }
        if (!host.LoadGame(boot_path)) {
            std::cerr << "content load failed: " << host.last_error() << '\n';
            return 4;
        }

        auto report = azahar360::ReportAzaharRuntime(false);
        std::cout << "loaded=" << boot_path
                  << " powered=" << (report.powered_on ? "yes" : "no")
                  << " backend=" << report.backend
                  << " renderer=" << report.renderer
                  << " model=" << report.system_model << '\n';
        if (!report.powered_on) {
            return 4;
        }

        while (platform.frame_count() < config.max_frames) {
            if (input_script) {
                azahar360::PadState scripted_pad;
                input_script->Apply(scripted_pad, platform.frame_count());
                platform.SetPad(scripted_pad);
            }
            if (!host.RunFrame()) {
                std::cerr << "runtime failed: " << host.last_error() << '\n';
                return 5;
            }
            const auto frame = platform.frame_count();
            if ((config.hash_interval != 0 &&
                 frame % config.hash_interval == 0) ||
                frame == config.max_frames) {
                std::cout << "frame=" << frame << " hash=0x" << std::hex
                          << std::uppercase << std::setw(16)
                          << std::setfill('0') << platform.last_frame_hash()
                          << std::dec << std::setfill(' ') << '\n';
            }
            if (input_script && input_script->ShouldStop(frame)) {
                break;
            }
        }

        report = azahar360::ReportAzaharRuntime(true);
        std::cout << "final frames=" << platform.frame_count()
                  << " hash=0x" << std::hex << std::uppercase
                  << std::setw(16) << std::setfill('0')
                  << platform.last_frame_hash() << std::dec << std::setfill(' ')
                  << " powered=" << (report.powered_on ? "yes" : "no")
                  << " backend=" << report.backend
                  << " renderer=" << report.renderer << '\n';
        azahar360::FlushAzaharCensus();
        host.Shutdown();
        return report.powered_on ? 0 : 6;
    } catch (const std::exception& exception) {
        std::cerr << "fatal: " << exception.what() << '\n';
        azahar360::FlushAzaharCensus();
        return 1;
    }
}
