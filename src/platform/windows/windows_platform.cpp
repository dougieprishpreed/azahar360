#include "platform/windows/windows_platform.h"
#include "common/frame_hash.h"
#ifdef AZAHAR360_WINDOWS_GL
#include "platform/windows/windows_gl.h"
#endif

#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <psapi.h>
#include <xinput.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <limits>
#include <stdexcept>
#include <utility>

namespace azahar360::platform {
namespace {

constexpr wchar_t kWindowClass[] = L"Azahar360WindowsPlatform";

float ApplyDeadzone(SHORT value, SHORT deadzone) {
    if (value > deadzone) {
        return static_cast<float>(value - deadzone) /
               static_cast<float>(std::numeric_limits<SHORT>::max() - deadzone);
    }
    if (value < -deadzone) {
        return static_cast<float>(value + deadzone) /
               static_cast<float>(std::numeric_limits<SHORT>::max() - deadzone);
    }
    return 0.0F;
}

bool KeyDown(int key) {
    return (GetAsyncKeyState(key) & 0x8000) != 0;
}

} // namespace

struct WindowsPlatform::Impl {
    HWND window = nullptr;
    HDC device_context = nullptr;
    BITMAPINFO bitmap_info{};
    std::vector<std::uint32_t> pixels;
    int destination_x = 0;
    int destination_y = 0;
    int destination_width = 0;
    int destination_height = 0;
    bool close_requested = false;
    bool hardware_rendering = false;

    static LRESULT CALLBACK WindowProcedure(HWND window, UINT message,
                                           WPARAM wparam, LPARAM lparam) {
        auto* self = reinterpret_cast<Impl*>(
            GetWindowLongPtrW(window, GWLP_USERDATA));
        switch (message) {
        case WM_NCCREATE: {
            const auto* create = reinterpret_cast<CREATESTRUCTW*>(lparam);
            self = static_cast<Impl*>(create->lpCreateParams);
            SetWindowLongPtrW(window, GWLP_USERDATA,
                              reinterpret_cast<LONG_PTR>(self));
            return TRUE;
        }
        case WM_CLOSE:
            if (self != nullptr) {
                self->close_requested = true;
            }
            return 0;
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT: {
            PAINTSTRUCT paint{};
            BeginPaint(window, &paint);
            if (self != nullptr && !self->hardware_rendering) {
                self->Paint();
            }
            EndPaint(window, &paint);
            return 0;
        }
        case WM_SIZE:
            if (self != nullptr) {
                InvalidateRect(window, nullptr, FALSE);
            }
            return 0;
        default:
            return DefWindowProcW(window, message, wparam, lparam);
        }
    }

    bool Create(const std::string& title, int width, int height, bool visible) {
        WNDCLASSEXW window_class{};
        window_class.cbSize = sizeof(window_class);
        window_class.style = CS_HREDRAW | CS_VREDRAW;
        window_class.lpfnWndProc = &WindowProcedure;
        window_class.hInstance = GetModuleHandleW(nullptr);
        window_class.hCursor = LoadCursorA(nullptr, IDC_ARROW);
        window_class.hbrBackground =
            reinterpret_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
        window_class.lpszClassName = kWindowClass;
        RegisterClassExW(&window_class);

        window = CreateWindowExW(
            0, kWindowClass, L"Azahar360", WS_OVERLAPPEDWINDOW,
            CW_USEDEFAULT, CW_USEDEFAULT, width, height, nullptr, nullptr,
            GetModuleHandleW(nullptr), this);
        if (window == nullptr) {
            return false;
        }
        SetWindowTextA(window, title.c_str());
        device_context = GetDC(window);
        if (visible) {
            ShowWindow(window, SW_SHOWNORMAL);
            UpdateWindow(window);
        }
        return device_context != nullptr;
    }

    void Destroy() {
        if (device_context != nullptr && window != nullptr) {
            ReleaseDC(window, device_context);
            device_context = nullptr;
        }
        if (window != nullptr) {
            DestroyWindow(window);
            window = nullptr;
        }
    }

