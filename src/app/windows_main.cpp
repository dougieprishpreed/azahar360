#include "common/frame_input_script.h"
#include "common/ini.h"
#include "cores/azahar/azahar_adapter.h"
#include "libretro_host/frontend.h"
#include "platform/windows/windows_platform.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <limits>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <thread>

namespace {

struct CommandLine {
    std::string content;
    std::string runtime_directory = "build/windows-azahar/runtime";
    std::string user_directory;
    std::string capture_directory;
    std::string options_file;
    std::string input_script_file;
    std::uint64_t capture_interval = 300;
    std::uint64_t hash_interval = 60;
    std::uint64_t press_a_every = 0;
    std::uint64_t max_frames = 0;
    double max_wall_seconds = 0.0;
    bool install_cia = false;
    bool headless = false;
    bool record_wav = false;
    bool enable_xinput = false;
    bool unthrottled = false;
    bool gl_debug = false;
    retro_log_level log_level = RETRO_LOG_INFO;
    std::map<std::string, std::string> option_overrides;
};

[[noreturn]] void Usage(const char* program, int code) {
    std::ostream& output = code == 0 ? std::cout : std::cerr;
    output
        << "Usage: " << program << " <content> [options]\n"
        << "  --install-cia              install content as CIA, then boot its .app\n"
        << "  --user-dir PATH            Azahar writable user directory\n"
        << "  --runtime-dir PATH         log and WAV runtime root\n"
        << "  --capture-dir PATH         frame capture directory\n"
        << "  --capture-interval FRAMES  periodic PPM interval (0 disables)\n"
        << "  --hash-interval FRAMES     GL readback/hash interval (0 disables)\n"
        << "  --press-a-every FRAMES     pulse Nintendo A once at this interval\n"
        << "  --input-script PATH        frame-keyed held input and capture script\n"
        << "  --xinput                   enable XInput outside headless mode\n"
        << "  --unthrottled              disable frontend frame pacing\n"
        << "  --gl-debug                 enable KHR_debug on the GL backend\n"
        << "  --max-frames COUNT         stop after presented frames\n"
        << "  --max-wall-time SECONDS    stop after wall time\n"
        << "  --headless                 disable the Win32 window\n"
        << "  --record-wav               write runtime/audio/output.wav\n"
        << "  --options PATH             INI file of citra_* overrides\n"
        << "  --option KEY=VALUE         one core option override (repeatable)\n"
        << "  --log-level debug|info|warn|error\n"
        << "  --help\n";
    std::exit(code);
}

std::uint64_t ParseUnsigned(const std::string& text, const char* option) {
    std::size_t consumed = 0;
    const auto value = std::stoull(text, &consumed);
    if (consumed != text.size()) {
        throw std::invalid_argument(std::string(option) + " is not an integer");
    }
    return value;
}

double ParseDouble(const std::string& text, const char* option) {
    std::size_t consumed = 0;
    const auto value = std::stod(text, &consumed);
    if (consumed != text.size() || value < 0.0) {
        throw std::invalid_argument(std::string(option) +
                                    " is not a non-negative number");
    }
    return value;
}

retro_log_level ParseLogLevel(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(),
                   [](unsigned char ch) {
                       return static_cast<char>(std::tolower(ch));
                   });
    if (value == "debug") return RETRO_LOG_DEBUG;
    if (value == "info") return RETRO_LOG_INFO;
    if (value == "warn" || value == "warning") return RETRO_LOG_WARN;
    if (value == "error") return RETRO_LOG_ERROR;
    throw std::invalid_argument("unknown log level: " + value);
}

std::string TakeValue(int& index, int argc, char** argv,
                      const std::string& option) {
    if (index + 1 >= argc) {
        throw std::invalid_argument(option + " requires a value");
    }
    return argv[++index];
}

