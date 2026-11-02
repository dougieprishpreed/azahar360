#include "cores/test_core/test_core.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

namespace azahar360 {
namespace {

retro_environment_t environment_callback = nullptr;
retro_video_refresh_t video_callback = nullptr;
retro_audio_sample_t audio_sample_callback = nullptr;
retro_audio_sample_batch_t audio_batch_callback = nullptr;
retro_input_poll_t input_poll_callback = nullptr;
retro_input_state_t input_state_callback = nullptr;
retro_log_printf_t log_callback = nullptr;

TestCoreSnapshot snapshot;
std::atomic<bool> worker_environment_ok{false};
bool loaded = false;
bool need_fullpath = false;
bool hardware_mode = false;
unsigned frame_index = 0;

retro_core_option_v2_definition v2_option{};
retro_core_option_v2_definition v2_definitions[2]{};
retro_core_options_v2 v2_options{};
retro_core_option_definition legacy_definition{};
retro_core_option_definition legacy_definitions[2]{};
retro_variable legacy_variables[2]{};
retro_controller_info controller_info{};
retro_hw_render_callback active_hw_render{};

void TestHardwareContextReset() {
    ++snapshot.context_reset_count;
    snapshot.hw_framebuffer_callback_ok =
        active_hw_render.get_current_framebuffer != nullptr &&
        active_hw_render.get_current_framebuffer() != 0;
    snapshot.hw_proc_address_callback_ok =
        active_hw_render.get_proc_address != nullptr &&
        active_hw_render.get_proc_address("glSyntheticProcedure") != nullptr;
    loaded = true;
}

void TestHardwareContextDestroy() {
    ++snapshot.context_destroy_count;
}

bool OptionEnabled(const char* key) {
    if (environment_callback == nullptr) {
        return false;
    }
    retro_variable variable{key, nullptr};
    return environment_callback(RETRO_ENVIRONMENT_GET_VARIABLE, &variable) &&
           variable.value != nullptr && std::strcmp(variable.value, "1") == 0;
}

std::string OptionValue(const char* key) {
    if (environment_callback == nullptr) {
        return {};
    }
    retro_variable variable{key, nullptr};
    if (!environment_callback(RETRO_ENVIRONMENT_GET_VARIABLE, &variable) ||
        variable.value == nullptr) {
        return {};
    }
    return variable.value;
}

unsigned TestApiVersion() {
    return RETRO_API_VERSION;
}

void TestSetEnvironment(retro_environment_t callback) {
    environment_callback = callback;
    if (callback == nullptr) {
        return;
    }

    const bool v2_ok =
        callback(RETRO_ENVIRONMENT_SET_CORE_OPTIONS_V2, &v2_options);
    const bool legacy_ok =
        callback(RETRO_ENVIRONMENT_SET_CORE_OPTIONS, legacy_definitions);
    const bool legacy_variables_ok =
        callback(RETRO_ENVIRONMENT_SET_VARIABLES, legacy_variables);
    const bool controller_ok =
        callback(RETRO_ENVIRONMENT_SET_CONTROLLER_INFO, &controller_info);

    retro_log_callback logger{};
    if (callback(RETRO_ENVIRONMENT_GET_LOG_INTERFACE, &logger)) {
        log_callback = logger.log;
    }
    snapshot.set_environment_negotiated =
        v2_ok && legacy_ok && legacy_variables_ok && controller_ok &&
        log_callback != nullptr;
}

void TestSetVideo(retro_video_refresh_t callback) {
    video_callback = callback;
}

void TestSetAudio(retro_audio_sample_t callback) {
    audio_sample_callback = callback;
}

void TestSetAudioBatch(retro_audio_sample_batch_t callback) {
    audio_batch_callback = callback;
}

void TestSetInputPoll(retro_input_poll_t callback) {
    input_poll_callback = callback;
}

void TestSetInputState(retro_input_state_t callback) {
    input_state_callback = callback;
}

void TestInit() {
    ++snapshot.init_count;
    snapshot.legacy_option_value = OptionValue("test_legacy_option");
    snapshot.v2_option_value = OptionValue("test_v2_option");
    snapshot.legacy_default_ok = snapshot.legacy_option_value == "alpha";
    snapshot.v2_default_ok = snapshot.v2_option_value == "delta";

    const char* directory = nullptr;
    snapshot.has_system_directory =
        environment_callback != nullptr &&
        environment_callback(RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY, &directory) &&
        directory != nullptr;
    directory = nullptr;
    snapshot.has_save_directory =
        environment_callback != nullptr &&
        environment_callback(RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY, &directory) &&
        directory != nullptr;
    snapshot.null_environment_guard_ok =
        environment_callback != nullptr &&
        !environment_callback(RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY, nullptr);
    snapshot.bitmask_advertised =
        environment_callback != nullptr &&
        environment_callback(RETRO_ENVIRONMENT_GET_INPUT_BITMASKS, nullptr);

    retro_pixel_format format = RETRO_PIXEL_FORMAT_RGB565;
    if (environment_callback != nullptr) {
        environment_callback(RETRO_ENVIRONMENT_SET_PIXEL_FORMAT, &format);
    }

    if (log_callback != nullptr) {
        log_callback(OptionEnabled("test_throw_log_callback")
                         ? RETRO_LOG_ERROR
                         : RETRO_LOG_INFO,
                     OptionEnabled("test_throw_log_callback")
                         ? "__throw_log__"
                         : "synthetic test core initialized");
    }

    worker_environment_ok.store(false, std::memory_order_relaxed);
    std::thread worker([callback = environment_callback, logger = log_callback]() {
        const char* worker_directory = nullptr;
        const bool environment_ok =
            callback != nullptr &&
            callback(RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY,
                     &worker_directory) &&
            worker_directory != nullptr;
        if (logger != nullptr) {
            logger(RETRO_LOG_INFO, "synthetic worker callback");
        }
        worker_environment_ok.store(environment_ok, std::memory_order_release);
    });
    worker.join();
    snapshot.worker_environment_ok =
        worker_environment_ok.load(std::memory_order_acquire);

    if (environment_callback != nullptr &&
        !environment_callback(0x7FFFFFFEU, nullptr)) {
        ++snapshot.unsupported_environment_count;
    }
}

void TestDeinit() {
    ++snapshot.deinit_count;
    loaded = false;
    hardware_mode = false;
}

void TestGetSystemInfo(retro_system_info* info) {
    ++snapshot.system_info_query_count;
    need_fullpath = OptionEnabled("test_need_fullpath");
    snapshot.need_fullpath = need_fullpath;
    if (info == nullptr) {
        return;
    }
    info->library_name = "azahar360-synthetic";
    info->library_version = "1";
    info->valid_extensions = "bin";
    info->need_fullpath = need_fullpath;
    info->block_extract = false;
}

void TestGetSystemAvInfo(retro_system_av_info* info) {
    ++snapshot.av_info_query_count;
    snapshot.av_queried_after_load = loaded;
    snapshot.reported_sample_rate = 32728.0;
    snapshot.reported_fps = 59.826;
    if (info == nullptr) {
        return;
    }
    info->geometry = {8, 4, 8, 4, 2.0F};
    info->timing = {59.826, 32728.0};
}

void TestSetControllerPortDevice(unsigned port, unsigned device) {
    if (port == 0 && device == RETRO_DEVICE_JOYPAD) {
        ++snapshot.set_controller_count;
    }
}

bool TestLoadGame(const retro_game_info* game) {
    if (OptionEnabled("test_load_failure") || game == nullptr) {
        return false;
    }
    ++snapshot.load_count;
    frame_index = 0;
    if (need_fullpath) {
        snapshot.content_data_ok = game->path != nullptr && game->data == nullptr;
    } else {
        constexpr char expected[] = "synthetic-content";
        snapshot.received_content_bytes = game->size;
        snapshot.content_data_ok =
            game->data != nullptr && game->size == sizeof(expected) - 1U &&
            std::memcmp(game->data, expected, sizeof(expected) - 1U) == 0;
    }
    if (OptionEnabled("test_callback_failure_during_load") &&
        environment_callback != nullptr) {
        retro_message message{"__throw_log__", 0};
        environment_callback(RETRO_ENVIRONMENT_SET_MESSAGE, &message);
    }

    const auto context_name = OptionValue("test_hw_context");
    if (!context_name.empty()) {
        ++snapshot.hw_render_request_count;
        retro_hw_render_callback request{};
        if (context_name == "open_gl_core") {
            request.context_type = RETRO_HW_CONTEXT_OPENGL_CORE;
            request.version_major = 4;
            request.version_minor = 3;
        } else if (context_name == "vulkan") {
            request.context_type = RETRO_HW_CONTEXT_VULKAN;
            request.version_major = 1;
        } else {
            request.context_type = RETRO_HW_CONTEXT_OPENGLES3;
            request.version_major = 3;
            request.version_minor = 2;
        }
        request.context_reset = &TestHardwareContextReset;
        request.context_destroy = &TestHardwareContextDestroy;
        request.bottom_left_origin = true;
        snapshot.hw_render_accepted =
            environment_callback != nullptr &&
            environment_callback(RETRO_ENVIRONMENT_SET_HW_RENDER, &request);
        snapshot.hw_callbacks_filled =
            request.get_current_framebuffer != nullptr &&
            request.get_proc_address != nullptr;
        if (!snapshot.hw_render_accepted) {
            hardware_mode = false;
            return false;
        }
        active_hw_render = request;
        hardware_mode = true;
        return true;
    }

    hardware_mode = false;
    loaded = true;
    return true;
}

void TestUnloadGame() {
    if (loaded) {
        ++snapshot.unload_count;
    }
    loaded = false;
    hardware_mode = false;
}

void TestReset() {
    ++snapshot.reset_count;
    frame_index = 0;
}

void TestRun() {
    if (!loaded || input_poll_callback == nullptr ||
        input_state_callback == nullptr) {
        return;
    }
    ++snapshot.run_count;
    input_poll_callback();
    snapshot.input_button_mask =
        static_cast<std::uint16_t>(input_state_callback(
            0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_MASK));
    snapshot.pointer_x = input_state_callback(
        0, RETRO_DEVICE_POINTER, 0, RETRO_DEVICE_ID_POINTER_X);
    snapshot.pointer_y = input_state_callback(
        0, RETRO_DEVICE_POINTER, 0, RETRO_DEVICE_ID_POINTER_Y);
    snapshot.pointer_pressed = input_state_callback(
        0, RETRO_DEVICE_POINTER, 0, RETRO_DEVICE_ID_POINTER_PRESSED);
    snapshot.left_axis_x = input_state_callback(
        0, RETRO_DEVICE_ANALOG, RETRO_DEVICE_INDEX_ANALOG_LEFT,
        RETRO_DEVICE_ID_ANALOG_X);
    snapshot.left_axis_y = input_state_callback(
        0, RETRO_DEVICE_ANALOG, RETRO_DEVICE_INDEX_ANALOG_LEFT,
        RETRO_DEVICE_ID_ANALOG_Y);
    snapshot.right_axis_x = input_state_callback(
        0, RETRO_DEVICE_ANALOG, RETRO_DEVICE_INDEX_ANALOG_RIGHT,
        RETRO_DEVICE_ID_ANALOG_X);
    snapshot.right_axis_y = input_state_callback(
        0, RETRO_DEVICE_ANALOG, RETRO_DEVICE_INDEX_ANALOG_RIGHT,
        RETRO_DEVICE_ID_ANALOG_Y);

    constexpr std::size_t width = 8;
    constexpr std::size_t height = 4;
    constexpr std::size_t pitch = 20;
    std::vector<std::uint8_t> pixels(pitch * height, 0xA5U);
    for (std::size_t y = 0; y < height; ++y) {
        for (std::size_t x = 0; x < width; ++x) {
            const std::uint16_t red = static_cast<std::uint16_t>(
                (frame_index * 3U + x) % 32U);
            const std::uint16_t green = static_cast<std::uint16_t>(
                (frame_index * 5U + y) % 64U);
            const std::uint16_t blue = snapshot.input_button_mask != 0U
                                           ? 31U
                                           : static_cast<std::uint16_t>((x + y) % 32U);
            const std::uint16_t pixel = static_cast<std::uint16_t>(
                (red << 11U) | (green << 5U) | blue);
            std::memcpy(pixels.data() + y * pitch + x * 2U, &pixel,
                        sizeof(pixel));
        }
    }
    if (hardware_mode) {
        video_callback(RETRO_HW_FRAME_BUFFER_VALID, static_cast<unsigned>(width),
                       static_cast<unsigned>(height), 0);
        if (OptionEnabled("test_hw_null_duplicate")) {
            video_callback(nullptr, 0, 0, 0);
        }
    } else {
        const bool null_second_load =
            OptionEnabled("test_null_second_load") &&
            snapshot.load_count >= 2U && frame_index == 0U;
        if (null_second_load) {
            video_callback(nullptr, static_cast<unsigned>(width),
                           static_cast<unsigned>(height), pitch);
        } else {
            video_callback(pixels.data(), static_cast<unsigned>(width),
                           static_cast<unsigned>(height), pitch);
            if (OptionEnabled("test_null_duplicate")) {
                video_callback(nullptr, static_cast<unsigned>(width),
                               static_cast<unsigned>(height), pitch);
            }
        }
    }

    std::array<std::int16_t, 12> audio{};
    for (std::size_t sample = 0; sample < 6; ++sample) {
        const double phase =
            static_cast<double>(frame_index * 6U + sample) * 0.125;
        const auto value = static_cast<std::int16_t>(
            std::lround(std::sin(phase) * 12000.0));
        audio[sample * 2U] = value;
        audio[sample * 2U + 1U] = static_cast<std::int16_t>(value / 2);
    }
    snapshot.last_audio_frames_accepted =
        audio_batch_callback(audio.data(), std::size(audio) / 2U);
    if (OptionEnabled("test_update_av") && environment_callback != nullptr) {
        retro_game_geometry geometry{16, 8, 16, 8, 2.0F};
        environment_callback(RETRO_ENVIRONMENT_SET_GEOMETRY, &geometry);
        retro_system_av_info av_info{};
        av_info.geometry = {16, 8, 16, 8, 2.0F};
        av_info.timing = {60.0, 44100.0};
        environment_callback(RETRO_ENVIRONMENT_SET_SYSTEM_AV_INFO, &av_info);
    }
    ++frame_index;
}

CoreInterface MakeInterface() {
    CoreInterface core;
    core.name = "azahar360-synthetic";
    core.api_version = TestApiVersion;
    core.set_environment = TestSetEnvironment;
    core.set_video_refresh = TestSetVideo;
    core.set_audio_sample = TestSetAudio;
    core.set_audio_sample_batch = TestSetAudioBatch;
    core.set_input_poll = TestSetInputPoll;
    core.set_input_state = TestSetInputState;
    core.init = TestInit;
    core.deinit = TestDeinit;
    core.get_system_info = TestGetSystemInfo;
    core.get_system_av_info = TestGetSystemAvInfo;
    core.set_controller_port_device = TestSetControllerPortDevice;
    core.load_game = TestLoadGame;
    core.unload_game = TestUnloadGame;
    core.reset = TestReset;
    core.run = TestRun;
    return core;
}

CoreInterface test_core = MakeInterface();

void InitializeOptionDefinitions() {
    v2_option = {};
    v2_option.key = "test_v2_option";
    v2_option.desc = "V2 test option";
    v2_option.values[0].value = "delta";
    v2_option.values[1].value = "echo";
    v2_option.default_value = nullptr;
    v2_definitions[0] = v2_option;
    v2_options.categories = nullptr;
    v2_options.definitions = v2_definitions;

    legacy_definition = {};
    legacy_definition.key = "test_core_option";
    legacy_definition.desc = "Core test option";
    legacy_definition.values[0].value = "first";
    legacy_definition.values[1].value = "second";
    legacy_definition.default_value = nullptr;
    legacy_definitions[0] = legacy_definition;

    legacy_variables[0].key = "test_legacy_option";
    legacy_variables[0].value = "Legacy test option; alpha|beta";

    controller_info = {};
}

} // namespace

void ResetTestCore() {
    environment_callback = nullptr;
    video_callback = nullptr;
    audio_sample_callback = nullptr;
    audio_batch_callback = nullptr;
    input_poll_callback = nullptr;
    input_state_callback = nullptr;
    log_callback = nullptr;
    snapshot = {};
    loaded = false;
    need_fullpath = false;
    hardware_mode = false;
    active_hw_render = {};
    frame_index = 0;
    worker_environment_ok.store(false, std::memory_order_relaxed);
    InitializeOptionDefinitions();
}

TestCoreSnapshot GetTestCoreSnapshot() {
    return snapshot;
}

const CoreInterface* GetTestCoreInterface() {
    return &test_core;
}

} // namespace azahar360
