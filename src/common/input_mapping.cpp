#include "common/input_mapping.h"

#include "libretro.h"

#include <algorithm>
#include <cmath>

namespace azahar360 {
namespace {

float ClampAxis(float value) noexcept {
    if (!std::isfinite(value)) {
        return 0.0F;
    }
    return std::clamp(value, -1.0F, 1.0F);
}

int16_t NormalizePointerCoordinate(std::uint32_t pixel,
                                   std::uint32_t size) noexcept {
    if (size <= 1U) {
        return 0;
    }
    const double fraction = static_cast<double>(pixel) /
                            static_cast<double>(size - 1U);
    return static_cast<int16_t>(
        std::lround(-32767.0 + std::clamp(fraction, 0.0, 1.0) * 65534.0));
}

bool ButtonForId(const PadState& pad, unsigned id,
                 const TouchMapping& mapping) {
    if (id == static_cast<unsigned>(mapping.start_button_id)) {
        return pad.start;
    }
    if (id == static_cast<unsigned>(mapping.select_button_id)) {
        return pad.select;
    }
    if (id == static_cast<unsigned>(mapping.touch_button_id)) {
        return pad.touch_button || pad.pointer_pressed;
    }
    switch (id) {
    case RETRO_DEVICE_ID_JOYPAD_UP: return pad.dpad_up;
    case RETRO_DEVICE_ID_JOYPAD_DOWN: return pad.dpad_down;
    case RETRO_DEVICE_ID_JOYPAD_LEFT: return pad.dpad_left;
    case RETRO_DEVICE_ID_JOYPAD_RIGHT: return pad.dpad_right;
    case RETRO_DEVICE_ID_JOYPAD_B: return pad.a;
    case RETRO_DEVICE_ID_JOYPAD_A: return pad.b;
    case RETRO_DEVICE_ID_JOYPAD_Y: return pad.x;
    case RETRO_DEVICE_ID_JOYPAD_X: return pad.y;
    case RETRO_DEVICE_ID_JOYPAD_L: return pad.left_bumper;
    case RETRO_DEVICE_ID_JOYPAD_R: return pad.right_bumper;
    default: return false;
    }
}

std::uint16_t ButtonMask(const PadState& pad, const TouchMapping& mapping) {
    std::uint16_t mask = 0;
    for (unsigned id = 0; id < 16U; ++id) {
        if (id != RETRO_DEVICE_ID_JOYPAD_MASK &&
            ButtonForId(pad, id, mapping)) {
            mask = static_cast<std::uint16_t>(mask | (1U << id));
        }
    }
    return mask;
}

} // namespace

void VirtualTouchCursor::Reset() noexcept {
    normalized_x_ = 0.5F;
    normalized_y_ = 0.5F;
    frame_width_ = 0;
    frame_height_ = 0;
    initialized_ = false;
}

void VirtualTouchCursor::Update(float right_x, float right_y,
                                float movement_per_poll,
                                std::uint32_t frame_width,
                                std::uint32_t frame_height) noexcept {
    frame_width_ = frame_width;
    frame_height_ = frame_height;
    if (!initialized_) {
        normalized_x_ = 0.5F;
        normalized_y_ = 0.5F;
        initialized_ = true;
    }
    const float x = ClampAxis(right_x);
    const float y = ClampAxis(right_y);
    const float movement = std::clamp(movement_per_poll, 0.001F, 0.25F);
    normalized_x_ = std::clamp(normalized_x_ + x * movement, 0.0F, 1.0F);
    // XInput and PadState use +Y=up; the screen and libretro use +Y=down.
    normalized_y_ = std::clamp(normalized_y_ - y * movement, 0.0F, 1.0F);
}

void VirtualTouchCursor::ClampToFrame(std::uint32_t frame_width,
                                      std::uint32_t frame_height) noexcept {
    frame_width_ = frame_width;
    frame_height_ = frame_height;
    normalized_x_ = std::clamp(normalized_x_, 0.0F, 1.0F);
    normalized_y_ = std::clamp(normalized_y_, 0.0F, 1.0F);
}

void VirtualTouchCursor::SetNormalizedPosition(float x, float y) noexcept {
    normalized_x_ = std::clamp(x, 0.0F, 1.0F);
    normalized_y_ = std::clamp(y, 0.0F, 1.0F);
    initialized_ = true;
}

TouchPoint VirtualTouchCursor::Point(bool pressed) const noexcept {
    if (frame_width_ == 0 || frame_height_ == 0) {
        return {};
    }
    TouchPoint result;
    result.x = std::clamp(
        static_cast<int>(std::lround(normalized_x_ *
                                     static_cast<float>(frame_width_ - 1U))),
        0, static_cast<int>(frame_width_ - 1U));
    result.y = std::clamp(
        static_cast<int>(std::lround(normalized_y_ *
                                     static_cast<float>(frame_height_ - 1U))),
        0, static_cast<int>(frame_height_ - 1U));
    result.pressed = pressed;
    return result;
}

int16_t NormalizeAxis(float value) {
    return static_cast<int16_t>(std::lround(ClampAxis(value) * 32767.0F));
}

int16_t QueryInput(const PadState& pad, const VirtualTouchCursor& cursor,
                   const TouchMapping& mapping, unsigned port, unsigned device,
                   unsigned index, unsigned id) {
    if (port != 0) {
        return 0;
    }

    if (device == RETRO_DEVICE_JOYPAD && index == 0) {
        if (id == RETRO_DEVICE_ID_JOYPAD_MASK) {
            return static_cast<int16_t>(ButtonMask(pad, mapping));
        }
        return ButtonForId(pad, id, mapping) ? 1 : 0;
    }

    if (device == RETRO_DEVICE_ANALOG) {
        if (index == RETRO_DEVICE_INDEX_ANALOG_LEFT) {
            if (id == RETRO_DEVICE_ID_ANALOG_X) {
                return NormalizeAxis(pad.left_x);
            }
            if (id == RETRO_DEVICE_ID_ANALOG_Y) {
                return NormalizeAxis(-pad.left_y);
            }
        }
        if (index == RETRO_DEVICE_INDEX_ANALOG_RIGHT) {
            if (id == RETRO_DEVICE_ID_ANALOG_X) {
                return NormalizeAxis(pad.right_x);
            }
            if (id == RETRO_DEVICE_ID_ANALOG_Y) {
                return NormalizeAxis(-pad.right_y);
            }
        }
        return 0;
    }

    if (device == RETRO_DEVICE_POINTER && index == 0) {
        if (id == RETRO_DEVICE_ID_POINTER_PRESSED ||
            id == RETRO_DEVICE_ID_POINTER_COUNT) {
            return pad.touch_button || pad.pointer_pressed ? 1 : 0;
        }
        if (id == RETRO_DEVICE_ID_POINTER_IS_OFFSCREEN) {
            return 0;
        }
        if (cursor.frame_width() == 0 || cursor.frame_height() == 0) {
            return 0;
        }
        const auto point = cursor.Point(pad.touch_button || pad.pointer_pressed);
        if (id == RETRO_DEVICE_ID_POINTER_X) {
            return NormalizePointerCoordinate(
                static_cast<std::uint32_t>(point.x), cursor.frame_width());
        }
        if (id == RETRO_DEVICE_ID_POINTER_Y) {
            return NormalizePointerCoordinate(
                static_cast<std::uint32_t>(point.y), cursor.frame_height());
        }
    }
    return 0;
}

} // namespace azahar360
