#include <ctime>
#include <cstdint>
#include <exception>
#include <iostream>

#include "test_harness.h"
#include "xsdk/kernel.h"
#include "xsdk/log.h"

#ifndef AZAHAR360_BUILD_ID
#define AZAHAR360_BUILD_ID "foundation-local"
#endif

#ifndef AZAHAR360_SDK_COMMIT
#define AZAHAR360_SDK_COMMIT "unknown"
#endif

namespace {

const char* ByteOrderName() {
#if defined(__BYTE_ORDER__) && defined(__ORDER_BIG_ENDIAN__) && \
    __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
    return "big";
#elif defined(__BYTE_ORDER__) && defined(__ORDER_LITTLE_ENDIAN__) && \
    __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
    return "little";
#else
    return "unknown";
#endif
}

void Sleep16Milliseconds() {
    timespec delay{0, 16000000};
    nanosleep(&delay, nullptr);
}

} // namespace

int main() {
    xsdk_log_write("azahar360 diagnostic: begin");
    xsdk_log_write("azahar360 diagnostic: build_id=%s", AZAHAR360_BUILD_ID);
    xsdk_log_write("azahar360 diagnostic: xsdk_commit=%s", AZAHAR360_SDK_COMMIT);
    xsdk_log_write("azahar360 diagnostic: sizeof_pointer=%u sizeof_long=%u byte_order=%s",
                   static_cast<unsigned>(sizeof(void*)),
                   static_cast<unsigned>(sizeof(long)), ByteOrderName());
    xsdk_log_write("azahar360 diagnostic: log_path=%s",
                   xsdk_log_path() == nullptr ? "(null)" : xsdk_log_path());

    timespec start{};
    timespec finish{};
    clock_gettime(CLOCK_MONOTONIC, &start);
    uint32_t last_result = ERROR_SUCCESS;
    uint16_t buttons_seen = 0;
    INPUT_STATE last_input{};

    for (unsigned frame = 0; frame < 180; ++frame) {
        INPUT_STATE input{};
        const uint32_t result = XamInputGetState(0, 0, &input);
        if (result != last_result) {
            xsdk_log_write("azahar360 diagnostic: XamInputGetState result=%08X",
                           static_cast<unsigned>(result));
            last_result = result;
        }
        if (result == ERROR_SUCCESS) {
            last_input = input;
            buttons_seen = static_cast<uint16_t>(buttons_seen |
                                                 input.gamepad.buttons);
            if ((frame % 30U) == 0U) {
                xsdk_log_write(
                    "azahar360 diagnostic: pad sample=%u buttons=%04X lx=%d ly=%d rx=%d ry=%d",
                    frame, static_cast<unsigned>(input.gamepad.buttons),
                    static_cast<int>(input.gamepad.thumb_lx),
                    static_cast<int>(input.gamepad.thumb_ly),
                    static_cast<int>(input.gamepad.thumb_rx),
                    static_cast<int>(input.gamepad.thumb_ry));
            }
        }
        Sleep16Milliseconds();
    }
    clock_gettime(CLOCK_MONOTONIC, &finish);
    const int64_t elapsed_ns =
        static_cast<int64_t>(finish.tv_sec - start.tv_sec) * 1000000000LL +
        static_cast<int64_t>(finish.tv_nsec - start.tv_nsec);
    xsdk_log_write(
        "azahar360 diagnostic: timer elapsed_ms=%u buttons_seen=%04X final_buttons=%04X",
        static_cast<unsigned>(elapsed_ns / 1000000LL),
        static_cast<unsigned>(buttons_seen),
        static_cast<unsigned>(last_input.gamepad.buttons));

    azahar360::tests::TestSuiteResult portable{};
    try {
        portable = azahar360::tests::RunPortableTests(std::cout);
    } catch (const std::exception& error) {
        portable.failures = 1;
        xsdk_log_write("azahar360 selftest: portable EXCEPTION %s",
                       error.what());
    } catch (...) {
        portable.failures = 1;
        xsdk_log_write("azahar360 selftest: portable EXCEPTION unknown");
    }
    xsdk_log_write("azahar360 selftest: portable %s checks=%u failures=%u",
                   portable.passed() ? "PASS" : "FAIL",
                   static_cast<unsigned>(portable.checks),
                   static_cast<unsigned>(portable.failures));

    azahar360::tests::TestSuiteResult integration{};
    try {
        integration = azahar360::tests::RunIntegrationTests(
            "game:/azahar360-selftest", std::cout);
    } catch (const std::exception& error) {
        integration.failures = 1;
        xsdk_log_write("azahar360 selftest: integration EXCEPTION %s",
                       error.what());
    } catch (...) {
        integration.failures = 1;
        xsdk_log_write("azahar360 selftest: integration EXCEPTION unknown");
    }
    xsdk_log_write(
        "azahar360 selftest: integration %s checks=%u failures=%u frame_hash=%016llX",
        integration.passed() ? "PASS" : "FAIL",
        static_cast<unsigned>(integration.checks),
        static_cast<unsigned>(integration.failures),
        static_cast<unsigned long long>(integration.frame_hash));

    xsdk_log_write("azahar360 diagnostic: clean exit");
    return portable.passed() && integration.passed() ? 0 : 1;
}
