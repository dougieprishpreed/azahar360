#include "platform/xbox360/xbox360_platform.h"

#include "common/frame_hash.h"

#include "default_shaders.h"
#include "xsdk/gpu.h"
#include "xsdk/kernel.h"
#include "xsdk/log.h"
#include "xsdk/present.h"
#include "xsdk/shader.h"
#include "xsdk/texture.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstring>
#include <fstream>
#include <limits>
#include <stdexcept>
#include <utility>

namespace azahar360::platform {
namespace {

constexpr std::uint32_t kPresentBuffers = 2;
constexpr std::uint32_t kPresentSwapInterval = 1;
constexpr std::uint32_t kPresentTimeoutMs = 5000;
constexpr std::uint32_t kFenceTimeoutMs = 5000;
constexpr std::uint32_t kBlackArgb = 0xFF000000U;
constexpr std::uint32_t kTextureWidth = 512;
constexpr std::uint32_t kTextureHeight = 512;
constexpr std::int16_t kStickDeadzone = 8000;
constexpr std::uint64_t kExitHoldMilliseconds = 2000;

struct QuadVertex {
    float position[2];
    float uv[2];
};
static_assert(sizeof(QuadVertex) == 16);

constexpr XsdkVertexElement kQuadLayout[] = {
    {XSDK_USAGE_POSITION, 0, XSDK_VERTEX_FLOAT2, 0, 0,
     {XSDK_COMPONENT_OWN, XSDK_COMPONENT_OWN, XSDK_COMPONENT_OWN,
      XSDK_COMPONENT_OWN},
     false},
    {XSDK_USAGE_TEXCOORD, 0, XSDK_VERTEX_FLOAT2, 0, 8,
     {XSDK_COMPONENT_OWN, XSDK_COMPONENT_OWN, XSDK_COMPONENT_OWN,
      XSDK_COMPONENT_OWN},
     false},
};
static constexpr std::uint32_t kQuadStrides[] = {sizeof(QuadVertex)};

float NormalizeStick(std::int16_t value) {
    if (value > kStickDeadzone) {
        return static_cast<float>(value - kStickDeadzone) /
               static_cast<float>(std::numeric_limits<std::int16_t>::max() -
                                  kStickDeadzone);
    }
    if (value < -kStickDeadzone) {
        return static_cast<float>(value + kStickDeadzone) /
               static_cast<float>(std::numeric_limits<std::int16_t>::max() -
                                  kStickDeadzone);
    }
    return 0.0F;
}

void WriteGpu(volatile std::uint32_t* destination, const void* source,
              std::uint32_t size_bytes) {
    const auto* bytes = static_cast<const std::uint8_t*>(source);
    for (std::uint32_t offset = 0; offset < size_bytes; offset += 4U) {
        std::uint32_t word = 0;
        std::memcpy(&word, bytes + offset, sizeof(word));
        destination[offset / 4U] = word;
    }
    xsdk_gpu_invalidate(xsdk_gpu_address(destination), size_bytes);
}

std::uint32_t StatusHex(NTSTATUS status) {
    return static_cast<std::uint32_t>(status);
}

} // namespace

struct Xbox360Platform::Impl {
    XsdkShader vertex_shader{};
    XsdkShader fragment_shader{};
    XsdkTexture texture{};
    XsdkSamplerState sampler{};
    volatile std::uint32_t* vertices = nullptr;
    std::vector<std::uint32_t> argb;
    std::uint32_t texture_width = 0;
    std::uint32_t texture_height = 0;
    std::uint32_t display_width = 0;
    std::uint32_t display_height = 0;
    std::uint32_t last_present_width = 0;
    std::uint32_t last_present_height = 0;
    std::uint32_t last_fence = 0;
    bool fence_pending = false;
    bool texture_created = false;
    bool vertex_loaded = false;
    bool fragment_loaded = false;
    bool vertices_created = false;
    bool present_open = false;
    bool gpu_open = false;
    bool first_frame = true;
};

Xbox360Platform::Xbox360Platform(Xbox360PlatformOptions options)
    : impl_(std::make_unique<Impl>()),
      options_(std::move(options)) {
    NTSTATUS status = xsdk_gpu_open();
    if (!NT_SUCCESS(status)) {
        throw std::runtime_error("xsdk_gpu_open failed: 0x" + [&] {
            constexpr char digits[] = "0123456789ABCDEF";
            const std::uint32_t value = StatusHex(status);
            std::string text(8, '0');
            for (int index = 7; index >= 0; --index) {
                text[static_cast<std::size_t>(index)] =
                    digits[value >> (index * 4) & 0xFU];
            }
            return text;
        }());
    }
    impl_->gpu_open = true;

    status = xsdk_present_open(XSDK_DISPLAY_720P, kPresentBuffers,
                               kPresentSwapInterval, &impl_->display_width,
                               &impl_->display_height);
    if (!NT_SUCCESS(status)) {
        Close();
        throw std::runtime_error("xsdk_present_open failed: 0x" +
                                 std::to_string(StatusHex(status)));
    }
    impl_->present_open = true;

    status = xsdk_shader_load(&impl_->vertex_shader, present_vert.container,
                              present_vert.container_bytes);
    if (!NT_SUCCESS(status)) {
        Close();
        throw std::runtime_error("present vertex shader load failed: 0x" +
                                 std::to_string(StatusHex(status)));
    }
    impl_->vertex_loaded = true;
    status = xsdk_shader_load(&impl_->fragment_shader, present_frag.container,
                              present_frag.container_bytes);
    if (!NT_SUCCESS(status)) {
        Close();
        throw std::runtime_error("present fragment shader load failed: 0x" +
                                 std::to_string(StatusHex(status)));
    }
    impl_->fragment_loaded = true;
    status = xsdk_shader_set_vertex_layout(
        &impl_->vertex_shader, kQuadLayout,
        static_cast<std::uint32_t>(std::size(kQuadLayout)),
        kQuadStrides);
    if (!NT_SUCCESS(status)) {
        Close();
        throw std::runtime_error("present vertex layout failed: 0x" +
                                 std::to_string(StatusHex(status)));
    }

    impl_->vertices =
        xsdk_gpu_alloc(sizeof(QuadVertex) * std::size_t{6});
    if (impl_->vertices == nullptr) {
        Close();
        throw std::runtime_error("present vertex allocation failed");
    }
    impl_->vertices_created = true;

    const XsdkSampler sampler = {
        .mag_filter = XSDK_FILTER_LINEAR,
        .min_filter = XSDK_FILTER_LINEAR,
        .mip_filter = XSDK_FILTER_POINT,
        .address_u = XSDK_ADDRESS_CLAMP,
        .address_v = XSDK_ADDRESS_CLAMP,
    };
    xsdk_texture_sampler_state(&impl_->sampler, &sampler);
    xsdk_log_write("azahar360: display=%ux%u, graphics ready",
                   static_cast<unsigned>(impl_->display_width),
                   static_cast<unsigned>(impl_->display_height));
}

Xbox360Platform::~Xbox360Platform() {
    Close();
}

void Xbox360Platform::Close() noexcept {
    if (closed_ || !impl_) {
        return;
    }
    closed_ = true;
    if (impl_->fence_pending && impl_->gpu_open) {
        const NTSTATUS status =
            xsdk_gpu_wait(impl_->last_fence, kFenceTimeoutMs);
        if (!NT_SUCCESS(status)) {
            xsdk_log_write(
                "azahar360: GPU fence wait failed during close: 0x%08X",
                static_cast<unsigned>(status));
            return;
        }
        impl_->fence_pending = false;
    }
    if (impl_->present_open) {
        xsdk_present_close();
        impl_->present_open = false;
    }
    if (impl_->texture_created) {
        xsdk_texture_free(&impl_->texture);
        impl_->texture_created = false;
    }
    if (impl_->vertices_created) {
        xsdk_gpu_free(impl_->vertices);
        impl_->vertices = nullptr;
        impl_->vertices_created = false;
    }
    if (impl_->fragment_loaded) {
        xsdk_shader_free(&impl_->fragment_shader);
        impl_->fragment_loaded = false;
    }
    if (impl_->vertex_loaded) {
        xsdk_shader_free(&impl_->vertex_shader);
        impl_->vertex_loaded = false;
    }
    if (impl_->gpu_open) {
        const NTSTATUS status = xsdk_gpu_close();
        if (!NT_SUCCESS(status)) {
            xsdk_log_write("azahar360: xsdk_gpu_close failed: 0x%08X",
                           static_cast<unsigned>(status));
        }
        impl_->gpu_open = false;
    }
}

std::uint64_t Xbox360Platform::MonotonicMilliseconds() noexcept {
    timespec value{};
    if (clock_gettime(CLOCK_MONOTONIC, &value) != 0) {
        return 0;
    }
    return static_cast<std::uint64_t>(value.tv_sec) * 1000U +
           static_cast<std::uint64_t>(value.tv_nsec / 1'000'000);
}

bool Xbox360Platform::ReadFile(const std::string& path,
                               std::vector<std::uint8_t>& bytes) const {
    std::ifstream input(path, std::ios::binary);
    if (!input) {
        return false;
    }
    input.seekg(0, std::ios::end);
    const std::streamoff size = input.tellg();
    if (size < 0) {
        return false;
    }
    input.seekg(0, std::ios::beg);
    bytes.resize(static_cast<std::size_t>(size));
    if (!bytes.empty()) {
        input.read(reinterpret_cast<char*>(bytes.data()),
                   static_cast<std::streamsize>(bytes.size()));
    }
    return input.good() || input.eof();
}

bool Xbox360Platform::WriteFile(
    const std::string& path, const std::vector<std::uint8_t>& bytes) {
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    if (!output) {
        return false;
    }
    if (!bytes.empty()) {
        output.write(reinterpret_cast<const char*>(bytes.data()),
                     static_cast<std::streamsize>(bytes.size()));
    }
    return output.good();
}

void Xbox360Platform::Log(const std::string& message) {
    xsdk_log_write("%s", message.c_str());
}

void Xbox360Platform::ConfigureAv(double sample_rate, double fps) {
    sample_rate_ = sample_rate;
    fps_ = fps;
}

std::size_t Xbox360Platform::WriteAudio(const std::int16_t* samples,
                                        std::size_t frames) {
    if (samples == nullptr) {
        return 0;
    }
    audio_frames_dropped_ += frames;
    if (!audio_warning_logged_) {
        audio_warning_logged_ = true;
        Log("audio not implemented; the console path accepts and drops samples");
    }
    return frames;
}

void Xbox360Platform::PresentFrame(const std::uint8_t* rgba,
                                   std::uint32_t width,
                                   std::uint32_t height) {
    if (rgba == nullptr || width == 0 || height == 0 ||
        width > kTextureWidth || height > kTextureHeight ||
        width > std::numeric_limits<std::uint32_t>::max() / 4U) {
        ++dropped_frame_count_;
        Log("dropped invalid software frame");
        return;
    }
    if (impl_->fence_pending) {
        const NTSTATUS status =
            xsdk_gpu_wait(impl_->last_fence, kFenceTimeoutMs);
        if (!NT_SUCCESS(status)) {
            throw std::runtime_error("previous GPU frame fence failed");
        }
        impl_->fence_pending = false;
    }

    if (!impl_->texture_created ||
        impl_->texture_width != kTextureWidth ||
        impl_->texture_height != kTextureHeight) {
        if (impl_->texture_created) {
            xsdk_texture_free(&impl_->texture);
            impl_->texture_created = false;
        }
        const NTSTATUS status = xsdk_texture_create(
            &impl_->texture, XSDK_FORMAT_A8R8G8B8, kTextureWidth,
            kTextureHeight, 1, true);
        if (!NT_SUCCESS(status)) {
            throw std::runtime_error("software frame texture creation failed");
        }
        impl_->texture_created = true;
        impl_->texture_width = kTextureWidth;
        impl_->texture_height = kTextureHeight;
    }

    impl_->argb.resize(static_cast<std::size_t>(kTextureWidth) *
                       kTextureHeight);
    std::fill(impl_->argb.begin(), impl_->argb.end(), kBlackArgb);
    for (std::uint32_t row = 0; row < height; ++row) {
        const std::uint8_t* source = rgba + row * width * 4U;
        std::uint32_t* destination =
            impl_->argb.data() + row * kTextureWidth;
        for (std::uint32_t column = 0; column < width; ++column) {
            const std::uint8_t* pixel = source + column * 4U;
            destination[column] =
                0xFF000000U |
                static_cast<std::uint32_t>(pixel[0]) << 16U |
                static_cast<std::uint32_t>(pixel[1]) << 8U |
                static_cast<std::uint32_t>(pixel[2]);
        }
    }
    last_frame_hash_ =
        HashRgba(rgba, width, height, static_cast<std::size_t>(width) * 4U);
    last_frame_.assign(
        rgba, rgba + static_cast<std::size_t>(width) * height * 4U);
    frame_width_ = width;
    frame_height_ = height;

    xsdk_texture_upload(&impl_->texture, 0, impl_->argb.data(),
                        kTextureWidth * 4U);
    xsdk_gpu_invalidate(impl_->texture.address, impl_->texture.size_bytes);

    std::uint32_t present_address = 0;
    NTSTATUS status =
        xsdk_present_begin(&present_address, kPresentTimeoutMs);
    if (!NT_SUCCESS(status)) {
        throw std::runtime_error("xsdk_present_begin failed");
    }

    if (impl_->first_frame) {
        xsdk_gpu_set_target(impl_->display_width, impl_->display_height);
        xsdk_gpu_resolve(present_address, impl_->display_width,
                         impl_->display_height, kBlackArgb);
        impl_->first_frame = false;
    }

    const float source_aspect =
        static_cast<float>(width) / static_cast<float>(height);
    const float display_aspect = static_cast<float>(impl_->display_width) /
                                 static_cast<float>(impl_->display_height);
    float half_width = 1.0F;
    float half_height = 1.0F;
    if (source_aspect > display_aspect) {
        half_height = display_aspect / source_aspect;
    } else {
        half_width = source_aspect / display_aspect;
    }
    const float max_u =
        static_cast<float>(width) / static_cast<float>(kTextureWidth);
    const float max_v =
        static_cast<float>(height) / static_cast<float>(kTextureHeight);
    const std::array<QuadVertex, 6> quad = {{
        {{-half_width, half_height}, {0.0F, 0.0F}},
        {{half_width, half_height}, {max_u, 0.0F}},
        {{-half_width, -half_height}, {0.0F, max_v}},
        {{half_width, half_height}, {max_u, 0.0F}},
        {{half_width, -half_height}, {max_u, max_v}},
        {{-half_width, -half_height}, {0.0F, max_v}},
    }};
    WriteGpu(impl_->vertices, quad.data(),
             static_cast<std::uint32_t>(sizeof(quad)));

    xsdk_gpu_set_target(impl_->display_width, impl_->display_height);
    xsdk_gpu_set_shaders(&impl_->vertex_shader, &impl_->fragment_shader);
    xsdk_built_shader_set_literals(&present_vert);
    xsdk_built_shader_set_literals(&present_frag);
    xsdk_gpu_set_texture(PRESENT_FRAG_SAMPLER_0_0, &impl_->texture,
                         &impl_->sampler);
    xsdk_gpu_set_vertices(0, xsdk_gpu_address(impl_->vertices),
                          static_cast<std::uint32_t>(sizeof(quad)));
    xsdk_gpu_draw(XSDK_PRIMITIVE_TRIANGLE_LIST,
                  static_cast<std::uint32_t>(quad.size()));
    xsdk_gpu_resolve(present_address, impl_->display_width,
                     impl_->display_height, kBlackArgb);
    impl_->last_fence = xsdk_gpu_fence();
    impl_->fence_pending = true;
    xsdk_present_end();
    ++frame_count_;
}

PadState Xbox360Platform::ReadPad() {
    PadState pad;
    INPUT_STATE input{};
    if (XamInputGetState(0, 0, &input) == ERROR_SUCCESS) {
        const auto& gamepad = input.gamepad;
        pad.a = (gamepad.buttons & INPUT_GAMEPAD_A) != 0;
        pad.b = (gamepad.buttons & INPUT_GAMEPAD_B) != 0;
        pad.x = (gamepad.buttons & INPUT_GAMEPAD_X) != 0;
        pad.y = (gamepad.buttons & INPUT_GAMEPAD_Y) != 0;
        pad.left_bumper =
            (gamepad.buttons & INPUT_GAMEPAD_LEFT_SHOULDER) != 0;
        pad.right_bumper =
            (gamepad.buttons & INPUT_GAMEPAD_RIGHT_SHOULDER) != 0;
        pad.start = (gamepad.buttons & INPUT_GAMEPAD_START) != 0;
        pad.select = (gamepad.buttons & INPUT_GAMEPAD_BACK) != 0;
        pad.touch_button =
            (gamepad.buttons & INPUT_GAMEPAD_RIGHT_THUMB) != 0;
        pad.dpad_up = (gamepad.buttons & INPUT_GAMEPAD_DPAD_UP) != 0;
        pad.dpad_down = (gamepad.buttons & INPUT_GAMEPAD_DPAD_DOWN) != 0;
        pad.dpad_left = (gamepad.buttons & INPUT_GAMEPAD_DPAD_LEFT) != 0;
        pad.dpad_right = (gamepad.buttons & INPUT_GAMEPAD_DPAD_RIGHT) != 0;
        pad.left_x = NormalizeStick(gamepad.thumb_lx);
        pad.left_y = NormalizeStick(gamepad.thumb_ly);
        pad.right_x = NormalizeStick(gamepad.thumb_rx);
        pad.right_y = NormalizeStick(gamepad.thumb_ry);

        const bool exit_combo = pad.start && pad.select;
        const std::uint64_t now = MonotonicMilliseconds();
        if (exit_combo) {
            if (back_start_since_ms_ == 0) {
                back_start_since_ms_ = now;
            } else if (now - back_start_since_ms_ >= kExitHoldMilliseconds) {
                exit_requested_ = true;
                Log("Back+Start held for two seconds; requesting shutdown");
            }
        } else {
            back_start_since_ms_ = 0;
        }
    }
    if (options_.input_script) {
        options_.input_script->Apply(pad, frame_count_);
        if (logged_script_frame_ != frame_count_) {
            logged_script_frame_ = frame_count_;
            for (const auto& change :
                 options_.input_script->AppliedChanges(frame_count_)) {
                Log(change);
            }
        }
    }
    return pad;
}

} // namespace azahar360::platform
