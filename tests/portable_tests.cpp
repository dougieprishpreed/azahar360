#include "common/audio_ring.h"
#include "common/endian.h"
#include "common/frame_input_script.h"
#include "common/guest_memory.h"
#include "common/ini.h"
#include "common/input_mapping.h"
#include "common/layout.h"
#include "common/paths.h"
#include "common/video.h"
#include "libretro.h"
#include "test_harness.h"

#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <limits>
#include <map>
#include <ostream>
#include <string>
#include <vector>

namespace {

int failures = 0;
std::size_t checks = 0;
std::ostream* test_output = nullptr;

#define CHECK(condition)                                                        \
    do {                                                                        \
        ++checks;                                                               \
        if (!(condition)) {                                                     \
            *test_output << __FILE__ << ':' << __LINE__ << ": CHECK failed: " \
                      << #condition << '\n';                                    \
            ++failures;                                                         \
        }                                                                       \
    } while (false)

template <typename T>
void StoreNative(std::uint8_t* bytes, T value) {
    std::memcpy(bytes, &value, sizeof(value));
}

void TestEndianAndGuestMemory() {
    const std::vector<std::uint8_t> bytes = {
        0xAAU, 0x78U, 0x56U, 0x34U, 0x12U, 0x00U,
    };
    std::uint32_t value = 0;
    CHECK(azahar360::LoadLittleEndian(bytes.data(), bytes.size(), 1, value));
    CHECK(value == 0x12345678U);

    azahar360::GuestMemory memory{0, 0, 0, 0, 0, 0, 0, 0, 0};
    CHECK(memory.WriteLe<std::uint64_t>(1, 0xFDECDCF644332211ULL));
    std::uint64_t round_trip = 0;
    CHECK(memory.ReadLe(1, round_trip));
    CHECK(round_trip == 0xFDECDCF644332211ULL);
    CHECK(memory.data()[1] == 0x11U);
    CHECK(!memory.ReadLe(2, round_trip));
    CHECK(!memory.WriteLe<std::uint16_t>(
        std::numeric_limits<std::size_t>::max(), 1U));

    azahar360::GuestMemory empty;
    std::uint8_t byte = 0;
    CHECK(!empty.ReadLe(0, byte));
}

void TestAudioRing() {
    azahar360::SpscRingBuffer<int> ring(4);
    CHECK(ring.empty());
    CHECK(ring.capacity() == 4);

    const int peek_values[2] = {1, 2};
    azahar360::SpscRingBuffer<int> peek_ring(3);
    CHECK(peek_ring.Push(peek_values, 2) == 2);
    int peeked[2] = {};
    CHECK(peek_ring.Peek(peeked, 2) == 2);
    CHECK(peeked[0] == 1 && peeked[1] == 2);
    CHECK(peek_ring.Pop(peeked, 2) == 2);
    CHECK(peeked[0] == 1 && peeked[1] == 2);

    bool huge_rejected = false;
    try {
        azahar360::SpscRingBuffer<int> huge(
            std::numeric_limits<std::size_t>::max());
        (void)huge;
    } catch (const std::exception&) {
        huge_rejected = true;
    }
    CHECK(huge_rejected);

    const int initial[4] = {1, 2, 3, 4};
    CHECK(ring.Push(initial, 4) == 4);
    CHECK(ring.full());
    CHECK(ring.Push(initial, 1) == 0);

    int values[4] = {};
    CHECK(ring.Pop(values, 2) == 2);
    CHECK(values[0] == 1 && values[1] == 2);

    const int replacement[3] = {5, 6, 7};
    CHECK(ring.Push(replacement, 3) == 2);
    CHECK(ring.Pop(values, 3) == 3);
    CHECK(values[0] == 3 && values[1] == 4 && values[2] == 5);
    int value = 0;
    CHECK(ring.Pop(value));
    CHECK(value == 6);
    CHECK(!ring.Pop(value));
    CHECK(ring.empty());
}

void TestIni() {
    azahar360::IniFile ini;
    std::string error;
    CHECK(ini.Parse(
        "# comment\n; another\nroot = value\n[input]\nTouch Button = R3\nempty=\n",
        error));
    CHECK(error.empty());
    CHECK(ini.Get("", "root") == std::optional<std::string>("value"));
    CHECK(ini.Get("input", "Touch Button") == std::optional<std::string>("R3"));
    CHECK(ini.Get("input", "empty") == std::optional<std::string>(""));
    CHECK(!ini.Parse("[broken\nkey=value\n", error));
    CHECK(!error.empty());
    CHECK(!ini.Parse("missing separator\n", error));
}

void TestFrameInputScript() {
    azahar360::FrameInputScript script;
    std::string error;
    CHECK(script.Parse(
        "# held setup input\n"
        "hold a,start 0 5\n"
        "axis left 0.5 -1 2 3\n"
        "capture welcome 4\n"
        "stop 10\n",
        error));
    CHECK(error.empty());

    azahar360::PadState pad;
    script.Apply(pad, 0);
    CHECK(pad.a && pad.start);
    CHECK(!pad.b);
    pad = {};
    script.Apply(pad, 2);
    CHECK(pad.left_x == 0.5F && pad.left_y == -1.0F);
    CHECK(pad.a);
    CHECK(script.CaptureLabel(4) == std::optional<std::string>("welcome"));
    CHECK(!script.CaptureLabel(5).has_value());
    CHECK(!script.ShouldStop(9));
    CHECK(script.ShouldStop(10));
    CHECK(script.AppliedChanges(0).size() == 1);
    CHECK(script.AppliedChanges(5).size() == 2);

    CHECK(!script.Parse("hold nope 0 5\n", error));
    CHECK(error.find("line 1") != std::string::npos);
    CHECK(!script.Parse("axis right 0 -1 0 5\n", error));
    CHECK(error.find("line 1") != std::string::npos);
    CHECK(!script.Parse("axis left 1.1 0 0 5\n", error));
    CHECK(!script.Parse("capture label -1\n", error));
    CHECK(!script.Parse("stop 1\nstop 2\n", error));
    CHECK(!script.Parse(
        "stop 18446744073709551615\nhold a 18446744073709551615 2\n",
        error));
}

void TestPaths() {
    CHECK(azahar360::NormalizePath("game:\\games\\..\\roms/./a.3ds") ==
          "game:/roms/a.3ds");
    CHECK(azahar360::NormalizePath("/a/../../b") == "/b");
    CHECK(azahar360::JoinPath("game:/", "../saves/game") == "game:/saves/game");

    const azahar360::DevicePathResolver resolver({
        {"game", "game:/"},
        {"Hdd1", "Hdd1:/content"},
    });
    std::string resolved;
    CHECK(resolver.Resolve("GAME", "../cache", resolved));
    CHECK(resolved == "game:/cache");
    CHECK(resolver.ResolveConfigured("hdd1:\\roms\\game.3ds", resolved));
    CHECK(resolved == "hdd1:/content/roms/game.3ds");
    CHECK(!resolver.Resolve("usb", "file", resolved));
}

void TestVideoConversion() {
    std::array<std::uint8_t, 16> rgb565{};
    StoreNative<std::uint16_t>(rgb565.data() + 0, 0xF800U);
    StoreNative<std::uint16_t>(rgb565.data() + 2, 0x07E0U);
    StoreNative<std::uint16_t>(rgb565.data() + 4, 0x001FU);
    StoreNative<std::uint16_t>(rgb565.data() + 6, 0xA5A5U);
    StoreNative<std::uint16_t>(rgb565.data() + 8, 0xFFFFU);
    StoreNative<std::uint16_t>(rgb565.data() + 10, 0x0000U);
    StoreNative<std::uint16_t>(rgb565.data() + 12, 0x8410U);

    const auto frame = azahar360::ConvertFrame(rgb565.data(), 3, 2, 8,
                                                azahar360::PixelFormat::rgb565);
    CHECK(frame.has_value());
    CHECK(frame->width == 3 && frame->height == 2);
    CHECK(frame->pixels[0] == 255 && frame->pixels[1] == 0 &&
          frame->pixels[2] == 0 && frame->pixels[3] == 255);
    CHECK(frame->pixels[4] == 0 && frame->pixels[5] == 255 &&
          frame->pixels[6] == 0);
    CHECK(frame->pixels[8] == 0 && frame->pixels[9] == 0 &&
          frame->pixels[10] == 255);
    CHECK(frame->pixels[12] == 255 && frame->pixels[13] == 255 &&
          frame->pixels[14] == 255);
    CHECK(frame->pixels[16] == 0 && frame->pixels[17] == 0 &&
          frame->pixels[18] == 0);
    CHECK(frame->pixels[20] == 132 && frame->pixels[21] == 130 &&
          frame->pixels[22] == 132);
    CHECK(frame->Fnv1a() != 0U);

    std::array<std::uint8_t, 8> xrgb{};
    StoreNative<std::uint32_t>(xrgb.data(), 0x00123456U);
    StoreNative<std::uint32_t>(xrgb.data() + 4, 0x00ABCDEFU);
    const auto xrgb_frame = azahar360::ConvertFrame(
        xrgb.data(), 2, 1, 8, azahar360::PixelFormat::xrgb8888);
    CHECK(xrgb_frame.has_value());
    CHECK(xrgb_frame->pixels[0] == 0x12 && xrgb_frame->pixels[1] == 0x34 &&
          xrgb_frame->pixels[2] == 0x56);
    CHECK(xrgb_frame->pixels[4] == 0xAB && xrgb_frame->pixels[5] == 0xCD &&
          xrgb_frame->pixels[6] == 0xEF);

    std::array<std::uint8_t, 16> rgb1555{};
    StoreNative<std::uint16_t>(rgb1555.data() + 0, 0x7C00U);
    StoreNative<std::uint16_t>(rgb1555.data() + 2, 0x03E0U);
    StoreNative<std::uint16_t>(rgb1555.data() + 8, 0x001FU);
    StoreNative<std::uint16_t>(rgb1555.data() + 10, 0x7FFFU);
    const auto rgb1555_frame = azahar360::ConvertFrame(
        rgb1555.data(), 2, 2, 8, azahar360::PixelFormat::rgb1555);
    CHECK(rgb1555_frame.has_value());
    CHECK(rgb1555_frame->pixels[0] == 255 && rgb1555_frame->pixels[1] == 0 &&
          rgb1555_frame->pixels[2] == 0);
    CHECK(rgb1555_frame->pixels[4] == 0 && rgb1555_frame->pixels[5] == 255 &&
          rgb1555_frame->pixels[6] == 0);
    CHECK(rgb1555_frame->pixels[8] == 0 && rgb1555_frame->pixels[9] == 0 &&
          rgb1555_frame->pixels[10] == 255);
    CHECK(rgb1555_frame->pixels[12] == 255 && rgb1555_frame->pixels[13] == 255 &&
          rgb1555_frame->pixels[14] == 255);

    CHECK(!azahar360::ConvertFrame(rgb565.data(), 3, 2, 5,
                                    azahar360::PixelFormat::rgb565)
               .has_value());
    CHECK(!azahar360::ConvertFrame(nullptr, 1, 1, 4,
                                    azahar360::PixelFormat::xrgb8888)
               .has_value());
    CHECK(!azahar360::ConvertFrame(rgb565.data(),
                                    std::numeric_limits<std::uint32_t>::max(), 1,
                                    8, azahar360::PixelFormat::rgb565)
               .has_value());
    CHECK(!azahar360::ConvertFrame(rgb565.data(), 1, 2,
                                    std::numeric_limits<std::size_t>::max(),
                                    azahar360::PixelFormat::rgb565)
               .has_value());
}

void TestLayoutAndInput() {
    azahar360::LayoutOptions fit;
    const auto stacked = azahar360::CalculateScreenLayout(1280, 720, fit);
    CHECK(stacked.has_value());
    CHECK(std::abs(stacked->scale - 1.5) < 1e-9);
    CHECK(std::abs(stacked->top.x - 340.0) < 1e-9);
    CHECK(std::abs(stacked->top.y) < 1e-9);
    CHECK(std::abs(stacked->top.width - 600.0) < 1e-9);
    CHECK(std::abs(stacked->top.height - 360.0) < 1e-9);
    CHECK(std::abs(stacked->bottom.x - 400.0) < 1e-9);
    CHECK(std::abs(stacked->bottom.y - 360.0) < 1e-9);
    CHECK(std::abs(stacked->bottom.width - 480.0) < 1e-9);

    fit.arrangement = azahar360::ScreenArrangement::side_by_side;
    const auto side = azahar360::CalculateScreenLayout(1280, 720, fit);
    CHECK(side.has_value());
    CHECK(std::abs(side->scale - 16.0 / 9.0) < 1e-9);
    CHECK(side->bottom.x > side->top.x);

    azahar360::LayoutOptions integer;
    integer.scale_policy = azahar360::ScalePolicy::integer;
    const auto integer_layout = azahar360::CalculateScreenLayout(1280, 720, integer);
    CHECK(integer_layout.has_value());
    CHECK(integer_layout->scale == 1.0);

    azahar360::LayoutOptions invalid;
    invalid.scale_policy = azahar360::ScalePolicy::fixed;
    invalid.fixed_scale = 100.0;
    CHECK(!azahar360::CalculateScreenLayout(1280, 720, invalid).has_value());
    CHECK(!azahar360::CalculateScreenLayout(0, 720, fit).has_value());

    CHECK(azahar360::NormalizeAxis(1.0F) == 32767);
    CHECK(azahar360::NormalizeAxis(-1.0F) == -32767);

    azahar360::PadState pad;
    pad.a = true;
    pad.b = true;
    pad.x = true;
    pad.y = true;
    pad.start = true;
    pad.left_bumper = true;
    pad.left_x = 1.0F;
    pad.left_y = 1.0F;
    pad.right_x = 1.0F;
    pad.right_y = 1.0F;
    pad.touch_button = true;
    azahar360::TouchMapping mapping;
    mapping.start_button_id = RETRO_DEVICE_ID_JOYPAD_L2;
    azahar360::VirtualTouchCursor cursor;
    cursor.ClampToFrame(400, 240);
    cursor.SetNormalizedPosition(0.0F, 0.0F);

    azahar360::PadState positional;
    positional.a = true;
    CHECK(azahar360::QueryInput(positional, cursor, mapping, 0,
                                RETRO_DEVICE_JOYPAD, 0,
                                RETRO_DEVICE_ID_JOYPAD_B) == 1);
    CHECK(azahar360::QueryInput(positional, cursor, mapping, 0,
                                RETRO_DEVICE_JOYPAD, 0,
                                RETRO_DEVICE_ID_JOYPAD_A) == 0);
    positional = {};
    positional.b = true;
    CHECK(azahar360::QueryInput(positional, cursor, mapping, 0,
                                RETRO_DEVICE_JOYPAD, 0,
                                RETRO_DEVICE_ID_JOYPAD_A) == 1);
    positional = {};
    positional.x = true;
    CHECK(azahar360::QueryInput(positional, cursor, mapping, 0,
                                RETRO_DEVICE_JOYPAD, 0,
                                RETRO_DEVICE_ID_JOYPAD_Y) == 1);
    positional = {};
    positional.y = true;
    CHECK(azahar360::QueryInput(positional, cursor, mapping, 0,
                                RETRO_DEVICE_JOYPAD, 0,
                                RETRO_DEVICE_ID_JOYPAD_X) == 1);

    CHECK(azahar360::QueryInput(pad, cursor, mapping, 0,
                                RETRO_DEVICE_JOYPAD, 0,
                                RETRO_DEVICE_ID_JOYPAD_A) == 1);
    CHECK(azahar360::QueryInput(pad, cursor, mapping, 0,
                                RETRO_DEVICE_JOYPAD, 0,
                                RETRO_DEVICE_ID_JOYPAD_B) == 1);
    CHECK(azahar360::QueryInput(pad, cursor, mapping, 0,
                                RETRO_DEVICE_JOYPAD, 0,
                                RETRO_DEVICE_ID_JOYPAD_L2) == 1);
    CHECK(azahar360::QueryInput(pad, cursor, mapping, 0,
                                RETRO_DEVICE_JOYPAD, 0,
                                RETRO_DEVICE_ID_JOYPAD_START) == 0);
    const auto mask = azahar360::QueryInput(pad, cursor, mapping, 0,
                                            RETRO_DEVICE_JOYPAD, 0,
                                            RETRO_DEVICE_ID_JOYPAD_MASK);
    CHECK((mask & (1 << RETRO_DEVICE_ID_JOYPAD_A)) != 0);
    CHECK((mask & (1 << RETRO_DEVICE_ID_JOYPAD_B)) != 0);
    CHECK((mask & (1 << RETRO_DEVICE_ID_JOYPAD_X)) != 0);
    CHECK((mask & (1 << RETRO_DEVICE_ID_JOYPAD_Y)) != 0);
    CHECK(azahar360::QueryInput(pad, cursor, mapping, 0,
                                RETRO_DEVICE_ANALOG,
                                RETRO_DEVICE_INDEX_ANALOG_LEFT,
                                RETRO_DEVICE_ID_ANALOG_Y) == -32767);
    CHECK(azahar360::QueryInput(pad, cursor, mapping, 0,
                                RETRO_DEVICE_ANALOG,
                                RETRO_DEVICE_INDEX_ANALOG_RIGHT,
                                RETRO_DEVICE_ID_ANALOG_X) == 32767);
    CHECK(azahar360::QueryInput(pad, cursor, mapping, 0,
                                RETRO_DEVICE_ANALOG,
                                RETRO_DEVICE_INDEX_ANALOG_RIGHT,
                                RETRO_DEVICE_ID_ANALOG_Y) == -32767);
    CHECK(azahar360::QueryInput(pad, cursor, mapping, 0,
                                RETRO_DEVICE_POINTER, 0,
                                RETRO_DEVICE_ID_POINTER_PRESSED) == 1);
    CHECK(azahar360::QueryInput(pad, cursor, mapping, 0,
                                RETRO_DEVICE_POINTER, 0,
                                RETRO_DEVICE_ID_POINTER_X) == -32767);
    CHECK(azahar360::QueryInput(pad, cursor, mapping, 0,
                                RETRO_DEVICE_POINTER, 0,
                                RETRO_DEVICE_ID_POINTER_Y) == -32767);

    cursor.SetNormalizedPosition(1.0F, 1.0F);
    CHECK(azahar360::QueryInput(pad, cursor, mapping, 0,
                                RETRO_DEVICE_POINTER, 0,
                                RETRO_DEVICE_ID_POINTER_X) == 32767);
    CHECK(azahar360::QueryInput(pad, cursor, mapping, 0,
                                RETRO_DEVICE_POINTER, 0,
                                RETRO_DEVICE_ID_POINTER_Y) == 32767);

    cursor.SetNormalizedPosition(0.5F, 0.5F);
    const auto center = cursor.Point(true);
    CHECK(center.x == 200 || center.x == 199);
    CHECK(center.y == 120 || center.y == 119);

    cursor.Reset();
    cursor.ClampToFrame(100, 100);
    cursor.Update(1.0F, 1.0F, 0.1F, 100, 100);
    CHECK(std::abs(cursor.normalized_x() - 0.6F) < 1e-6F);
    CHECK(std::abs(cursor.normalized_y() - 0.4F) < 1e-6F);
    cursor.Update(1.0F, 1.0F, 0.1F, 100, 100);
    CHECK(std::abs(cursor.normalized_x() - 0.7F) < 1e-6F);
    CHECK(std::abs(cursor.normalized_y() - 0.3F) < 1e-6F);
    cursor.SetNormalizedPosition(-1.0F, 2.0F);
    CHECK(cursor.normalized_x() == 0.0F && cursor.normalized_y() == 1.0F);

    CHECK(azahar360::QueryInput(pad, cursor, mapping, 0,
                                RETRO_DEVICE_POINTER, 0,
                                RETRO_DEVICE_ID_POINTER_IS_OFFSCREEN) == 0);
}

} // namespace

azahar360::tests::TestSuiteResult azahar360::tests::RunPortableTests(
    std::ostream& output) {
    test_output = &output;
    failures = 0;
    checks = 0;
    TestEndianAndGuestMemory();
    TestAudioRing();
    TestIni();
    TestFrameInputScript();
    TestPaths();
    TestVideoConversion();
    TestLayoutAndInput();

    return {checks, static_cast<std::size_t>(failures), 0};
}
