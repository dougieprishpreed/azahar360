#include "cores/azahar/azahar_adapter.h"

#include "citra_libretro/citra_libretro.h"
#include "common/file_util.h"
#include "common/settings.h"
#include "core/arm/dyncom/arm_dyncom.h"
#include "core/core.h"
#include "core/hle/service/am/am.h"
#include "core/perf_stats.h"
#include "video_core/gpu.h"
#include "video_core/census.h"
#include "video_core/profile.h"
#ifdef ENABLE_OPENGL
#include "video_core/renderer_opengl/renderer_opengl.h"
#endif
#include "video_core/renderer_software/renderer_software.h"

#if defined(AZAHAR360_WINDOWS_GL) != defined(ENABLE_OPENGL)
#error "AZAHAR360_WINDOWS_GL and ENABLE_OPENGL must be defined together"
#endif

#include <filesystem>
#include <sstream>

namespace azahar360 {
namespace {

std::string InstallStatusName(Service::AM::InstallStatus status) {
    using Service::AM::InstallStatus;
    switch (status) {
    case InstallStatus::Success: return "Success";
    case InstallStatus::ErrorFailedToOpenFile: return "ErrorFailedToOpenFile";
    case InstallStatus::ErrorFileNotFound: return "ErrorFileNotFound";
    case InstallStatus::ErrorAborted: return "ErrorAborted";
    case InstallStatus::ErrorInvalid: return "ErrorInvalid";
    case InstallStatus::ErrorEncrypted: return "ErrorEncrypted";
    case InstallStatus::ErrorCannotCheckBundle: return "ErrorCannotCheckBundle";
    }
    return "UnknownInstallStatus";
}

} // namespace

// These are the libretro ABI entry points in the pinned static overlay. The
// adapter is the only project code that reaches Azahar internals.
extern "C" {
const char* retro_get_core_name();
unsigned retro_api_version();
void retro_set_environment(retro_environment_t);
void retro_set_video_refresh(retro_video_refresh_t);
void retro_set_audio_sample(retro_audio_sample_t);
void retro_set_audio_sample_batch(retro_audio_sample_batch_t);
void retro_set_input_poll(retro_input_poll_t);
void retro_set_input_state(retro_input_state_t);
void retro_init();
void retro_deinit();
void retro_get_system_info(retro_system_info*);
void retro_get_system_av_info(retro_system_av_info*);
void retro_set_controller_port_device(unsigned, unsigned);
bool retro_load_game(const retro_game_info*);
void retro_unload_game();
void retro_reset();
void retro_run();
}

CoreInterface GetAzaharCoreInterface() {
    CoreInterface interface;
    interface.name = "Azahar";
    interface.api_version = &retro_api_version;
    interface.set_environment = &retro_set_environment;
    interface.set_video_refresh = &retro_set_video_refresh;
    interface.set_audio_sample = &retro_set_audio_sample;
    interface.set_audio_sample_batch = &retro_set_audio_sample_batch;
    interface.set_input_poll = &retro_set_input_poll;
    interface.set_input_state = &retro_set_input_state;
    interface.init = &retro_init;
    interface.deinit = &retro_deinit;
    interface.get_system_info = &retro_get_system_info;
    interface.get_system_av_info = &retro_get_system_av_info;
    interface.set_controller_port_device = &retro_set_controller_port_device;
    interface.load_game = &retro_load_game;
    interface.unload_game = &retro_unload_game;
    interface.reset = &retro_reset;
    interface.run = &retro_run;
    return interface;
}

bool ConfigureAzaharUserDirectory(const std::string& user_directory,
                                  std::string& error) {
    try {
        if (user_directory.empty()) {
            error = "user directory is empty";
            return false;
        }
        const std::filesystem::path path(user_directory);
        std::filesystem::create_directories(path);
        const auto normalized =
            std::filesystem::absolute(path).lexically_normal();
        std::string configured_path = normalized.string();
        if (configured_path.empty() ||
            configured_path.back() !=
                std::filesystem::path::preferred_separator) {
            configured_path.push_back(
                std::filesystem::path::preferred_separator);
        }
        FileUtil::SetUserPath(configured_path);
        const auto& configured =
            FileUtil::GetUserPath(FileUtil::UserPath::UserDir);
        if (configured.empty()) {
            error = "Azahar did not accept the configured user directory";
            return false;
        }
        error.clear();
        return true;
    } catch (const std::exception& exception) {
        error = std::string("configure user directory: ") + exception.what();
        return false;
    }
}

CiaInstallResult InstallAzaharCia(
    const std::string& cia_path, const std::string& user_directory,
    const std::function<void(std::size_t, std::size_t)>& progress) {
    CiaInstallResult result;
    std::string error;
    if (!ConfigureAzaharUserDirectory(user_directory, error)) {
        result.status = error;
        return result;
    }

    try {
        const auto infos = Service::AM::GetCIAInfos(cia_path);
        if (infos.Failed()) {
            result.status = "GetCIAInfos failed with code " +
                            std::to_string(infos.Code().raw);
            return result;
        }
        result.title_id = static_cast<std::uint64_t>(infos->first.tid);
        if (progress) {
            const auto callback = progress;
            result.status = InstallStatusName(Service::AM::InstallCIA(
                cia_path,
                [callback](std::size_t written, std::size_t total) {
                    callback(written, total);
                }));
        } else {
            result.status =
                InstallStatusName(Service::AM::InstallCIA(cia_path));
        }
        if (result.status != "Success") {
            return result;
        }

        const auto media_type =
            Service::AM::GetTitleMediaType(result.title_id);
        result.title_path =
            Service::AM::GetTitleContentPath(media_type, result.title_id);
        result.success = !result.title_path.empty() &&
                         std::filesystem::is_regular_file(result.title_path);
        if (!result.success) {
            result.status = "installed title has no executable .app path";
        }
    } catch (const std::exception& exception) {
        result.status = std::string("CIA install exception: ") + exception.what();
    } catch (...) {
        result.status = "unknown CIA install exception";
    }
    return result;
}

AzaharRuntimeReport ReportAzaharRuntime(bool reset_perf_stats) {
    AzaharRuntimeReport report;
    try {
        auto& system = Core::System::GetInstance();
        report.powered_on = system.IsPoweredOn();
        report.old_3ds = !Settings::values.is_new_3ds.GetValue();
        report.system_model = report.old_3ds ? "Old 3DS" : "New 3DS";
        report.renderer =
            Settings::values.graphics_api.GetValue() ==
                    Settings::GraphicsAPI::Software
                ? "Software"
                : "NonSoftware";

        if (!report.powered_on) {
            report.backend = "not running";
            return report;
        }

        report.backend_is_dyncom =
            dynamic_cast<Core::ARM_DynCom*>(&system.GetRunningCore()) != nullptr;
        report.backend = report.backend_is_dyncom ? "ARM_DynCom" : "Other";
        report.renderer_is_software =
            dynamic_cast<SwRenderer::RendererSoftware*>(
                &system.GPU().Renderer()) != nullptr;
#ifdef ENABLE_OPENGL
        if (dynamic_cast<OpenGL::RendererOpenGL*>(
                &system.GPU().Renderer()) != nullptr) {
            report.renderer = "OpenGL";
        }
#endif
        if (!report.renderer_is_software) {
            if (report.renderer != "OpenGL") {
                report.renderer = "Other";
            }
        }
        report.hardware_shaders_enabled =
            Settings::values.use_hw_shader.GetValue();

        const auto stats = reset_perf_stats ? system.GetAndResetPerfStats()
                                            : system.GetLastPerfStats();
        report.system_fps = stats.system_fps;
        report.game_fps = stats.game_fps;
        report.emulation_speed = stats.emulation_speed;
        report.time_vblank_interval = stats.time_vblank_interval;
        report.time_hle_svc = stats.time_hle_svc;
        report.time_hle_ipc = stats.time_hle_ipc;
        report.time_gpu = stats.time_gpu;
        report.time_swap = stats.time_swap;
        report.time_remaining = stats.time_remaining;
        const auto profile = VideoCore::Profile::Profiler().GetAndReset();
        report.draws = profile.draws;
        report.triangles = profile.triangles;
        report.vertices = profile.vertices;
        report.pixels_tested = profile.pixels_tested;
        report.vertex_main_thread_s =
            static_cast<double>(profile.vertex_ns) / 1'000'000'000.0;
        report.raster_main_thread_s =
            static_cast<double>(profile.raster_ns) / 1'000'000'000.0;
    } catch (const std::exception& exception) {
        report.backend = std::string("report exception: ") + exception.what();
    } catch (...) {
        report.backend = "unknown report exception";
    }
    return report;
}

void FlushAzaharCensus() {
    VideoCore::Census::Flush();
}

} // namespace azahar360