    void UpdatePixels(const std::uint8_t* rgba, std::uint32_t width,
                      std::uint32_t height) {
        pixels.resize(static_cast<std::size_t>(width) * height);
        for (std::size_t index = 0; index < pixels.size(); ++index) {
            pixels[index] =
                static_cast<std::uint32_t>(rgba[index * 4U]) << 16 |
                static_cast<std::uint32_t>(rgba[index * 4U + 1U]) << 8 |
                static_cast<std::uint32_t>(rgba[index * 4U + 2U]);
        }
        bitmap_info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bitmap_info.bmiHeader.biWidth = static_cast<LONG>(width);
        bitmap_info.bmiHeader.biHeight = -static_cast<LONG>(height);
        bitmap_info.bmiHeader.biPlanes = 1;
        bitmap_info.bmiHeader.biBitCount = 32;
        bitmap_info.bmiHeader.biCompression = BI_RGB;
    }

    void Paint() {
        if (device_context == nullptr || window == nullptr || pixels.empty()) {
            return;
        }
        RECT client{};
        GetClientRect(window, &client);
        const int client_width = client.right - client.left;
        const int client_height = client.bottom - client.top;
        const int width = bitmap_info.bmiHeader.biWidth;
        const int height = -bitmap_info.bmiHeader.biHeight;
        if (client_width <= 0 || client_height <= 0 || width <= 0 ||
            height <= 0) {
            return;
        }
        const double scale = std::min(
            static_cast<double>(client_width) / width,
            static_cast<double>(client_height) / height);
        destination_width = std::max(1, static_cast<int>(std::lround(width * scale)));
        destination_height =
            std::max(1, static_cast<int>(std::lround(height * scale)));
        destination_x = (client_width - destination_width) / 2;
        destination_y = (client_height - destination_height) / 2;

        FillRect(device_context, &client,
                 static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));
        SetStretchBltMode(device_context, HALFTONE);
        SetBrushOrgEx(device_context, 0, 0, nullptr);
        StretchDIBits(
            device_context, destination_x, destination_y, destination_width,
            destination_height, 0, 0, width, height, pixels.data(),
            &bitmap_info, DIB_RGB_COLORS, SRCCOPY);
    }

    void PumpMessages() {
        MSG message{};
        while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
        if (window != nullptr && !IsWindow(window)) {
            close_requested = true;
        }
    }

    void ReadPointer(PadState& pad) const {
        if (window == nullptr || destination_width <= 0 ||
            destination_height <= 0) {
            return;
        }
        POINT cursor{};
        if (!GetCursorPos(&cursor) || !ScreenToClient(window, &cursor)) {
            return;
        }
        if (cursor.x < destination_x || cursor.y < destination_y ||
            cursor.x >= destination_x + destination_width ||
            cursor.y >= destination_y + destination_height) {
            return;
        }
        pad.pointer_valid = true;
        pad.pointer_x = static_cast<float>(cursor.x - destination_x) /
                        static_cast<float>(destination_width - 1);
        pad.pointer_y = static_cast<float>(cursor.y - destination_y) /
                        static_cast<float>(destination_height - 1);
        pad.pointer_pressed = KeyDown(VK_LBUTTON);
    }
};

WindowsPlatform::WindowsPlatform(WindowsPlatformOptions options)
    : options_(std::move(options)),
      host_([&] {
          HostPlatformOptions host_options;
          host_options.root_directory = options_.runtime_directory;
          host_options.write_wav = options_.write_wav;
          return host_options;
      }()),
      impl_(std::make_unique<Impl>()) {
    bool create_window = !options_.headless;
#ifdef AZAHAR360_WINDOWS_GL
    // WGL needs a real DC even when the iteration run is headless.
    create_window = true;
#endif
    if (create_window &&
        !impl_->Create(options_.title, 800, 720, !options_.headless)) {
        throw std::runtime_error("failed to create the Win32 emulator window");
    }
#ifdef AZAHAR360_WINDOWS_GL
    hardware_video_ = CreateWindowsOpenGLVideo(
        impl_->window, impl_->device_context, options_.headless,
        options_.gl_debug, [this](const std::string& message) { Log(message); });
#endif
    std::filesystem::create_directories(options_.capture_directory);
    std::filesystem::create_directories(
        std::filesystem::path(options_.runtime_directory) / "logs");
}

