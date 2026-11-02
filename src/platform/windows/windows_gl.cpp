#include "platform/windows/windows_gl.h"

#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <glad/glad.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace azahar360::platform {
namespace {

constexpr int kWglContextMajorVersion = 0x2091;
constexpr int kWglContextMinorVersion = 0x2092;
constexpr int kWglContextProfileMask = 0x9126;
constexpr int kWglContextCoreProfileBit = 0x00000001;
constexpr int kWglContextFlags = 0x2094;
constexpr int kWglContextDebugBit = 0x00000001;

using WglCreateContextAttribs = HGLRC(WINAPI*)(HDC, HGLRC, const int*);
using WglSwapInterval = BOOL(WINAPI*)(int);

class WindowsOpenGLVideo final : public HardwareVideo {
public:
    WindowsOpenGLVideo(void* window, void* device_context, bool headless,
                       bool debug_context,
                       std::function<void(const std::string&)> logger)
        : window_(static_cast<HWND>(window)),
          device_context_(static_cast<HDC>(device_context)),
          headless_(headless),
          debug_requested_(debug_context),
          logger_(std::move(logger)) {}

    ~WindowsOpenGLVideo() override { DestroyContext(); }

    bool CreateContext(const HardwareContextRequest& request,
                       std::string& error) override {
        if (context_ != nullptr) {
            return true;
        }
        if (window_ == nullptr || device_context_ == nullptr ||
            request.api != HardwareContextRequest::Api::OpenGLCore) {
            error = "WGL requires a window, device context, and OpenGL core request";
            return false;
        }

        request_ = request;
        if (request_.major == 0) {
            request_.major = 4;
            request_.minor = 3;
        }
        const bool version_supported =
            request_.major > 4 ||
            (request_.major == 4 && request_.minor >= 3);
        if (!version_supported) {
            request_.major = 4;
            request_.minor = 3;
        }

        PIXELFORMATDESCRIPTOR desired{};
        desired.nSize = sizeof(desired);
        desired.nVersion = 1;
        desired.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL |
                          PFD_DOUBLEBUFFER;
        desired.iPixelType = PFD_TYPE_RGBA;
        desired.cColorBits = 32;
        desired.cAlphaBits = 8;
        desired.cDepthBits = 24;
        desired.cStencilBits = 8;
        desired.iLayerType = PFD_MAIN_PLANE;
        const int format = ChoosePixelFormat(device_context_, &desired);
        if (format == 0 ||
            !SetPixelFormat(device_context_, format, &desired)) {
            error = "ChoosePixelFormat/SetPixelFormat failed";
            return false;
        }

        HGLRC dummy = wglCreateContext(device_context_);
        if (dummy == nullptr || !wglMakeCurrent(device_context_, dummy)) {
            if (dummy != nullptr) {
                wglDeleteContext(dummy);
            }
            error = "could not create the WGL extension-discovery context";
            return false;
        }
        const auto create_context_attribs =
            reinterpret_cast<WglCreateContextAttribs>(
                wglGetProcAddress("wglCreateContextAttribsARB"));
        const DWORD extension_error = GetLastError();
        wglMakeCurrent(nullptr, nullptr);
        wglDeleteContext(dummy);
        if (create_context_attribs == nullptr) {
            error = "wglCreateContextAttribsARB is unavailable (Win32 error " +
                    std::to_string(extension_error) + ")";
            return false;
        }

        std::array<int, 9> attributes{};
        std::size_t attribute_count = 0;
        attributes[attribute_count++] = kWglContextMajorVersion;
        attributes[attribute_count++] = static_cast<int>(request_.major);
        attributes[attribute_count++] = kWglContextMinorVersion;
        attributes[attribute_count++] = static_cast<int>(request_.minor);
        attributes[attribute_count++] = kWglContextProfileMask;
        attributes[attribute_count++] = kWglContextCoreProfileBit;
        if (debug_requested_) {
            attributes[attribute_count++] = kWglContextFlags;
            attributes[attribute_count++] = kWglContextDebugBit;
        }
        attributes[attribute_count++] = 0;

        context_ =
            create_context_attribs(device_context_, nullptr, attributes.data());
        if (context_ == nullptr ||
            !wglMakeCurrent(device_context_, context_)) {
            if (context_ != nullptr) {
                wglDeleteContext(context_);
                context_ = nullptr;
            }
            error = "OpenGL 4.3 core context creation failed";
            return false;
        }

        loader_video_ = this;
        const int loaded = gladLoadGLLoader(&LoadGlProc);
        loader_video_ = nullptr;
        if (loaded == 0) {
            error = "glad could not load the WGL OpenGL function table";
            DestroyContext();
            return false;
        }

        const auto* vendor = reinterpret_cast<const char*>(glGetString(GL_VENDOR));
        const auto* renderer =
            reinterpret_cast<const char*>(glGetString(GL_RENDERER));
        const auto* version =
            reinterpret_cast<const char*>(glGetString(GL_VERSION));
        Log("Windows GL iteration backend context: version=" +
            std::to_string(request_.major) + "." +
            std::to_string(request_.minor) + " core profile");
        Log("GL_VENDOR=" + SafeGlString(vendor));
        Log("GL_RENDERER=" + SafeGlString(renderer));
        Log("GL_VERSION=" + SafeGlString(version));
        Log(std::string("headless=") + (headless_ ? "yes" : "no") +
            " debug=" + (debug_requested_ ? "yes" : "no"));

        const auto swap_interval = reinterpret_cast<WglSwapInterval>(
            wglGetProcAddress("wglSwapIntervalEXT"));
        if (swap_interval != nullptr) {
            swap_interval(0);
            LogGlError("wglSwapIntervalEXT(0)");
        }
        if (debug_requested_) {
            ConfigureDebugOutput();
        }
        error.clear();
        return true;
    }

