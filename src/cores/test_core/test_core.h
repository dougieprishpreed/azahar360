#pragma once

#include "libretro_host/core_interface.h"

#include <cstddef>
#include <cstdint>
#include <string>

namespace azahar360 {

struct TestCoreSnapshot {
    unsigned init_count = 0;
    unsigned deinit_count = 0;
    unsigned load_count = 0;
    unsigned unload_count = 0;
    unsigned reset_count = 0;
    unsigned run_count = 0;
    unsigned hw_render_request_count = 0;
    unsigned context_reset_count = 0;
    unsigned context_destroy_count = 0;
    unsigned set_controller_count = 0;
    unsigned system_info_query_count = 0;
    unsigned av_info_query_count = 0;
    unsigned unsupported_environment_count = 0;
    std::uint16_t input_button_mask = 0;
    std::int16_t pointer_x = 0;
    std::int16_t pointer_y = 0;
    std::int16_t pointer_pressed = 0;
    std::int16_t left_axis_x = 0;
    std::int16_t left_axis_y = 0;
    std::int16_t right_axis_x = 0;
    std::int16_t right_axis_y = 0;
    std::size_t last_audio_frames_accepted = 0;
    std::size_t received_content_bytes = 0;
    double reported_sample_rate = 0.0;
    double reported_fps = 0.0;
    std::string legacy_option_value;
    std::string v2_option_value;
    bool set_environment_negotiated = false;
    bool worker_environment_ok = false;
    bool null_environment_guard_ok = false;
    bool bitmask_advertised = false;
    bool has_system_directory = false;
    bool has_save_directory = false;
    bool legacy_default_ok = false;
    bool v2_default_ok = false;
    bool content_data_ok = false;
    bool av_queried_after_load = false;
    bool need_fullpath = false;
    bool hw_render_accepted = false;
    bool hw_callbacks_filled = false;
    bool hw_framebuffer_callback_ok = false;
    bool hw_proc_address_callback_ok = false;
};

void ResetTestCore();
TestCoreSnapshot GetTestCoreSnapshot();
const CoreInterface* GetTestCoreInterface();

} // namespace azahar360