WindowsPlatform::~WindowsPlatform() {
    try {
        CaptureLastFrame();
    } catch (...) {
    }
    hardware_video_.reset();
    impl_->Destroy();
}

std::uint64_t WindowsPlatform::MonotonicMilliseconds() noexcept {
    return host_.MonotonicMilliseconds();
}

bool WindowsPlatform::ReadFile(
    const std::string& path, std::vector<std::uint8_t>& bytes) const {
    return host_.ReadFile(path, bytes);
}

bool WindowsPlatform::WriteFile(
    const std::string& path, const std::vector<std::uint8_t>& bytes) {
    return host_.WriteFile(path, bytes);
}

void WindowsPlatform::Log(const std::string& message) {
    host_.Log(message);
}

void WindowsPlatform::ConfigureAv(double sample_rate, double fps) {
    host_.ConfigureAv(sample_rate, fps);
}

std::size_t WindowsPlatform::WriteAudio(const std::int16_t* samples,
                                        std::size_t frames) {
    return host_.WriteAudio(samples, frames);
}

void WindowsPlatform::PresentFrame(const std::uint8_t* rgba,
                                   std::uint32_t width,
                                   std::uint32_t height) {
    host_.PresentFrame(rgba, width, height);
    hardware_frames_active_ = false;
    impl_->hardware_rendering = false;
    UpdateLastFrame(rgba, width, height);
    if (frame_width_ != 0 && frame_height_ != 0 && !last_frame_.empty()) {
        WriteFrameArtifacts(host_.frame_count());
    }

    if (!options_.headless && rgba != nullptr && width != 0 && height != 0) {
        impl_->UpdatePixels(rgba, width, height);
        impl_->Paint();
        impl_->PumpMessages();
    }
}

void WindowsPlatform::UpdateLastFrame(const std::uint8_t* rgba,
                                      std::uint32_t width,
                                      std::uint32_t height) {
    if (rgba == nullptr || width == 0 || height == 0 ||
        width > std::numeric_limits<std::size_t>::max() / 4U ||
        height > std::numeric_limits<std::size_t>::max() /
                     (static_cast<std::size_t>(width) * 4U)) {
        last_frame_.clear();
        frame_width_ = 0;
        frame_height_ = 0;
        return;
    }
    const std::size_t size = static_cast<std::size_t>(width) * height * 4U;
    last_frame_.assign(rgba, rgba + size);
    frame_width_ = width;
    frame_height_ = height;
    hardware_last_frame_hash_ =
        azahar360::HashBytes(last_frame_.data(), last_frame_.size());
}

void WindowsPlatform::WriteFrameArtifacts(std::uint64_t frame) {
    std::ofstream hashes(
        std::filesystem::path(options_.capture_directory) / "frame-hashes.csv",
        std::ios::out | std::ios::app);
    if (hashes) {
        hashes << frame << ',' << MonotonicMilliseconds() << ','
               << std::hex
               << (hardware_frames_active_ ? hardware_last_frame_hash_
                                           : host_.last_frame_hash())
               << std::dec << '\n';
    }

    if (options_.capture_interval != 0 &&
        frame % options_.capture_interval == 0) {
        WriteCapture("frame-" + std::to_string(frame) + ".ppm");
    }
    if (options_.input_script) {
        const auto capture = options_.input_script->CaptureLabel(frame);
        if (capture.has_value()) {
            WriteCapture("frame-" + std::to_string(frame) + "-" +
                         *capture + ".ppm");
        }
    }
}

HardwareVideo* WindowsPlatform::hardware_video() noexcept {
    return hardware_video_.get();
}

void WindowsPlatform::HardwareFramePresented(std::uint32_t width,
                                             std::uint32_t height,
                                             bool /*duplicate*/,
                                             bool /*readback*/) {
    hardware_frames_active_ = true;
    impl_->hardware_rendering = true;
    ++hardware_frame_count_;
    if (width != 0 && height != 0) {
        frame_width_ = width;
        frame_height_ = height;
    }
}

void WindowsPlatform::HardwareFrameReadback(const std::uint8_t* rgba,
                                            std::uint32_t width,
                                            std::uint32_t height,
                                            std::uint64_t frame) {
    UpdateLastFrame(rgba, width, height);
    if (frame_width_ != 0 && frame_height_ != 0 && !last_frame_.empty()) {
        WriteFrameArtifacts(frame);
    }
}