CommandLine ParseCommandLine(int argc, char** argv) {
    CommandLine parsed;
    for (int index = 1; index < argc; ++index) {
        const std::string argument = argv[index];
        if (argument == "--help" || argument == "-h") {
            Usage(argv[0], 0);
        } else if (argument == "--install-cia") {
            parsed.install_cia = true;
        } else if (argument == "--headless") {
            parsed.headless = true;
        } else if (argument == "--record-wav") {
            parsed.record_wav = true;
        } else if (argument == "--xinput") {
            parsed.enable_xinput = true;
        } else if (argument == "--unthrottled") {
            parsed.unthrottled = true;
        } else if (argument == "--gl-debug") {
            parsed.gl_debug = true;
        } else if (argument == "--user-dir") {
            parsed.user_directory = TakeValue(index, argc, argv, argument);
        } else if (argument == "--runtime-dir") {
            parsed.runtime_directory = TakeValue(index, argc, argv, argument);
        } else if (argument == "--capture-dir") {
            parsed.capture_directory = TakeValue(index, argc, argv, argument);
        } else if (argument == "--capture-interval") {
            parsed.capture_interval = ParseUnsigned(
                TakeValue(index, argc, argv, argument), "--capture-interval");
        } else if (argument == "--press-a-every") {
            parsed.press_a_every = ParseUnsigned(
                TakeValue(index, argc, argv, argument), "--press-a-every");
        } else if (argument == "--hash-interval") {
            parsed.hash_interval = ParseUnsigned(
                TakeValue(index, argc, argv, argument), "--hash-interval");
        } else if (argument == "--max-frames") {
            parsed.max_frames = ParseUnsigned(
                TakeValue(index, argc, argv, argument), "--max-frames");
        } else if (argument == "--max-wall-time" ||
                   argument == "--max-seconds") {
            parsed.max_wall_seconds = ParseDouble(
                TakeValue(index, argc, argv, argument), "--max-wall-time");
        } else if (argument == "--options") {
            parsed.options_file = TakeValue(index, argc, argv, argument);
        } else if (argument == "--input-script") {
            parsed.input_script_file =
                TakeValue(index, argc, argv, argument);
        } else if (argument == "--option") {
            const auto assignment = TakeValue(index, argc, argv, argument);
            const auto equals = assignment.find('=');
            if (equals == std::string::npos || equals == 0) {
                throw std::invalid_argument("--option requires KEY=VALUE");
            }
            parsed.option_overrides[assignment.substr(0, equals)] =
                assignment.substr(equals + 1);
        } else if (argument == "--log-level") {
            parsed.log_level =
                ParseLogLevel(TakeValue(index, argc, argv, argument));
        } else if (!argument.empty() && argument[0] == '-') {
            throw std::invalid_argument("unknown option: " + argument);
        } else if (parsed.content.empty()) {
            parsed.content = argument;
        } else {
            throw std::invalid_argument("multiple content paths were supplied");
        }
    }
    if (parsed.content.empty()) {
        throw std::invalid_argument("a content path is required");
    }
    if (parsed.user_directory.empty()) {
        parsed.user_directory =
            (std::filesystem::path(parsed.runtime_directory) / "user").string();
    }
    if (parsed.capture_directory.empty()) {
        parsed.capture_directory =
            (std::filesystem::path(parsed.runtime_directory) / "captures").string();
    }
    return parsed;
}

std::map<std::string, std::string> DefaultCoreOptions() {
    return {
        {"citra_use_cpu_jit", "disabled"},
        {"citra_use_fastinterp", "disabled"},
        {"citra_cpu_clock_percentage", "100"},
        {"citra_is_new_3ds", "Old 3DS"},
        {"citra_graphics_api",
#ifdef AZAHAR360_WINDOWS_GL
         "OpenGL"
#else
         "Software"
#endif
        },
        {"citra_use_shader_jit", "disabled"},
        {"citra_use_hw_shader", "disabled"},
        {"citra_resolution_factor", "1"},
        {"citra_audio_emulation", "hle"},
        {"citra_use_disk_shader_cache", "disabled"},
        {"citra_use_libretro_save_path", "Azahar Default"},
    };
}

void LoadOptionsFile(CommandLine& command) {
    if (command.options_file.empty()) {
        return;
    }
    azahar360::IniFile ini;
    std::string error;
    if (!ini.LoadFile(command.options_file, error)) {
        throw std::runtime_error(error);
    }
    for (const auto& [section, values] : ini.sections()) {
        (void)section;
        for (const auto& [key, value] : values) {
            command.option_overrides[key] = value;
        }
    }
}