    void ResizeFramebuffer(std::uint32_t max_width,
                           std::uint32_t max_height) override {
        if (context_ == nullptr || !glad_glGenFramebuffers) {
            throw std::runtime_error("resize requested before GL context creation");
        }
        if (max_width == 0 || max_height == 0) {
            throw std::runtime_error("GL framebuffer dimensions are zero");
        }
        if (max_width == framebuffer_width_ &&
            max_height == framebuffer_height_ && framebuffer_ != 0) {
            return;
        }

        GLint previous_active_texture = GL_TEXTURE0;
        GLint previous_texture = 0;
        GLint previous_read_framebuffer = 0;
        GLint previous_draw_framebuffer = 0;
        GLint previous_renderbuffer = 0;
        glGetIntegerv(GL_ACTIVE_TEXTURE, &previous_active_texture);
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &previous_texture);
        glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING,
                      &previous_read_framebuffer);
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING,
                      &previous_draw_framebuffer);
        glGetIntegerv(GL_RENDERBUFFER_BINDING, &previous_renderbuffer);
        const bool texture_was_owned =
            previous_texture == static_cast<GLint>(color_texture_);
        const bool read_framebuffer_was_owned =
            previous_read_framebuffer == static_cast<GLint>(framebuffer_);
        const bool draw_framebuffer_was_owned =
            previous_draw_framebuffer == static_cast<GLint>(framebuffer_);
        const bool renderbuffer_was_owned =
            previous_renderbuffer ==
            static_cast<GLint>(depth_stencil_renderbuffer_);

        ReleaseFramebuffer();
        glGenTextures(1, &color_texture_);
        glBindTexture(GL_TEXTURE_2D, color_texture_);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8,
                     static_cast<GLsizei>(max_width),
                     static_cast<GLsizei>(max_height), 0, GL_RGBA,
                     GL_UNSIGNED_BYTE, nullptr);
        glBindTexture(GL_TEXTURE_2D, 0);

        glGenFramebuffers(1, &framebuffer_);
        glBindFramebuffer(GL_FRAMEBUFFER, framebuffer_);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
                               GL_TEXTURE_2D, color_texture_, 0);
        if (request_.depth || request_.stencil) {
            glGenRenderbuffers(1, &depth_stencil_renderbuffer_);
            glBindRenderbuffer(GL_RENDERBUFFER, depth_stencil_renderbuffer_);
            glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8,
                                  static_cast<GLsizei>(max_width),
                                  static_cast<GLsizei>(max_height));
            glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT,
                                      GL_RENDERBUFFER,
                                      depth_stencil_renderbuffer_);
            glBindRenderbuffer(GL_RENDERBUFFER, 0);
        }
        const GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
        if (status != GL_FRAMEBUFFER_COMPLETE) {
            ReleaseFramebuffer();
            glActiveTexture(static_cast<GLenum>(previous_active_texture));
            glBindTexture(
                GL_TEXTURE_2D,
                texture_was_owned
                    ? 0
                    : static_cast<GLuint>(previous_texture));
            glBindFramebuffer(
                GL_READ_FRAMEBUFFER,
                read_framebuffer_was_owned
                    ? 0
                    : static_cast<GLuint>(previous_read_framebuffer));
            glBindFramebuffer(
                GL_DRAW_FRAMEBUFFER,
                draw_framebuffer_was_owned
                    ? 0
                    : static_cast<GLuint>(previous_draw_framebuffer));
            glBindRenderbuffer(
                GL_RENDERBUFFER,
                renderbuffer_was_owned
                    ? 0
                    : static_cast<GLuint>(previous_renderbuffer));
            throw std::runtime_error(
                "GL framebuffer is incomplete: 0x" +
                Hex(static_cast<std::uint32_t>(status)));
        }
        framebuffer_width_ = max_width;
        framebuffer_height_ = max_height;
        glActiveTexture(static_cast<GLenum>(previous_active_texture));
        glBindTexture(GL_TEXTURE_2D,
                      texture_was_owned
                          ? color_texture_
                          : static_cast<GLuint>(previous_texture));
        glBindFramebuffer(
            GL_READ_FRAMEBUFFER,
            read_framebuffer_was_owned
                ? framebuffer_
                : static_cast<GLuint>(previous_read_framebuffer));
        glBindFramebuffer(
            GL_DRAW_FRAMEBUFFER,
            draw_framebuffer_was_owned
                ? framebuffer_
                : static_cast<GLuint>(previous_draw_framebuffer));
        glBindRenderbuffer(
            GL_RENDERBUFFER,
            renderbuffer_was_owned
                ? depth_stencil_renderbuffer_
                : static_cast<GLuint>(previous_renderbuffer));
        Log("framebuffer: rgba8 " + std::to_string(max_width) + "x" +
            std::to_string(max_height));
    }

    std::uintptr_t CurrentFramebuffer() noexcept override {
        return static_cast<std::uintptr_t>(framebuffer_);
    }

    void* GetProcAddress(const char* name) noexcept override {
        if (name == nullptr) {
            return nullptr;
        }
        const PROC address = wglGetProcAddress(name);
        const auto value = reinterpret_cast<std::intptr_t>(address);
        if (value != 0 && value != 1 && value != 2 && value != 3 && value != -1) {
            return reinterpret_cast<void*>(address);
        }
        const HMODULE opengl = GetModuleHandleW(L"opengl32.dll");
        if (opengl == nullptr) {
            return nullptr;
        }
        return reinterpret_cast<void*>(::GetProcAddress(opengl, name));
    }

    void PresentHardwareFrame(std::uint32_t width, std::uint32_t height,
                              bool duplicate, bool readback) override {
        if (context_ == nullptr || framebuffer_ == 0) {
            throw std::runtime_error("hardware frame presented without a GL context");
        }
        if (width == 0 || height == 0) {
            width = last_width_;
            height = last_height_;
        }
        if (width == 0 || height == 0) {
            if (duplicate && !readback) {
                return;
            }
            throw std::runtime_error("hardware frame has no dimensions");
        }
        last_width_ = width;
        last_height_ = height;
        if (duplicate && !readback) {
            PumpMessages();
            return;
        }

        GLint previous_read_framebuffer = 0;
        GLint previous_draw_framebuffer = 0;
        GLint previous_viewport[4] = {};
        GLint previous_pack_alignment = 4;
        GLint previous_pack_buffer = 0;
        GLint previous_read_buffer = 0;
        GLint previous_draw_buffer = 0;
        GLboolean previous_scissor = GL_FALSE;
        GLboolean previous_color_mask[4] = {GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE};
        GLfloat previous_clear_color[4] = {0.0F, 0.0F, 0.0F, 0.0F};
        glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &previous_read_framebuffer);
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &previous_draw_framebuffer);
        glGetIntegerv(GL_VIEWPORT, previous_viewport);
        glGetIntegerv(GL_PACK_ALIGNMENT, &previous_pack_alignment);
        glGetIntegerv(GL_PIXEL_PACK_BUFFER_BINDING, &previous_pack_buffer);
        glGetIntegerv(GL_READ_BUFFER, &previous_read_buffer);
        glGetIntegerv(GL_DRAW_BUFFER, &previous_draw_buffer);
        previous_scissor = glIsEnabled(GL_SCISSOR_TEST);
        glGetBooleanv(GL_COLOR_WRITEMASK, previous_color_mask);
        glGetFloatv(GL_COLOR_CLEAR_VALUE, previous_clear_color);

        if (readback) {
            glBindFramebuffer(GL_READ_FRAMEBUFFER,
                              static_cast<GLuint>(framebuffer_));
            glReadBuffer(GL_COLOR_ATTACHMENT0);
            glPixelStorei(GL_PACK_ALIGNMENT, 1);
            glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
            std::vector<std::uint8_t> bottom_up(
                static_cast<std::size_t>(width) * height * 4U);
            glReadPixels(0, 0, static_cast<GLsizei>(width),
                         static_cast<GLsizei>(height), GL_RGBA,
                         GL_UNSIGNED_BYTE, bottom_up.data());
            last_readback_.resize(bottom_up.size());
            const std::size_t row_bytes = static_cast<std::size_t>(width) * 4U;
            for (std::uint32_t y = 0; y < height; ++y) {
                std::memcpy(
                    last_readback_.data() + static_cast<std::size_t>(y) * row_bytes,
                    bottom_up.data() +
                        static_cast<std::size_t>(height - 1U - y) * row_bytes,
                    row_bytes);
            }
            last_readback_width_ = width;
            last_readback_height_ = height;
        }

        if (!headless_) {
            RECT client{};
            GetClientRect(window_, &client);
            const int client_width = std::max(1L, client.right - client.left);
            const int client_height = std::max(1L, client.bottom - client.top);
            const double scale = std::min(
                static_cast<double>(client_width) / static_cast<double>(width),
                static_cast<double>(client_height) / static_cast<double>(height));
            const int destination_width =
                std::max(1, static_cast<int>(scale * width));
            const int destination_height =
                std::max(1, static_cast<int>(scale * height));
            const int destination_x = (client_width - destination_width) / 2;
            const int destination_y = (client_height - destination_height) / 2;

            glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
            glDisable(GL_SCISSOR_TEST);
            glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
            glClearColor(0.0F, 0.0F, 0.0F, 1.0F);
            glClear(GL_COLOR_BUFFER_BIT);
            glViewport(destination_x, destination_y, destination_width,
                       destination_height);
            glBindFramebuffer(GL_READ_FRAMEBUFFER,
                              static_cast<GLuint>(framebuffer_));
            glBlitFramebuffer(0, 0, static_cast<GLint>(width),
                              static_cast<GLint>(height), destination_x,
                              destination_y, destination_x + destination_width,
                              destination_y + destination_height,
                              GL_COLOR_BUFFER_BIT, GL_LINEAR);
            SwapBuffers(device_context_);
        }

        glBindFramebuffer(GL_DRAW_FRAMEBUFFER,
                          static_cast<GLuint>(previous_draw_framebuffer));
        glDrawBuffer(static_cast<GLenum>(previous_draw_buffer));
        glBindFramebuffer(GL_READ_FRAMEBUFFER,
                          static_cast<GLuint>(previous_read_framebuffer));
        glReadBuffer(static_cast<GLenum>(previous_read_buffer));
        glViewport(previous_viewport[0], previous_viewport[1],
                   previous_viewport[2], previous_viewport[3]);
        glPixelStorei(GL_PACK_ALIGNMENT, previous_pack_alignment);
        glBindBuffer(GL_PIXEL_PACK_BUFFER,
                     static_cast<GLuint>(previous_pack_buffer));
        if (previous_scissor) {
            glEnable(GL_SCISSOR_TEST);
        } else {
            glDisable(GL_SCISSOR_TEST);
        }
        glColorMask(previous_color_mask[0], previous_color_mask[1],
                    previous_color_mask[2], previous_color_mask[3]);
        glClearColor(previous_clear_color[0], previous_clear_color[1],
                     previous_clear_color[2], previous_clear_color[3]);
        PumpMessages();
    }

    bool LastReadback(std::vector<std::uint8_t>& rgba, std::uint32_t& width,
                      std::uint32_t& height) const override {
        if (last_readback_width_ == 0 || last_readback_height_ == 0 ||
            last_readback_.empty()) {
            return false;
        }
        rgba = last_readback_;
        width = last_readback_width_;
        height = last_readback_height_;
        return true;
    }

    void DestroyContext() noexcept override {
        if (context_ == nullptr) {
            return;
        }
        if (wglGetCurrentContext() == context_) {
            ReleaseFramebuffer();
        }
        wglMakeCurrent(nullptr, nullptr);
        wglDeleteContext(context_);
        context_ = nullptr;
        framebuffer_ = 0;
        color_texture_ = 0;
        depth_stencil_renderbuffer_ = 0;
        framebuffer_width_ = 0;
        framebuffer_height_ = 0;
        last_width_ = 0;
        last_height_ = 0;
        last_readback_.clear();
        last_readback_width_ = 0;
        last_readback_height_ = 0;
    }

