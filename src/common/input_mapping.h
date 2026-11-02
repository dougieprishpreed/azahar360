#pragma once

#include <cstdint>

namespace azahar360 {

// Physical Xbox controller state. A is bottom, B is right, X is left, Y is top.
// Both sticks use XInput's convention: +Y is up.
struct PadState {
    bool a = false;
    bool b = false;
    bool x = false;
    bool y = false;
    bool left_bumper = false;
    bool right_bumper = false;
    bool start = false;
    bool select = false;
    bool touch_button = false;
    bool dpad_up = false;
    bool dpad_down = false;
    bool dpad_left = false;
    bool dpad_right = false;
    float left_x = 0.0F;
    float left_y = 0.0F;
    float right_x = 0.0F;
    float right_y = 0.0F;
    bool pointer_valid = false;
    float pointer_x = 0.5F;
    float pointer_y = 0.5F;
    bool pointer_pressed = false;
};

struct TouchPoint {
    int x = 0;
    int y = 0;
    bool pressed = false;
};

struct TouchMapping {
    int start_button_id = 3;  // RETRO_DEVICE_ID_JOYPAD_START
    int select_button_id = 2; // RETRO_DEVICE_ID_JOYPAD_SELECT
    int touch_button_id = 14; // RETRO_DEVICE_ID_JOYPAD_R3
    float movement_per_poll = 0.04F;
};

class VirtualTouchCursor {
public:
    void Reset() noexcept;
    void Update(float right_x, float right_y, float movement_per_poll,
                std::uint32_t frame_width, std::uint32_t frame_height) noexcept;
    void ClampToFrame(std::uint32_t frame_width,
                      std::uint32_t frame_height) noexcept;
    void SetNormalizedPosition(float x, float y) noexcept;

    TouchPoint Point(bool pressed) const noexcept;
    float normalized_x() const noexcept { return normalized_x_; }
    float normalized_y() const noexcept { return normalized_y_; }
    std::uint32_t frame_width() const noexcept { return frame_width_; }
    std::uint32_t frame_height() const noexcept { return frame_height_; }

private:
    float normalized_x_ = 0.5F;
    float normalized_y_ = 0.5F;
    std::uint32_t frame_width_ = 0;
    std::uint32_t frame_height_ = 0;
    bool initialized_ = false;
};

int16_t NormalizeAxis(float value);

int16_t QueryInput(const PadState& pad, const VirtualTouchCursor& cursor,
                   const TouchMapping& mapping, unsigned port, unsigned device,
                   unsigned index, unsigned id);

} // namespace azahar360