void PrintOptions(const azahar360::LibretroHost& host) {
    std::cout << "registered core options:\n";
    for (const auto& [key, definition] : host.registered_options()) {
        const auto effective = host.effective_options().find(key);
        std::cout << "  " << key << '='
                  << (effective == host.effective_options().end()
                          ? "<missing>"
                          : effective->second);
        if (!definition.values.empty()) {
            std::cout << " choices=";
            bool first = true;
            for (const auto& value : definition.values) {
                if (!first) std::cout << '|';
                std::cout << value;
                first = false;
            }
        }
        std::cout << '\n';
    }
}

void PrintReport(const azahar360::AzaharRuntimeReport& report) {
    std::cout << "runtime: powered=" << (report.powered_on ? "yes" : "no")
              << " backend=" << report.backend
              << " renderer=" << report.renderer
              << " model=" << report.system_model
              << " hardware_shaders="
              << (report.hardware_shaders_enabled ? "enabled" : "disabled")
              << " system_fps=" << std::fixed << std::setprecision(3)
              << report.system_fps
              << " game_fps=" << report.game_fps
              << " speed=" << report.emulation_speed
              << " vblank_s=" << report.time_vblank_interval
              << " hle_svc_s=" << report.time_hle_svc
              << " hle_ipc_s=" << report.time_hle_ipc
              << " software_graphics_main_s=" << report.time_gpu
              << " swap_s=" << report.time_swap
              << " remaining_s=" << report.time_remaining
              << " draws=" << report.draws
              << " triangles=" << report.triangles
              << " vertices=" << report.vertices
              << " pixels_tested=" << report.pixels_tested
              << " vertex_main_thread_s=" << report.vertex_main_thread_s
              << " raster_main_thread_s=" << report.raster_main_thread_s
              << '\n';
    std::cout.unsetf(std::ios::floatfield);
}

void PrintMemoryCheckpoint(const azahar360::platform::WindowsPlatform& platform,
                           const std::string& checkpoint,
                           std::uint64_t frame) {
    const auto memory = platform.ReadProcessMemoryUsage();
    std::cout << "memory checkpoint: name=" << checkpoint
              << " frame=" << frame << " private_bytes="
              << memory.private_bytes << " working_set=" << memory.working_set
              << " peak_working_set=" << memory.peak_working_set
              << " pagefile_commit=" << memory.pagefile_commit << '\n';
}

} // namespace