private:
    static WindowsOpenGLVideo* loader_video_;

    static void* LoadGlProc(const char* name) {
        return loader_video_ == nullptr ? nullptr
                                        : loader_video_->GetProcAddress(name);
    }

    static void APIENTRY DebugCallback(
        GLenum, GLenum, GLuint, GLenum severity, GLsizei,
        const GLchar* message, const void* user_parameter) {
        auto* self = const_cast<WindowsOpenGLVideo*>(
            static_cast<const WindowsOpenGLVideo*>(user_parameter));
        if (self == nullptr || message == nullptr ||
            severity == GL_DEBUG_SEVERITY_NOTIFICATION) {
            return;
        }
        self->Log([&] {
            switch (severity) {
            case GL_DEBUG_SEVERITY_HIGH: return std::string("GL debug high: ");
            case GL_DEBUG_SEVERITY_MEDIUM: return std::string("GL debug medium: ");
            case GL_DEBUG_SEVERITY_LOW: return std::string("GL debug low: ");
            default: return std::string("GL debug: ");
            }
        }() + message);
    }

    void ConfigureDebugOutput() {
        if (!glad_glDebugMessageCallback) {
            Log("GL debug requested but KHR_debug is unavailable");
            return;
        }
        glEnable(GL_DEBUG_OUTPUT);
        glEnable(GL_DEBUG_OUTPUT_SYNCHRONOUS);
        glDebugMessageCallback(&WindowsOpenGLVideo::DebugCallback, this);
        glDebugMessageControl(GL_DONT_CARE, GL_DONT_CARE,
                              GL_DEBUG_SEVERITY_NOTIFICATION, 0, nullptr,
                              GL_FALSE);
        LogGlError("GL debug output setup");
    }

    void ReleaseFramebuffer() noexcept {
        if (framebuffer_ != 0) {
            glDeleteFramebuffers(1, &framebuffer_);
            framebuffer_ = 0;
        }
        if (color_texture_ != 0) {
            glDeleteTextures(1, &color_texture_);
            color_texture_ = 0;
        }
        if (depth_stencil_renderbuffer_ != 0) {
            glDeleteRenderbuffers(1, &depth_stencil_renderbuffer_);
            depth_stencil_renderbuffer_ = 0;
        }
    }

    void PumpMessages() noexcept {
        MSG message{};
        while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
    }

    void Log(const std::string& message) noexcept {
        if (!logger_) {
            return;
        }
        try {
            logger_(message);
        } catch (...) {
        }
    }

    void LogGlError(const char* operation) noexcept {
        const GLenum error = glGetError();
        if (error != GL_NO_ERROR) {
            Log(std::string("GL error after ") + operation + ": 0x" +
                Hex(static_cast<std::uint32_t>(error)));
        }
    }

    static std::string SafeGlString(const char* value) {
        return value == nullptr ? "<unavailable>" : value;
    }

    static std::string Hex(std::uint32_t value) {
        constexpr char digits[] = "0123456789ABCDEF";
        std::string output(8, '0');
        for (int index = 7; index >= 0; --index) {
            output[static_cast<std::size_t>(index)] = digits[value & 0xFU];
            value >>= 4U;
        }
        return output;
    }

    HWND window_ = nullptr;
    HDC device_context_ = nullptr;
    bool headless_ = false;
    bool debug_requested_ = false;
    std::function<void(const std::string&)> logger_;
    HardwareContextRequest request_{};
    HGLRC context_ = nullptr;
    GLuint framebuffer_ = 0;
    GLuint color_texture_ = 0;
    GLuint depth_stencil_renderbuffer_ = 0;
    std::uint32_t framebuffer_width_ = 0;
    std::uint32_t framebuffer_height_ = 0;
    std::uint32_t last_width_ = 0;
    std::uint32_t last_height_ = 0;
    std::vector<std::uint8_t> last_readback_;
    std::uint32_t last_readback_width_ = 0;
    std::uint32_t last_readback_height_ = 0;
};

WindowsOpenGLVideo* WindowsOpenGLVideo::loader_video_ = nullptr;

} // namespace

std::unique_ptr<HardwareVideo> CreateWindowsOpenGLVideo(
    void* native_window, void* native_device_context, bool headless,
    bool debug_context, std::function<void(const std::string&)> logger) {
    return std::make_unique<WindowsOpenGLVideo>(
        native_window, native_device_context, headless, debug_context,
        std::move(logger));
}

} // namespace azahar360::platform
