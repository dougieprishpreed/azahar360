#pragma once

#include "libretro_host/core_interface.h"

#include <cstdint>
#include <functional>
#include <string>

namespace azahar360 {

struct CiaInstallResult {
    bool success = false;
    std::string status;
    std::uint64_t title_id = 0;
    std::string title_path;
};

struct AzaharRuntimeReport {
    bool powered_on = false;
    bool backend_is_dyncom = false;
    bool renderer_is_software = false;
    bool old_3ds = false;
    bool hardware_shaders_enabled = false;
    std::string backend;
    std::string renderer;
    std::string system_model;
    double system_fps = 0.0;
    double game_fps = 0.0;
    double emulation_speed = 0.0;
    double time_vblank_interval = 0.0;
    double time_hle_svc = 0.0;
    double time_hle_ipc = 0.0;
    double time_gpu = 0.0;
    double time_swap = 0.0;
    double time_remaining = 0.0;
    std::uint64_t draws = 0;
    std::uint64_t triangles = 0;
    std::uint64_t vertices = 0;
    std::uint64_t pixels_tested = 0;
    double vertex_main_thread_s = 0.0;
    double raster_main_thread_s = 0.0;
};

CoreInterface GetAzaharCoreInterface();
bool ConfigureAzaharUserDirectory(const std::string& user_directory,
                                  std::string& error);
CiaInstallResult InstallAzaharCia(
    const std::string& cia_path, const std::string& user_directory,
    const std::function<void(std::size_t, std::size_t)>& progress = {});
AzaharRuntimeReport ReportAzaharRuntime(bool reset_perf_stats);
void FlushAzaharCensus();

} // namespace azahar360