int main(int argc, char** argv) {
    try {
        auto command = ParseCommandLine(argc, argv);
        LoadOptionsFile(command);
#ifdef AZAHAR360_WINDOWS_GL
        std::cout << "backend=Windows GL iteration backend "
                     "(not V4X/PowerPC evidence)\n";
#else
        std::cout << "backend=portable software reference\n";
#endif

        auto options = DefaultCoreOptions();
        for (const auto& [key, value] : command.option_overrides) {
            options[key] = value;
        }

        std::filesystem::create_directories(command.runtime_directory);
        std::filesystem::create_directories(command.user_directory);
        std::filesystem::create_directories(command.capture_directory);

        std::shared_ptr<azahar360::FrameInputScript> input_script;
        if (!command.input_script_file.empty()) {
            input_script = std::make_shared<azahar360::FrameInputScript>();
            auto script_error = std::string{};
            if (!input_script->LoadFile(command.input_script_file,
                                        script_error)) {
                throw std::runtime_error(script_error);
            }
        }

        auto user_error = std::string{};
        if (!azahar360::ConfigureAzaharUserDirectory(command.user_directory,
                                                    user_error)) {
            throw std::runtime_error(user_error);
        }

        std::string boot_path = command.content;
        if (command.install_cia) {
            std::size_t next_report = 0;
            const auto installed = azahar360::InstallAzaharCia(
                command.content, command.user_directory,
                [&next_report](std::size_t written, std::size_t total) {
                    if (written >= next_report || written == total) {
                        std::cout << "CIA install: " << written << '/' << total
                                  << " bytes\n";
                        next_report = written + (16U * 1024U * 1024U);
                    }
                });
            std::cout << "CIA install result: " << installed.status
                      << " title=0x" << std::hex << std::uppercase
                      << installed.title_id << std::dec << '\n';
            if (!installed.success) {
                return 2;
            }
            boot_path = installed.title_path;
        }

        azahar360::platform::WindowsPlatformOptions platform_options;
        platform_options.runtime_directory = command.runtime_directory;
        platform_options.capture_directory = command.capture_directory;
        platform_options.headless = command.headless;
        platform_options.write_wav = command.record_wav;
        platform_options.enable_xinput = command.enable_xinput;
        platform_options.gl_debug = command.gl_debug;
        platform_options.capture_interval = command.capture_interval;
        platform_options.press_a_every = command.press_a_every;
        platform_options.input_script = input_script;
        platform_options.title = "Azahar360 - " +
                                 std::filesystem::path(boot_path)
                                     .filename()
                                     .string();
        azahar360::platform::WindowsPlatform platform(platform_options);
        const auto process_start_cpu = platform.ReadProcessCpuTimes();
        PrintMemoryCheckpoint(platform, "process-start", 0);

        azahar360::LibretroHostOptions host_options;
        host_options.system_directory =
            (std::filesystem::path(command.runtime_directory) / "system").string();
        host_options.save_directory =
            (std::filesystem::path(command.runtime_directory) / "saves").string();
        host_options.content_directory =
            std::filesystem::path(boot_path).parent_path().string();
        host_options.options = std::move(options);
        host_options.minimum_log_level = command.log_level;
        host_options.validate_options = true;
        host_options.hardware_readback_requested =
            [input_script, capture_interval = command.capture_interval,
             hash_interval = command.hash_interval,
             max_frames = command.max_frames](std::uint64_t frame) {
                bool readback =
                    hash_interval != 0 && frame % hash_interval == 0;
                readback = readback ||
                           (capture_interval != 0 &&
                            frame % capture_interval == 0);
                readback = readback ||
                           (input_script &&
                            input_script->CaptureLabel(frame).has_value());
                readback = readback ||
                           (max_frames != 0 && frame == max_frames);
                return readback;
            };

        azahar360::LibretroHost host(platform, std::move(host_options));
        if (!host.Initialize(azahar360::GetAzaharCoreInterface())) {
            std::cerr << "core initialization failed: " << host.last_error()
                      << '\n';
            return 3;
        }
        PrintOptions(host);
        PrintMemoryCheckpoint(platform, "after-retro-init",
                              platform.frame_count());

        if (!host.LoadGame(boot_path)) {
            std::cerr << "content load failed: " << host.last_error() << '\n';
            return 4;
        }
        const auto loaded_report = azahar360::ReportAzaharRuntime(false);
        if (!loaded_report.powered_on) {
            std::cerr << "content did not power on after loading: "
                      << loaded_report.backend << '\n';
            platform.CaptureLastFrame("load-failure-last-frame.ppm");
            host.Shutdown();
            return 4;
        }
        std::cout << "loaded: " << boot_path << '\n';
        PrintMemoryCheckpoint(platform, "after-load-game",
                              platform.frame_count());
        std::cout << "video: " << host.geometry().base_width << 'x'
                  << host.geometry().base_height << " @ "
                  << host.av_info().timing.fps << " fps, audio "
                  << host.av_info().timing.sample_rate << " Hz\n";
        const bool frame_paced =
            !command.unthrottled && host.av_info().timing.fps > 0.0;
        std::cout << "pacing: "
                  << (frame_paced ? "paced" : "unthrottled")
                  << " target_fps=" << host.av_info().timing.fps << '\n';

        const auto start = platform.MonotonicMilliseconds();
        const auto frame_period = frame_paced
                                      ? std::chrono::duration<double>(
                                            host.av_info().timing.fps == 0.0
                                                ? 0.0
                                                : 1.0 /
                                                      host.av_info().timing.fps)
                                      : std::chrono::duration<double>(0.0);
        auto next_frame = std::chrono::steady_clock::now();
        auto next_stats = start + 2000;
        auto last_cpu = platform.ReadProcessCpuTimes();
        auto last_stats_frames = std::uint64_t{0};
        auto last_stats_time = start;
        auto logged_frame_300 = false;
        const auto deadline =
            command.max_wall_seconds > 0.0
                ? start + static_cast<std::uint64_t>(
                              command.max_wall_seconds * 1000.0)
                : std::numeric_limits<std::uint64_t>::max();

        while (!platform.close_requested()) {
            if (frame_paced) {
                const auto now_clock = std::chrono::steady_clock::now();
                if (now_clock < next_frame) {
                    std::this_thread::sleep_until(next_frame);
                }
                next_frame +=
                    std::chrono::duration_cast<std::chrono::steady_clock::duration>(
                        frame_period);
                if (next_frame < std::chrono::steady_clock::now()) {
                    next_frame = std::chrono::steady_clock::now();
                }
            }
            if (!host.RunFrame()) {
                std::cerr << "runtime failed: " << host.last_error() << '\n';
                platform.CaptureLastFrame("failure-last-frame.ppm");
                return 5;
            }
            const auto now = platform.MonotonicMilliseconds();
            if (platform.frame_count() % 60U == 0U) {
                std::cout << "frames=" << platform.frame_count()
                          << " elapsed_ms=" << (now - start) << " hash=0x"
                          << std::hex << std::uppercase
                          << platform.last_frame_hash() << std::dec << '\n';
            }
            if (!logged_frame_300 && platform.frame_count() >= 300U) {
                PrintMemoryCheckpoint(platform, "frame-300",
                                      platform.frame_count());
                logged_frame_300 = true;
            }
            if (now >= next_stats) {
                PrintReport(azahar360::ReportAzaharRuntime(true));
                PrintMemoryCheckpoint(platform, "interval", platform.frame_count());
                const auto cpu = platform.ReadProcessCpuTimes();
                const auto interval_frames =
                    platform.frame_count() - last_stats_frames;
                const auto interval_us =
                    (now - last_stats_time) * 1000U;
                const auto interval_cpu_100ns =
                    (cpu.user_100ns + cpu.kernel_100ns) -
                    (last_cpu.user_100ns + last_cpu.kernel_100ns);
                const double cpu_seconds =
                    static_cast<double>(interval_cpu_100ns) / 10'000'000.0;
                std::cout << "process cpu: user_s="
                          << static_cast<double>(cpu.user_100ns) / 10'000'000.0
                          << " kernel_s="
                          << static_cast<double>(cpu.kernel_100ns) / 10'000'000.0
                          << " interval_cpu_s=" << cpu_seconds
                          << " interval_frames=" << interval_frames
                          << " cpu_s_per_frame="
                          << (interval_frames == 0
                                  ? 0.0
                                  : cpu_seconds /
                                        static_cast<double>(interval_frames))
                          << " wall_s_per_frame="
                          << (interval_frames == 0
                                  ? 0.0
                                  : static_cast<double>(interval_us) /
                                        1'000'000.0 /
                                        static_cast<double>(interval_frames))
                          << '\n';
                last_cpu = cpu;
                last_stats_frames = platform.frame_count();
                last_stats_time = now;
                next_stats = now + 2000;
            }
            if (input_script &&
                input_script->ShouldStop(platform.frame_count())) {
                std::cout << "input script stop at frame "
                          << platform.frame_count() << '\n';
                break;
            }
            if ((command.max_frames != 0 &&
                 platform.frame_count() >= command.max_frames) ||
                now >= deadline) {
                break;
            }
        }

        const auto final_report = azahar360::ReportAzaharRuntime(true);
        PrintReport(final_report);
        PrintMemoryCheckpoint(platform, "exit", platform.frame_count());
        azahar360::FlushAzaharCensus();
        const auto final_cpu = platform.ReadProcessCpuTimes();
        const double process_cpu_seconds =
            static_cast<double>((final_cpu.user_100ns + final_cpu.kernel_100ns) -
                                (process_start_cpu.user_100ns +
                                 process_start_cpu.kernel_100ns)) /
            10'000'000.0;
        std::cout << "final: frames=" << platform.frame_count()
                  << " audio_frames=" << platform.audio_frame_count()
                  << " dropped_frames=" << platform.dropped_frame_count()
                  << " elapsed_ms="
                  << (platform.MonotonicMilliseconds() - start)
                  << " process_cpu_s=" << process_cpu_seconds
                  << " cpu_s_per_frame="
                  << (platform.frame_count() == 0
                          ? 0.0
                          : process_cpu_seconds /
                                static_cast<double>(platform.frame_count()))
                  << " hash=0x" << std::hex << std::uppercase
                  << platform.last_frame_hash() << std::dec << '\n';
        platform.CaptureLastFrame();
        host.Shutdown();
        return 0;
    } catch (const std::exception& exception) {
        std::cerr << "fatal: " << exception.what() << '\n';
        return 1;
    }
}
