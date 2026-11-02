#include "libretro_host/frontend.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <utility>

namespace azahar360 {
namespace {

std::atomic<LibretroHost*> g_active_libretro_host{nullptr};

bool ValidCore(const CoreInterface& core) {
    return core.name != nullptr && core.api_version != nullptr &&
           core.set_environment != nullptr &&
           core.set_video_refresh != nullptr &&
           core.set_audio_sample != nullptr &&
           core.set_audio_sample_batch != nullptr &&
           core.set_input_poll != nullptr && core.set_input_state != nullptr &&
           core.init != nullptr && core.deinit != nullptr &&
           core.get_system_info != nullptr &&
           core.get_system_av_info != nullptr &&
           core.set_controller_port_device != nullptr &&
           core.load_game != nullptr && core.unload_game != nullptr &&
           core.reset != nullptr && core.run != nullptr;
}

std::string Trim(std::string value) {
    const auto not_space = [](unsigned char ch) {
        return ch != ' ' && ch != '\t' && ch != '\r' && ch != '\n';
    };
    value.erase(value.begin(), std::find_if(value.begin(), value.end(), not_space));
    value.erase(std::find_if(value.rbegin(), value.rend(), not_space).base(),
                value.end());
    return value;
}

std::string LegacyDefault(const char* raw_value) {
    if (raw_value == nullptr) {
        return {};
    }
    const std::string raw = raw_value;
    const auto semicolon = raw.find(';');
    if (semicolon == std::string::npos) {
        return {};
    }
    const auto choices = raw.substr(semicolon + 1U);
    const auto pipe = choices.find('|');
    return Trim(pipe == std::string::npos ? choices : choices.substr(0, pipe));
}

template <typename Definition>
std::string FirstValue(const Definition& definition) {
    for (std::size_t index = 0; index < RETRO_NUM_CORE_OPTION_VALUES_MAX;
         ++index) {
        if (definition.values[index].value == nullptr) {
            break;
        }
        return definition.values[index].value;
    }
    return {};
}

std::size_t RingSamples(std::size_t frames) {
    if (frames == 0 || frames > std::numeric_limits<std::size_t>::max() / 2U) {
        throw std::length_error("audio ring frame count is invalid");
    }
    return frames * 2U;
}

std::uint64_t SaturatingAdd(std::uint64_t value, std::uint64_t add) noexcept {
    return value > std::numeric_limits<std::uint64_t>::max() - add
               ? std::numeric_limits<std::uint64_t>::max()
               : value + add;
}

} // namespace

LibretroHost::LibretroHost(platform::Platform& platform,
                           LibretroHostOptions options)
    : platform_(platform),
      options_(std::move(options)),
      configured_options_(options_.options),
      session_options_(options_.options),
      audio_ring_(RingSamples(options_.audio_ring_frames)) {
    touch_mapping_ = options_.touch_mapping;
    audio_scratch_.resize(std::min<std::size_t>(audio_ring_.capacity(), 4096U));
}

LibretroHost::~LibretroHost() {
    try {
        Shutdown();
    } catch (...) {
        ReleaseActiveHost();
    }
}

bool LibretroHost::Initialize(const CoreInterface& core) {
    if (initialized_) {
        SetError("core is already initialized");
        return false;
    }
    if (!ValidCore(core)) {
        SetError("incomplete core interface");
        return false;
    }

    LibretroHost* expected = nullptr;
    if (!g_active_libretro_host.compare_exchange_strong(
            expected, this, std::memory_order_acq_rel)) {
        SetError("another libretro host is already active");
        return false;
    }

    try {
        if (core.api_version() != RETRO_API_VERSION) {
            SetError("unsupported libretro API version");
            ReleaseActiveHost();
            return false;
        }

        ResetSessionState();
        SetError("");
        core_ = core;
        core_name_ = core.name;

        // Some real cores negotiate options directly inside set_environment.
        core_.set_environment(&LibretroHost::EnvironmentCallback);
        core_.set_video_refresh(&LibretroHost::VideoRefreshCallback);
        core_.set_audio_sample(&LibretroHost::AudioSampleCallback);
        core_.set_audio_sample_batch(&LibretroHost::AudioBatchCallback);
        core_.set_input_poll(&LibretroHost::InputPollCallback);
        core_.set_input_state(&LibretroHost::InputStateCallback);

        if (callback_failed()) {
            ReleaseActiveHost();
            return false;
        }
        if (!ValidateConfiguredOptions()) {
            ReleaseActiveHost();
            return false;
        }

        initialized_ = true;
        core_.init();
        if (callback_failed()) {
            Shutdown();
            return false;
        }

        retro_system_info info{};
        core_.get_system_info(&info);
        if (callback_failed()) {
            Shutdown();
            return false;
        }
        system_info_ = info;
        has_system_info_ = true;
        core_.set_controller_port_device(0, RETRO_DEVICE_JOYPAD);
        LogThreadSafe("initialized core: " + core_name_);
        if (callback_failed()) {
            Shutdown();
            return false;
        }
        return true;
    } catch (const std::exception& error) {
        SetError(std::string("core initialization exception: ") + error.what());
        try {
            Shutdown();
        } catch (...) {
            ReleaseActiveHost();
        }
        return false;
    } catch (...) {
        SetError("unknown exception escaped core initialization");
        try {
            Shutdown();
        } catch (...) {
            ReleaseActiveHost();
        }
        return false;
    }
}

bool LibretroHost::LoadGame(const std::string& path) {
    if (!initialized_ || loaded_ || !has_system_info_) {
        SetError(!initialized_ ? "core is not initialized" : "game is already loaded");
        return false;
    }

    try {
        retro_game_info game{};
        last_content_path_ = path;
        game.path = last_content_path_.c_str();
        if (!system_info_.need_fullpath) {
            content_bytes_.clear();
            if (!platform_.ReadFile(path, content_bytes_)) {
                SetError("cannot read content for a need_fullpath=false core");
                Shutdown();
                return false;
            }
            game.data = content_bytes_.data();
            game.size = content_bytes_.size();
        }

        const bool load_succeeded = core_.load_game(&game);
        if (load_succeeded) {
            loaded_ = true;
        } else {
            SetError("core failed to load content");
        }
        if (!load_succeeded || callback_failed()) {
            Shutdown();
            return false;
        }

        retro_system_av_info av_info{};
        core_.get_system_av_info(&av_info);
        if (callback_failed()) {
            Shutdown();
            return false;
        }
        ConfigureAv(av_info);
        if (hardware_requested_) {
            auto* hardware = platform_.hardware_video();
            if (hardware == nullptr) {
                SetError("hardware renderer requested without a video backend");
                Shutdown();
                return false;
            }
            platform::HardwareContextRequest request;
            request.api = platform::HardwareContextRequest::Api::OpenGLCore;
            request.major = hardware_render_.version_major;
            request.minor = hardware_render_.version_minor;
            request.depth = hardware_render_.depth;
            request.stencil = hardware_render_.stencil;
            request.bottom_left_origin = hardware_render_.bottom_left_origin;
            request.debug = hardware_render_.debug_context;
            auto context_error = std::string{};
            if (!hardware->CreateContext(request, context_error)) {
                SetError("hardware context creation failed: " + context_error);
                Shutdown();
                return false;
            }
            hardware_context_created_ = true;
            hardware->ResizeFramebuffer(av_info.geometry.max_width,
                                        av_info.geometry.max_height);
            if (hardware_render_.context_reset == nullptr) {
                SetError("hardware core did not provide context_reset");
                Shutdown();
                return false;
            }
            hardware_context_reset_called_ = true;
            hardware_render_.context_reset();
            if (callback_failed()) {
                Shutdown();
                return false;
            }
        }
        SetError("");
        LogThreadSafe("loaded content: " + path);
        return !callback_failed();
    } catch (const std::exception& error) {
        SetError(std::string("content loading exception: ") + error.what());
        try {
            Shutdown();
        } catch (...) {
            ReleaseActiveHost();
        }
        return false;
    } catch (...) {
        SetError("unknown exception escaped content loading");
        try {
            Shutdown();
        } catch (...) {
            ReleaseActiveHost();
        }
        return false;
    }
}

bool LibretroHost::RunFrame() {
    if (!initialized_ || !loaded_) {
        SetError("run requested before initialization and load");
        return false;
    }
    if (callback_failed()) {
        SetError("a previous libretro callback failed");
        return false;
    }
    if (shutdown_requested_) {
        SetError("core requested shutdown");
        return false;
    }

    try {
        DrainAudio();
        core_.run();
        DrainAudio();
    } catch (const std::exception& error) {
        SetError(std::string("core run exception: ") + error.what());
        return false;
    } catch (...) {
        SetError("unknown exception escaped core run");
        return false;
    }
    if (shutdown_requested_) {
        SetError("core requested shutdown");
        return false;
    }
    if (callback_failed()) {
        if (last_error().empty()) {
            SetError("libretro callback failed");
        }
        return false;
    }
    return true;
}

bool LibretroHost::Reset() {
    if (!initialized_ || !loaded_) {
        SetError("reset requested before initialization and load");
        return false;
    }
    try {
        core_.reset();
    } catch (const std::exception& error) {
        SetError(std::string("core reset exception: ") + error.what());
        return false;
    } catch (...) {
        SetError("unknown exception escaped core reset");
        return false;
    }
    if (callback_failed()) {
        return false;
    }
    LogThreadSafe("core reset");
    return true;
}

void LibretroHost::UnloadGame() {
    if (initialized_ && loaded_) {
        if (hardware_context_reset_called_) {
            hardware_context_reset_called_ = false;
            if (hardware_render_.context_destroy != nullptr) {
                try {
                    hardware_render_.context_destroy();
                } catch (const std::exception& error) {
                    SetError(std::string("hardware context destroy exception: ") +
                             error.what());
                } catch (...) {
                    SetError("unknown exception escaped hardware context destroy");
                }
            }
        }
        try {
            core_.unload_game();
        } catch (const std::exception& error) {
            SetError(std::string("core unload exception: ") + error.what());
        } catch (...) {
            SetError("unknown exception escaped core unload");
        }
        loaded_ = false;
        ResetContentState();
        LogThreadSafe("unloaded content");
    }
}

void LibretroHost::Shutdown() {
    UnloadGame();
    if (initialized_) {
        try {
            core_.deinit();
        } catch (const std::exception& error) {
            SetError(std::string("core deinit exception: ") + error.what());
        } catch (...) {
            SetError("unknown exception escaped core deinit");
        }
    }
    if (hardware_context_created_) {
        hardware_context_created_ = false;
        if (auto* hardware = platform_.hardware_video()) {
            hardware->DestroyContext();
        }
    }
    if (!core_name_.empty()) {
        LogThreadSafe("deinitialized core: " + core_name_);
    }
    ReleaseActiveHost();
    ResetSessionState();
}

std::string LibretroHost::last_error() const {
    std::lock_guard<std::mutex> lock(error_mutex_);
    return last_error_;
}

void LibretroHost::SetError(const std::string& message) {
    std::lock_guard<std::mutex> lock(error_mutex_);
    try {
        last_error_ = message;
    } catch (...) {
        last_error_ = "error string allocation failed";
    }
}

void LibretroHost::MarkCallbackFailure(const char* operation) noexcept {
    callback_failed_.store(true, std::memory_order_release);
    try {
        std::lock_guard<std::mutex> lock(error_mutex_);
        last_error_ = operation == nullptr ? "libretro callback failed"
                                           : std::string("libretro callback failed: ") +
                                                 operation;
    } catch (...) {
    }
    try {
        platform_.Log(std::string("libretro callback failure: ") +
                      (operation == nullptr ? "unknown" : operation));
    } catch (...) {
    }
}

void LibretroHost::LogThreadSafe(const std::string& message) noexcept {
    try {
        std::lock_guard<std::mutex> lock(log_mutex_);
        platform_.Log(message);
    } catch (...) {
        MarkCallbackFailure("platform log");
    }
}

void LibretroHost::ReleaseActiveHost() {
    LibretroHost* expected = this;
    g_active_libretro_host.compare_exchange_strong(
        expected, nullptr, std::memory_order_acq_rel);
}

void LibretroHost::ResetSessionState() {
    ResetContentState();
    session_options_ = configured_options_;
    initialized_ = false;
    loaded_ = false;
    shutdown_requested_ = false;
    core_ = {};
    core_name_.clear();
    system_info_ = {};
    av_info_ = {};
    geometry_ = {};
    hardware_render_ = {};
    hardware_width_ = 0;
    hardware_height_ = 0;
    hardware_requested_ = false;
    hardware_context_created_ = false;
    hardware_context_reset_called_ = false;
    has_system_info_ = false;
    callback_failed_.store(false, std::memory_order_release);
    pixel_format_ = PixelFormat::rgb1555;
    unsupported_environment_.clear();
    unsupported_environment_count_ = 0;
    registered_options_.clear();
}

void LibretroHost::ResetContentState() {
    last_frame_.reset();
    audio_ring_.Clear();
    pad_ = {};
    touch_cursor_.Reset();
    content_bytes_.clear();
    last_content_path_.clear();
    av_info_ = {};
    geometry_ = {};
    shutdown_requested_ = false;
    hardware_width_ = 0;
    hardware_height_ = 0;
    duplicate_frame_count_ = 0;
    frame_count_ = 0;
    audio_frames_accepted_ = 0;
    audio_overrun_frames_ = 0;
    audio_sink_short_frames_ = 0;
    logged_overrun_frames_ = 0;
    logged_sink_short_frames_ = 0;
}

bool LibretroHost::EnvironmentCallback(unsigned command, void* data) noexcept {
    LibretroHost* host = g_active_libretro_host.load(std::memory_order_acquire);
    if (host == nullptr) {
        return false;
    }
    try {
        return host->Environment(command, data);
    } catch (const std::exception& error) {
        host->MarkCallbackFailure(error.what());
        return false;
    } catch (...) {
        host->MarkCallbackFailure("environment");
        return false;
    }
}

void LibretroHost::VideoRefreshCallback(const void* data, unsigned width,
                                        unsigned height,
                                        std::size_t pitch) noexcept {
    LibretroHost* host = g_active_libretro_host.load(std::memory_order_acquire);
    if (host == nullptr) {
        return;
    }
    try {
        host->VideoRefresh(data, width, height, pitch);
    } catch (const std::exception& error) {
        host->MarkCallbackFailure(error.what());
    } catch (...) {
        host->MarkCallbackFailure("video refresh");
    }
}

void LibretroHost::AudioSampleCallback(std::int16_t left,
                                       std::int16_t right) noexcept {
    LibretroHost* host = g_active_libretro_host.load(std::memory_order_acquire);
    if (host == nullptr) {
        return;
    }
    try {
        host->AudioSample(left, right);
    } catch (const std::exception& error) {
        host->MarkCallbackFailure(error.what());
    } catch (...) {
        host->MarkCallbackFailure("audio sample");
    }
}

std::size_t LibretroHost::AudioBatchCallback(const std::int16_t* data,
                                             std::size_t frames) noexcept {
    LibretroHost* host = g_active_libretro_host.load(std::memory_order_acquire);
    if (host == nullptr) {
        return 0;
    }
    try {
        return host->AudioBatch(data, frames);
    } catch (const std::exception& error) {
        host->MarkCallbackFailure(error.what());
        return 0;
    } catch (...) {
        host->MarkCallbackFailure("audio batch");
        return 0;
    }
}

void LibretroHost::InputPollCallback() noexcept {
    LibretroHost* host = g_active_libretro_host.load(std::memory_order_acquire);
    if (host == nullptr) {
        return;
    }
    try {
        host->InputPoll();
    } catch (const std::exception& error) {
        host->MarkCallbackFailure(error.what());
    } catch (...) {
        host->MarkCallbackFailure("input poll");
    }
}

std::int16_t LibretroHost::InputStateCallback(unsigned port, unsigned device,
                                              unsigned index,
                                              unsigned id) noexcept {
    LibretroHost* host = g_active_libretro_host.load(std::memory_order_acquire);
    if (host == nullptr) {
        return 0;
    }
    try {
        return host->InputState(port, device, index, id);
    } catch (const std::exception& error) {
        host->MarkCallbackFailure(error.what());
        return 0;
    } catch (...) {
        host->MarkCallbackFailure("input state");
        return 0;
    }
}

std::uintptr_t RETRO_CALLCONV
LibretroHost::HardwareFramebufferCallback() noexcept {
    LibretroHost* host = g_active_libretro_host.load(std::memory_order_acquire);
    if (host == nullptr) {
        return 0;
    }
    auto* hardware = host->platform_.hardware_video();
    return hardware == nullptr ? 0 : hardware->CurrentFramebuffer();
}

retro_proc_address_t RETRO_CALLCONV
LibretroHost::HardwareProcAddressCallback(const char* name) noexcept {
    LibretroHost* host = g_active_libretro_host.load(std::memory_order_acquire);
    if (host == nullptr || name == nullptr) {
        return nullptr;
    }
    auto* hardware = host->platform_.hardware_video();
    return hardware == nullptr
               ? nullptr
               : reinterpret_cast<retro_proc_address_t>(
                     hardware->GetProcAddress(name));
}

void LibretroHost::LogCallback(enum retro_log_level level, const char* format,
                               ...) noexcept {
    LibretroHost* host = g_active_libretro_host.load(std::memory_order_acquire);
    if (host == nullptr || format == nullptr) {
        return;
    }
    if (static_cast<int>(level) <
        static_cast<int>(host->options_.minimum_log_level)) {
        return;
    }
    try {
        char buffer[1024] = {};
        va_list args;
        va_start(args, format);
        std::vsnprintf(buffer, sizeof(buffer), format, args);
        va_end(args);
        const char* prefix = "info: ";
        if (level == RETRO_LOG_WARN) {
            prefix = "warning: ";
        } else if (level == RETRO_LOG_ERROR) {
            prefix = "error: ";
        }
        host->LogThreadSafe(prefix + std::string(buffer));
    } catch (const std::exception& error) {
        host->MarkCallbackFailure(error.what());
    } catch (...) {
        host->MarkCallbackFailure("core log");
    }
}

bool LibretroHost::Environment(unsigned command, void* data) {
    std::lock_guard<std::mutex> lock(environment_mutex_);
    switch (command) {
    case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY:
        if (data == nullptr) {
            return false;
        }
        *static_cast<const char**>(data) = options_.system_directory.c_str();
        return true;
    case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY:
        if (data == nullptr) {
            return false;
        }
        *static_cast<const char**>(data) = options_.save_directory.c_str();
        return true;
    case RETRO_ENVIRONMENT_GET_CONTENT_DIRECTORY:
        if (data == nullptr) {
            return false;
        }
        // libretro's content and core-assets queries share this command value.
        *static_cast<const char**>(data) = options_.content_directory.c_str();
        return true;
    case RETRO_ENVIRONMENT_GET_VARIABLE: {
        auto* variable = static_cast<retro_variable*>(data);
        if (variable == nullptr || variable->key == nullptr) {
            return false;
        }
        const auto found = session_options_.find(variable->key);
        variable->value =
            found == session_options_.end() ? nullptr : found->second.c_str();
        return variable->value != nullptr;
    }
    case RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE:
        if (data == nullptr) {
            return false;
        }
        *static_cast<bool*>(data) = false;
        return true;
    case RETRO_ENVIRONMENT_GET_CORE_OPTIONS_VERSION:
        if (data == nullptr) {
            return false;
        }
        *static_cast<unsigned*>(data) = 2;
        return true;
    case RETRO_ENVIRONMENT_SET_VARIABLES:
        return StoreLegacyVariables(static_cast<const retro_variable*>(data));
    case RETRO_ENVIRONMENT_SET_CORE_OPTIONS:
        return StoreCoreOptions(
            static_cast<const retro_core_option_definition*>(data));
    case RETRO_ENVIRONMENT_SET_CORE_OPTIONS_V2:
        return StoreCoreOptionsV2(
            static_cast<const retro_core_options_v2*>(data));
    case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT: {
        if (data == nullptr) {
            return false;
        }
        switch (*static_cast<retro_pixel_format*>(data)) {
        case RETRO_PIXEL_FORMAT_XRGB8888:
            pixel_format_ = PixelFormat::xrgb8888;
            return true;
        case RETRO_PIXEL_FORMAT_RGB565:
            pixel_format_ = PixelFormat::rgb565;
            return true;
        case RETRO_PIXEL_FORMAT_0RGB1555:
            pixel_format_ = PixelFormat::rgb1555;
            return true;
        default:
            LogThreadSafe("unsupported libretro pixel format");
            return false;
        }
    }
    case RETRO_ENVIRONMENT_GET_LOG_INTERFACE:
        if (data == nullptr) {
            return false;
        }
        static_cast<retro_log_callback*>(data)->log =
            &LibretroHost::LogCallback;
        return true;
    case RETRO_ENVIRONMENT_GET_LANGUAGE:
        if (data == nullptr) {
            return false;
        }
        *static_cast<unsigned*>(data) = RETRO_LANGUAGE_ENGLISH;
        return true;
    case RETRO_ENVIRONMENT_GET_CAN_DUPE:
        if (data == nullptr) {
            return false;
        }
        *static_cast<bool*>(data) = true;
        return true;
    case RETRO_ENVIRONMENT_SET_ROTATION:
        return data != nullptr &&
               *static_cast<const unsigned*>(data) == 0;
    case RETRO_ENVIRONMENT_SET_GEOMETRY: {
        if (data == nullptr) {
            return false;
        }
        const auto& geometry = *static_cast<const retro_game_geometry*>(data);
        if (geometry.base_width == 0 || geometry.base_height == 0) {
            return false;
        }
        geometry_ = geometry;
        if (hardware_requested_ && hardware_context_created_) {
            if (auto* hardware = platform_.hardware_video()) {
                hardware->ResizeFramebuffer(geometry.max_width,
                                            geometry.max_height);
            }
        }
        return true;
    }
    case RETRO_ENVIRONMENT_SET_SYSTEM_AV_INFO: {
        if (data == nullptr) {
            return false;
        }
        ConfigureAv(*static_cast<const retro_system_av_info*>(data));
        return true;
    }
    case RETRO_ENVIRONMENT_SET_HW_RENDER: {
        auto* request = static_cast<retro_hw_render_callback*>(data);
        if (request == nullptr || platform_.hardware_video() == nullptr ||
            (request->context_type != RETRO_HW_CONTEXT_OPENGL_CORE &&
             request->context_type != RETRO_HW_CONTEXT_OPENGL) ||
            request->version_major > 4U ||
            (request->version_major == 4U && request->version_minor > 3U)) {
            RecordUnsupported(command);
            return false;
        }
        hardware_render_ = *request;
        hardware_render_.get_current_framebuffer =
            &LibretroHost::HardwareFramebufferCallback;
        hardware_render_.get_proc_address =
            &LibretroHost::HardwareProcAddressCallback;
        *request = hardware_render_;
        hardware_requested_ = true;
        return true;
    }
    case RETRO_ENVIRONMENT_SET_HW_SHARED_CONTEXT:
        return hardware_requested_;
    case RETRO_ENVIRONMENT_GET_PREFERRED_HW_RENDER:
        if (data == nullptr || platform_.hardware_video() == nullptr) {
            return false;
        }
        *static_cast<retro_hw_context_type*>(data) =
            RETRO_HW_CONTEXT_OPENGL_CORE;
        return true;
    case RETRO_ENVIRONMENT_SET_CONTROLLER_INFO:
        return data != nullptr;
    case RETRO_ENVIRONMENT_SET_INPUT_DESCRIPTORS:
        return data != nullptr;
    case RETRO_ENVIRONMENT_GET_INPUT_BITMASKS:
        // The return value itself advertises support; data is ignored.
        return true;
    case RETRO_ENVIRONMENT_SET_MESSAGE: {
        if (data == nullptr) {
            return false;
        }
        const auto* message = static_cast<const retro_message*>(data);
        if (message->msg == nullptr) {
            return false;
        }
        LogThreadSafe(std::string("core message: ") + message->msg);
        return true;
    }
    case RETRO_ENVIRONMENT_SHUTDOWN:
        shutdown_requested_ = true;
        LogThreadSafe("core requested shutdown");
        return true;
    default:
        RecordUnsupported(command);
        return false;
    }
}

bool LibretroHost::StoreLegacyVariables(const retro_variable* variables) {
    if (variables == nullptr) {
        return false;
    }
    for (const auto* variable = variables; variable->key != nullptr; ++variable) {
        const auto default_value = LegacyDefault(variable->value);
        CoreOptionInfo info;
        if (variable->value != nullptr) {
            const std::string raw = variable->value;
            const auto semicolon = raw.find(';');
            if (semicolon != std::string::npos) {
                const auto choices = raw.substr(semicolon + 1U);
                std::size_t begin = 0;
                while (begin <= choices.size()) {
                    const auto end = choices.find('|', begin);
                    info.values.insert(Trim(choices.substr(
                        begin, end == std::string::npos ? std::string::npos
                                                        : end - begin)));
                    if (end == std::string::npos) {
                        break;
                    }
                    begin = end + 1U;
                }
            }
        }
        registered_options_[variable->key] = std::move(info);
        if (!default_value.empty()) {
            session_options_.emplace(variable->key, default_value);
        }
    }
    return true;
}

bool LibretroHost::StoreCoreOptions(
    const retro_core_option_definition* options) {
    if (options == nullptr) {
        return false;
    }
    for (const auto* option = options; option->key != nullptr; ++option) {
        const std::string first = FirstValue(*option);
        const std::string value =
            option->default_value == nullptr ? first : option->default_value;
        CoreOptionInfo info;
        for (std::size_t index = 0; index < RETRO_NUM_CORE_OPTION_VALUES_MAX;
             ++index) {
            if (option->values[index].value == nullptr) {
                break;
            }
            info.values.emplace(option->values[index].value);
        }
        registered_options_[option->key] = std::move(info);
        if (!value.empty()) {
            session_options_.emplace(option->key, value);
        }
    }
    return true;
}

bool LibretroHost::StoreCoreOptionsV2(const retro_core_options_v2* options) {
    if (options == nullptr || options->definitions == nullptr) {
        return false;
    }
    for (const auto* option = options->definitions;
         option->key != nullptr; ++option) {
        const std::string first = FirstValue(*option);
        const std::string value =
            option->default_value == nullptr ? first : option->default_value;
        CoreOptionInfo info;
        for (std::size_t index = 0; index < RETRO_NUM_CORE_OPTION_VALUES_MAX;
             ++index) {
            if (option->values[index].value == nullptr) {
                break;
            }
            info.values.emplace(option->values[index].value);
        }
        registered_options_[option->key] = std::move(info);
        if (!value.empty()) {
            session_options_.emplace(option->key, value);
        }
    }
    return true;
}

bool LibretroHost::ValidateConfiguredOptions() {
    if (!options_.validate_options) {
        return true;
    }
    for (const auto& [key, value] : configured_options_) {
        const auto definition = registered_options_.find(key);
        if (definition == registered_options_.end()) {
            SetError("core did not register option: " + key);
            return false;
        }
        if (!definition->second.values.empty() &&
            definition->second.values.find(value) ==
                definition->second.values.end()) {
            SetError("invalid value for core option " + key + ": " + value);
            return false;
        }
    }
    return true;
}

void LibretroHost::ConfigureAv(const retro_system_av_info& av_info) {
    if (av_info.geometry.base_width == 0 ||
        av_info.geometry.base_height == 0 ||
        !std::isfinite(av_info.timing.fps) ||
        av_info.timing.fps <= 0.0 ||
        !std::isfinite(av_info.timing.sample_rate) ||
        av_info.timing.sample_rate <= 0.0) {
        throw std::invalid_argument("core returned invalid AV information");
    }
    av_info_ = av_info;
    geometry_ = av_info.geometry;
    if (hardware_requested_ && hardware_context_created_ &&
        platform_.hardware_video() != nullptr) {
        platform_.hardware_video()->ResizeFramebuffer(
            av_info.geometry.max_width, av_info.geometry.max_height);
    }
    platform_.ConfigureAv(av_info.timing.sample_rate, av_info.timing.fps);
}

void LibretroHost::VideoRefresh(const void* data, unsigned width,
                                unsigned height, std::size_t pitch) {
    if (hardware_requested_) {
        HandleHardwareFrame(data, width, height);
        return;
    }
    if (data == nullptr) {
        if (!last_frame_.has_value() || width != last_frame_->width ||
            height != last_frame_->height) {
            LogThreadSafe("null video frame without a matching previous frame");
            return;
        }
        ++duplicate_frame_count_;
        platform_.PresentFrame(last_frame_->pixels.data(), width, height);
        ++frame_count_;
        return;
    }
    auto converted = ConvertFrame(data, width, height, pitch, pixel_format_);
    if (!converted.has_value()) {
        throw std::runtime_error("invalid or overflowing video frame");
    }
    last_frame_ = std::move(converted);
    touch_cursor_.ClampToFrame(width, height);
    platform_.PresentFrame(last_frame_->pixels.data(), width, height);
    ++frame_count_;
}

void LibretroHost::HandleHardwareFrame(const void* data, unsigned width,
                                       unsigned height) {
    auto* hardware = platform_.hardware_video();
    if (hardware == nullptr) {
        throw std::runtime_error("hardware frame without hardware video");
    }
    if (data == nullptr) {
        hardware->PresentHardwareFrame(hardware_width_, hardware_height_, true,
                                       false);
        ++duplicate_frame_count_;
        ++frame_count_;
        platform_.HardwareFramePresented(hardware_width_, hardware_height_,
                                         true, false);
        return;
    }
    if (data != RETRO_HW_FRAME_BUFFER_VALID || width == 0 || height == 0) {
        throw std::runtime_error("invalid hardware frame marker");
    }
    hardware_width_ = width;
    hardware_height_ = height;
    const std::uint64_t next_frame = frame_count_ + 1U;
    const bool readback =
        options_.hardware_readback_requested
            ? options_.hardware_readback_requested(next_frame)
            : next_frame % 60U == 0U;
    hardware->PresentHardwareFrame(width, height, false, readback);
    ++frame_count_;
    platform_.HardwareFramePresented(width, height, false, readback);
    if (readback) {
        std::vector<std::uint8_t> rgba;
        std::uint32_t readback_width = 0;
        std::uint32_t readback_height = 0;
        if (hardware->LastReadback(rgba, readback_width, readback_height)) {
            RgbaFrame frame;
            frame.width = readback_width;
            frame.height = readback_height;
            frame.pixels = std::move(rgba);
            last_frame_ = std::move(frame);
            touch_cursor_.ClampToFrame(readback_width, readback_height);
            platform_.HardwareFrameReadback(
                last_frame_->pixels.data(), readback_width, readback_height,
                frame_count_);
        }
    } else {
        RgbaFrame frame;
        frame.width = width;
        frame.height = height;
        last_frame_ = std::move(frame);
        touch_cursor_.ClampToFrame(width, height);
    }
}

void LibretroHost::AudioSample(std::int16_t left, std::int16_t right) {
    const std::int16_t samples[2] = {left, right};
    AcceptAudio(samples, 1);
}

std::size_t LibretroHost::AudioBatch(const std::int16_t* data,
                                     std::size_t frames) {
    return AcceptAudio(data, frames);
}

std::size_t LibretroHost::AcceptAudio(const std::int16_t* samples,
                                      std::size_t frames) {
    if (samples == nullptr || frames == 0) {
        return 0;
    }
    if (frames > std::numeric_limits<std::size_t>::max() / 2U) {
        audio_overrun_frames_ = SaturatingAdd(
            audio_overrun_frames_, std::numeric_limits<std::uint64_t>::max());
        ReportAudioOverrun();
        return 0;
    }

    DrainAudio();
    const auto pushed_samples = audio_ring_.Push(samples, frames * 2U);
    const auto pushed = std::min(frames, pushed_samples / 2U);
    const auto discarded = frames - pushed;
    if (discarded != 0) {
        audio_overrun_frames_ = SaturatingAdd(audio_overrun_frames_, discarded);
        ReportAudioOverrun();
    }
    DrainAudio();
    return pushed;
}

void LibretroHost::DrainAudio() {
    if (audio_scratch_.empty()) {
        return;
    }
    for (;;) {
        auto available = audio_ring_.Peek(audio_scratch_.data(),
                                          audio_scratch_.size());
        available -= available % 2U;
        if (available == 0) {
            break;
        }
        std::size_t accepted = 0;
        try {
            accepted = platform_.WriteAudio(
                audio_scratch_.data(), available / 2U);
        } catch (...) {
            MarkCallbackFailure("audio sink");
            return;
        }
        accepted = std::min(accepted, available / 2U);
        if (accepted == 0) {
            audio_sink_short_frames_ = SaturatingAdd(
                audio_sink_short_frames_, available / 2U);
            ReportAudioSinkShort();
            break;
        }
        audio_ring_.Pop(audio_scratch_.data(), accepted * 2U);
        audio_frames_accepted_ = SaturatingAdd(audio_frames_accepted_, accepted);
        if (accepted < available / 2U) {
            audio_sink_short_frames_ = SaturatingAdd(
                audio_sink_short_frames_, available / 2U - accepted);
            ReportAudioSinkShort();
        }
    }
}

void LibretroHost::ReportAudioOverrun() {
    if (audio_overrun_frames_ - logged_overrun_frames_ >= 1024U ||
        logged_overrun_frames_ == 0) {
        logged_overrun_frames_ = audio_overrun_frames_;
        LogThreadSafe("audio ring overrun frames: " +
                      std::to_string(audio_overrun_frames_));
    }
}

void LibretroHost::ReportAudioSinkShort() {
    if (audio_sink_short_frames_ - logged_sink_short_frames_ >= 1024U ||
        logged_sink_short_frames_ == 0) {
        logged_sink_short_frames_ = audio_sink_short_frames_;
        LogThreadSafe("audio sink short frames: " +
                      std::to_string(audio_sink_short_frames_));
    }
}

void LibretroHost::InputPoll() {
    pad_ = platform_.ReadPad();
    const std::uint32_t width = last_frame_.has_value() ? last_frame_->width : 0;
    const std::uint32_t height = last_frame_.has_value() ? last_frame_->height : 0;
    if (pad_.pointer_valid) {
        touch_cursor_.ClampToFrame(width, height);
        touch_cursor_.SetNormalizedPosition(pad_.pointer_x, pad_.pointer_y);
    } else {
        touch_cursor_.Update(pad_.right_x, pad_.right_y,
                             touch_mapping_.movement_per_poll, width, height);
    }
}

std::int16_t LibretroHost::InputState(unsigned port, unsigned device,
                                      unsigned index, unsigned id) {
    return QueryInput(pad_, touch_cursor_, touch_mapping_, port, device,
                      index, id);
}

void LibretroHost::RecordUnsupported(unsigned command) {
    if (unsupported_environment_.insert(command).second) {
        ++unsupported_environment_count_;
        LogThreadSafe("unsupported libretro environment command: " +
                      std::to_string(command));
    }
}

} // namespace azahar360