PadState WindowsPlatform::ReadPad() {
    PadState pad;
    if (!options_.headless) {
        impl_->PumpMessages();
    }

    const bool focused =
        !options_.headless && impl_->window != nullptr &&
        GetForegroundWindow() == impl_->window;
    if (focused) {
        pad.dpad_up = KeyDown(VK_UP);
        pad.dpad_down = KeyDown(VK_DOWN);
        pad.dpad_left = KeyDown(VK_LEFT);
        pad.dpad_right = KeyDown(VK_RIGHT);
        pad.start = KeyDown(VK_RETURN);
        pad.select = KeyDown(VK_BACK);
        pad.b = KeyDown('Z');
        pad.a = KeyDown('X');
        pad.y = KeyDown('A');
        pad.x = KeyDown('S');
        pad.left_bumper = KeyDown('Q');
        pad.right_bumper = KeyDown('W');
        pad.left_x = static_cast<float>(KeyDown('L') - KeyDown('J'));
        pad.left_y = static_cast<float>(KeyDown('I') - KeyDown('K'));
        pad.touch_button = KeyDown('V');
    }
    if (options_.press_a_every != 0 &&
        frame_count() >= 5 &&
        (frame_count() - 5) % options_.press_a_every < 5) {
        // Nintendo A is the project's positional Xbox B/right button.
        pad.b = true;
    }

    XINPUT_STATE controller{};
    if (options_.enable_xinput && !options_.headless &&
        XInputGetState(0, &controller) == ERROR_SUCCESS) {
        const auto& gamepad = controller.Gamepad;
        pad.dpad_up = pad.dpad_up ||
                      (gamepad.wButtons & XINPUT_GAMEPAD_DPAD_UP) != 0;
        pad.dpad_down = pad.dpad_down ||
                        (gamepad.wButtons & XINPUT_GAMEPAD_DPAD_DOWN) != 0;
        pad.dpad_left = pad.dpad_left ||
                        (gamepad.wButtons & XINPUT_GAMEPAD_DPAD_LEFT) != 0;
        pad.dpad_right = pad.dpad_right ||
                         (gamepad.wButtons & XINPUT_GAMEPAD_DPAD_RIGHT) != 0;
        pad.start = pad.start ||
                    (gamepad.wButtons & XINPUT_GAMEPAD_START) != 0;
        pad.select = pad.select ||
                     (gamepad.wButtons & XINPUT_GAMEPAD_BACK) != 0;
        pad.a = pad.a || (gamepad.wButtons & XINPUT_GAMEPAD_A) != 0;
        pad.b = pad.b || (gamepad.wButtons & XINPUT_GAMEPAD_B) != 0;
        pad.x = pad.x || (gamepad.wButtons & XINPUT_GAMEPAD_X) != 0;
        pad.y = pad.y || (gamepad.wButtons & XINPUT_GAMEPAD_Y) != 0;
        pad.left_bumper = pad.left_bumper ||
                          (gamepad.wButtons & XINPUT_GAMEPAD_LEFT_SHOULDER) != 0;
        pad.right_bumper =
            pad.right_bumper ||
            (gamepad.wButtons & XINPUT_GAMEPAD_RIGHT_SHOULDER) != 0;
        pad.touch_button =
            pad.touch_button ||
            (gamepad.wButtons & XINPUT_GAMEPAD_RIGHT_THUMB) != 0;
        pad.left_x = std::clamp(
            pad.left_x + ApplyDeadzone(gamepad.sThumbLX, XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE),
            -1.0F, 1.0F);
        pad.left_y = std::clamp(
            pad.left_y + ApplyDeadzone(gamepad.sThumbLY, XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE),
            -1.0F, 1.0F);
        pad.right_x = ApplyDeadzone(
            gamepad.sThumbRX, XINPUT_GAMEPAD_RIGHT_THUMB_DEADZONE);
        pad.right_y = ApplyDeadzone(
            gamepad.sThumbRY, XINPUT_GAMEPAD_RIGHT_THUMB_DEADZONE);
    }

    if (focused) {
        impl_->ReadPointer(pad);
    }
    if (options_.input_script) {
        options_.input_script->Apply(pad, frame_count());
        if (logged_script_frame_ != frame_count()) {
            logged_script_frame_ = frame_count();
            for (const auto& change :
                 options_.input_script->AppliedChanges(frame_count())) {
                Log(change);
            }
        }
    }
    return pad;
}

bool WindowsPlatform::close_requested() const noexcept {
    return static_cast<bool>(impl_->close_requested);
}

std::uint64_t WindowsPlatform::frame_count() const noexcept {
    return hardware_frames_active_ ? hardware_frame_count_ : host_.frame_count();
}

std::uint64_t WindowsPlatform::last_frame_hash() const noexcept {
    return hardware_frames_active_ ? hardware_last_frame_hash_
                                   : host_.last_frame_hash();
}

std::uint64_t WindowsPlatform::audio_frame_count() const noexcept {
    return host_.audio_frame_count();
}

std::uint64_t WindowsPlatform::dropped_frame_count() const noexcept {
    return host_.dropped_frame_count();
}

ProcessMemoryUsage WindowsPlatform::ReadProcessMemoryUsage() const {
    PROCESS_MEMORY_COUNTERS_EX counters{};
    counters.cb = sizeof(counters);
    if (!GetProcessMemoryInfo(GetCurrentProcess(),
                              reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(
                                  &counters),
                              sizeof(counters))) {
        return {};
    }
    ProcessMemoryUsage result;
    result.peak_working_set =
        static_cast<std::uint64_t>(counters.PeakWorkingSetSize);
    result.working_set =
        static_cast<std::uint64_t>(counters.WorkingSetSize);
    result.private_bytes =
        static_cast<std::uint64_t>(counters.PrivateUsage);
    result.pagefile_commit =
        static_cast<std::uint64_t>(counters.PagefileUsage);
    return result;
}

ProcessCpuTimes WindowsPlatform::ReadProcessCpuTimes() const {
    FILETIME creation{};
    FILETIME exit{};
    FILETIME kernel{};
    FILETIME user{};
    if (!GetProcessTimes(GetCurrentProcess(), &creation, &exit, &kernel,
                         &user)) {
        return {};
    }
    const auto ticks = [](const FILETIME& time) {
        ULARGE_INTEGER value{};
        value.LowPart = time.dwLowDateTime;
        value.HighPart = time.dwHighDateTime;
        return static_cast<std::uint64_t>(value.QuadPart);
    };
    ProcessCpuTimes result;
    result.user_100ns = ticks(user);
    result.kernel_100ns = ticks(kernel);
    return result;
}

void WindowsPlatform::CaptureLastFrame(const std::string& name) {
    if (hardware_frames_active_ && hardware_video_ != nullptr &&
        frame_width_ != 0 && frame_height_ != 0) {
        try {
            hardware_video_->PresentHardwareFrame(frame_width_, frame_height_,
                                                  true, true);
            std::vector<std::uint8_t> rgba;
            std::uint32_t width = 0;
            std::uint32_t height = 0;
            if (hardware_video_->LastReadback(rgba, width, height)) {
                UpdateLastFrame(rgba.data(), width, height);
            }
        } catch (...) {
        }
    }
    if (frame_width_ != 0 && frame_height_ != 0 && !last_frame_.empty()) {
        WriteCapture(name);
    }
}

void WindowsPlatform::WriteCapture(const std::string& path) {
    if (frame_width_ == 0 || frame_height_ == 0 || last_frame_.empty()) {
        return;
    }
    const auto destination =
        std::filesystem::path(options_.capture_directory) / path;
    std::filesystem::create_directories(destination.parent_path());
    std::ofstream output(destination, std::ios::binary | std::ios::trunc);
    if (!output) {
        return;
    }
    output << "P6\n" << frame_width_ << ' ' << frame_height_ << "\n255\n";
    for (std::size_t index = 0; index < last_frame_.size(); index += 4U) {
        output.write(reinterpret_cast<const char*>(last_frame_.data() + index), 3);
    }
    if (output.good()) {
        ++capture_count_;
        Log("captured frame: " + destination.string());
    }
}

} // namespace azahar360::platform
