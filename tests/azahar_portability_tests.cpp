#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <string>
#include <type_traits>

#include "common/frame_hash.h"
#include "audio_core/hle/shared_memory.h"
#include "core/file_sys/archive_backend.h"
#include "core/hle/ipc.h"
#include "core/hle/result.h"
#include "core/hle/service/apt/applet_manager.h"
#include "core/hle/service/gsp/gsp_command.h"
#include "core/hle/service/gsp/gsp_gpu.h"
#include "core/hle/service/hid/hid.h"
#include "core/file_sys/ncch_container.h"
#include "video_core/pica/pica_core.h"
#include "video_core/pica/vertex_loader.h"

namespace {

template <typename T, std::size_t N>
void StoreLe(std::array<std::uint8_t, N>& bytes, std::size_t offset,
             T value) {
    using Unsigned = std::make_unsigned_t<T>;
    const auto unsigned_value = static_cast<Unsigned>(value);
    for (std::size_t index = 0; index < sizeof(T); ++index) {
        bytes[offset + index] = static_cast<std::uint8_t>(
            unsigned_value >> (index * 8U));
    }
}

bool Expect(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "portability check failed: " << message << '\n';
    }
    return condition;
}

} // namespace

int main() {
    static_assert(sizeof(ExHeader_Header) == 0x800);
    static_assert(sizeof(ExHeader_CodeSegmentInfo) == 0x0C);
    static_assert(sizeof(IPC::Header) == sizeof(u32));
    static_assert(sizeof(IPC::StaticBufferDescInfo) == sizeof(u32));
    static_assert(sizeof(IPC::MappedBufferDescInfo) == sizeof(u32));
    static_assert(sizeof(Result) == sizeof(u32));
    static_assert(sizeof(FileSys::Mode) == sizeof(u32));
    static_assert(sizeof(Service::GSP::SubmitCmdListCommand) == 0x1C);
    static_assert(sizeof(Service::GSP::FrameBufferInfo) == 0x1C);
    static_assert(sizeof(Service::HID::PadState) == 4);
    static_assert(sizeof(Service::HID::SharedMem) == 0x238);
    static_assert(std::is_standard_layout_v<AudioCore::HLE::SourceConfiguration::Configuration>);
    static_assert(std::is_trivially_copyable_v<
                  AudioCore::HLE::SourceConfiguration::Configuration>);
    static_assert(sizeof(AudioCore::HLE::SourceConfiguration::Configuration) == 192);
    static_assert(std::is_standard_layout_v<AudioCore::HLE::DspConfiguration>);
    static_assert(std::is_trivially_copyable_v<AudioCore::HLE::DspConfiguration>);
    static_assert(sizeof(AudioCore::HLE::DspConfiguration) == 196);
    static_assert(std::is_standard_layout_v<Service::APT::CaptureBufferInfo>);
    static_assert(std::is_trivially_copyable_v<Service::APT::CaptureBufferInfo>);
    static_assert(alignof(AudioCore::HLE::DspMemory) >=
                  alignof(AudioCore::HLE::SharedMemory));

    std::array<std::uint8_t, 0x800> bytes{};
    StoreLe(bytes, offsetof(ExHeader_CodeSetInfo, text) +
                       offsetof(ExHeader_CodeSegmentInfo, address),
            0x00100000U);
    StoreLe(bytes, offsetof(ExHeader_CodeSetInfo, text) +
                       offsetof(ExHeader_CodeSegmentInfo, num_max_pages),
            0x23U);
    StoreLe(bytes, offsetof(ExHeader_CodeSetInfo, text) +
                       offsetof(ExHeader_CodeSegmentInfo, code_size),
            0x18000U);
    StoreLe(bytes, offsetof(ExHeader_CodeSetInfo, stack_size), 0x20000U);
    StoreLe(bytes, offsetof(ExHeader_CodeSetInfo, bss_size), 0x3456U);
    StoreLe(bytes, offsetof(ExHeader_Header, system_info) +
                       offsetof(ExHeader_SystemInfo, save_data_size),
            0x1020304050607080ULL);
    StoreLe(bytes, offsetof(ExHeader_Header, arm11_system_local_caps) +
                       offsetof(ExHeader_ARM11_SystemLocalCaps,
                                core1_schedule_flags),
            std::uint16_t{0x0081});

    ExHeader_Header header{};
    std::memcpy(&header, bytes.data(), bytes.size());

    bool passed = true;
    passed &= Expect(header.codeset_info.text.address == 0x00100000U,
                     "text address byte order");
    passed &= Expect(header.codeset_info.text.num_max_pages == 0x23U,
                     "text page count byte order");
    passed &= Expect(header.codeset_info.text.code_size == 0x18000U,
                     "text size byte order");
    passed &= Expect(header.codeset_info.stack_size == 0x20000U,
                     "stack size byte order");
    passed &= Expect(header.codeset_info.bss_size == 0x3456U,
                     "BSS size byte order");
    passed &= Expect(header.system_info.save_data_size ==
                         0x1020304050607080ULL,
                     "save-data size byte order");
    passed &= Expect(
        header.arm11_system_local_caps.max_cpu == 1U,
        "scheduled-core bitfield little-endian mapping");
    passed &= Expect(
        header.arm11_system_local_caps.schedule_mode.Value() == 1U,
        "schedule-mode bitfield little-endian mapping");

    alignas(u32_le) const std::array<std::uint8_t, 8> command_words = {
        0x78U, 0x56U, 0x34U, 0x12U, 0xEFU, 0xCDU, 0xABU, 0x89U,
    };
    Pica::PicaCore::CommandList command_list;
    command_list.Reset(0, command_words.data(),
                       static_cast<std::uint32_t>(command_words.size()));
    passed &= Expect(static_cast<std::uint32_t>(command_list.head[0]) ==
                         0x12345678U,
                     "PICA command word byte order");
    passed &= Expect(static_cast<std::uint32_t>(command_list.head[1]) ==
                         0x89ABCDEFU,
                     "PICA command word byte order");

    const std::array<std::uint8_t, 2> signed_short = {0x34U, 0x12U};
    passed &= Expect(
        Pica::DecodeVertexAttribute<std::int16_t>(signed_short.data()) ==
            0x1234,
        "vertex s16 byte order");
    const std::array<std::uint8_t, 4> guest_float = {
        0x00U, 0x00U, 0xC0U, 0x3FU,
    };
    passed &= Expect(
        Pica::DecodeVertexAttribute<float>(guest_float.data()) == 1.5F,
        "vertex f32 byte order");

    const std::array<std::uint8_t, 2> guest_index = {0xEFU, 0xBEU};
    passed &= Expect(Pica::DecodeIndex16(guest_index.data()) == 0xBEEFU,
                     "PICA u16 index byte order");

    AudioCore::HLE::SourceConfiguration::Configuration source_config{};
    std::array<std::uint8_t, sizeof(source_config)> source_bytes{};
    StoreLe(source_bytes,
            offsetof(AudioCore::HLE::SourceConfiguration::Configuration,
                     flags1_raw),
            std::uint16_t{0x0026});
    std::memcpy(&source_config, source_bytes.data(), source_bytes.size());
    passed &= Expect(source_config.mono_or_stereo.Value() ==
                         AudioCore::HLE::SourceConfiguration::Configuration::MonoOrStereo::Stereo,
                     "DSP mono/stereo wire byte order");
    passed &= Expect(source_config.format.Value() ==
                         AudioCore::HLE::SourceConfiguration::Configuration::Format::PCM16,
                     "DSP source format wire byte order");
    passed &= Expect(source_config.fade_in.Value() == 1,
                     "DSP fade-in wire byte order");

    AudioCore::HLE::DspConfiguration dsp_config{};
    std::array<std::uint8_t, sizeof(dsp_config)> dsp_bytes{};
    StoreLe(dsp_bytes, offsetof(AudioCore::HLE::DspConfiguration, output_format),
            std::uint16_t{1});
    std::memcpy(&dsp_config, dsp_bytes.data(), dsp_bytes.size());
    passed &= Expect(dsp_config.output_format ==
                         AudioCore::HLE::DspConfiguration::OutputFormat::Stereo,
                     "DSP output-format wire byte order");

    Service::APT::CaptureBufferInfo capture_info{};
    std::array<std::uint8_t, sizeof(capture_info)> capture_bytes{};
    StoreLe(capture_bytes,
            offsetof(Service::APT::CaptureBufferInfo, top_screen_format),
            std::uint32_t{2});
    std::memcpy(&capture_info, capture_bytes.data(), capture_bytes.size());
    passed &= Expect(capture_info.top_screen_format ==
                         Service::APT::DisplayBufferMode::R5G6B5,
                     "APT capture format wire byte order");

    Pica::RegsInternal registers{};
    registers.reg_array[PICA_REG_INDEX(rasterizer.cull_mode)] = 2;
    passed &= Expect(registers.rasterizer.cull_mode.Value() ==
                         Pica::RasterizerRegs::CullMode::KeepCounterClockWise,
                     "PICA register native word decoding");

    constexpr u32 expected_ipc_header = 0x12340083U;
    passed &= Expect(IPC::MakeHeader(0x1234, 2, 3) == expected_ipc_header,
                     "IPC header native word encoding");
    const IPC::Header incoming_header{expected_ipc_header};
    passed &= Expect(incoming_header.command_id.Value() == 0x1234,
                     "IPC header native command-id decoding");
    passed &= Expect(incoming_header.normal_params_size.Value() == 2 &&
                         incoming_header.translate_params_size.Value() == 3,
                     "IPC header native parameter-size decoding");

    const u32 static_desc = IPC::StaticBufferDesc(0x123, 5);
    passed &= Expect(static_desc == 0x0048D402U,
                     "IPC static-buffer descriptor raw golden");
    passed &= Expect(IPC::StaticBufferDesc(0x100, 3) == 0x00400C02U &&
                         IPC::StaticBufferDesc(0x3FFFF, 0xF) == 0xFFFFFC02U,
                     "IPC static-buffer boundary raw goldens");
    passed &= Expect(IPC::GetDescriptorType(static_desc) == IPC::StaticBuffer,
                     "IPC static-buffer descriptor type classification");
    const IPC::StaticBufferDescInfo static_info{static_desc};
    passed &= Expect(static_info.descriptor_type.Value() == IPC::StaticBuffer,
                     "IPC static-buffer descriptor type");
    passed &= Expect(static_info.buffer_id.Value() == 5 &&
                         static_info.size.Value() == 0x123,
                     "IPC static-buffer descriptor native decoding");

    const u32 mapped_desc = IPC::MappedBufferDesc(0x1234, IPC::RW);
    passed &= Expect(mapped_desc == 0x0001234EU,
                     "IPC mapped-buffer descriptor raw golden");
    passed &= Expect(IPC::MappedBufferDesc(0x200, IPC::RW) == 0x0000200EU &&
                         IPC::MappedBufferDesc(0x10, IPC::R) == 0x0000010AU &&
                         IPC::MappedBufferDesc(0x10, IPC::W) == 0x0000010CU,
                     "IPC mapped-buffer permission raw goldens");
    passed &= Expect(IPC::GetDescriptorType(mapped_desc) == IPC::MappedBuffer,
                     "IPC mapped-buffer descriptor type classification");
    const IPC::MappedBufferDescInfo mapped_info{mapped_desc};
    passed &= Expect((mapped_info.flags.Value() & IPC::MappedBuffer) != 0,
                     "IPC mapped-buffer descriptor type");
    passed &= Expect(mapped_info.perms.Value() == IPC::RW &&
                         mapped_info.size.Value() == 0x1234,
                     "IPC mapped-buffer descriptor native decoding");

    constexpr Result sample_error(ErrorDescription::NotFound, ErrorModule::FS,
                                  ErrorSummary::NotFound, ErrorLevel::Permanent);
    constexpr Result http_error(102, ErrorModule::HTTP,
                                ErrorSummary::InvalidState, ErrorLevel::Permanent);
    passed &= Expect(sample_error.IsError(), "Result native error flag");
    passed &= Expect(http_error.raw == 0xD8A0A066U,
                     "Result native raw golden");
    passed &= Expect(sample_error.description.Value() ==
                         static_cast<u32>(ErrorDescription::NotFound),
                     "Result native description decoding");
    passed &= Expect(sample_error.module.Value() == ErrorModule::FS,
                     "Result native module decoding");
    passed &= Expect(sample_error.summary.Value() == ErrorSummary::NotFound,
                     "Result native summary decoding");
    passed &= Expect(sample_error.level.Value() == ErrorLevel::Permanent,
                     "Result native level decoding");

    const std::array<std::uint8_t, 24> tight_frame = {
        0x00U, 0x11U, 0x22U, 0xFFU, 0x33U, 0x44U, 0x55U, 0xFFU,
        0x66U, 0x77U, 0x88U, 0xFFU, 0x99U, 0xAAU, 0xBBU, 0xFFU,
        0xCCU, 0xDDU, 0xEEU, 0xFFU, 0x12U, 0x34U, 0x56U, 0xFFU,
    };
    const std::array<std::uint8_t, 32> padded_frame = {
        0x00U, 0x11U, 0x22U, 0xFFU, 0x33U, 0x44U, 0x55U, 0xFFU,
        0x66U, 0x77U, 0x88U, 0xFFU, 0xA5U, 0xA5U, 0xA5U, 0xA5U,
        0x99U, 0xAAU, 0xBBU, 0xFFU, 0xCCU, 0xDDU, 0xEEU, 0xFFU,
        0x12U, 0x34U, 0x56U, 0xFFU, 0x5AU, 0x5AU, 0x5AU, 0x5AU,
    };
    passed &= Expect(
        azahar360::HashRgba(tight_frame.data(), 3, 2, 12) ==
            azahar360::HashBytes(tight_frame.data(), tight_frame.size()),
        "tight RGBA frame hash equivalence");
    passed &= Expect(
        azahar360::HashRgba(padded_frame.data(), 3, 2, 16) ==
            azahar360::HashBytes(tight_frame.data(), tight_frame.size()),
        "padded RGBA pitch hash equivalence");

    FileSys::Mode file_mode{};
    file_mode.hex = 6;
    passed &= Expect(file_mode.write_flag.Value() == 1 &&
                         file_mode.create_flag.Value() == 1 &&
                         file_mode.read_flag.Value() == 0,
                     "native FileSys Mode decoding");

    Service::GSP::SubmitCmdListCommand submit_command{};
    std::array<std::uint8_t, sizeof(submit_command)> submit_bytes{};
    StoreLe(submit_bytes,
            offsetof(Service::GSP::SubmitCmdListCommand, address),
            std::uint32_t{0x12345678});
    StoreLe(submit_bytes, offsetof(Service::GSP::SubmitCmdListCommand, size),
            std::uint32_t{0x9ABCDEF0});
    std::memcpy(&submit_command, submit_bytes.data(), submit_bytes.size());
    passed &= Expect(submit_command.address == 0x12345678U &&
                         submit_command.size == 0x9ABCDEF0U,
                     "GSP submit command LE shared-memory decoding");

    Service::GSP::FrameBufferInfo framebuffer{};
    std::array<std::uint8_t, sizeof(framebuffer)> framebuffer_bytes{};
    StoreLe(framebuffer_bytes,
            offsetof(Service::GSP::FrameBufferInfo, address_left),
            std::uint32_t{0x18000000});
    StoreLe(framebuffer_bytes, offsetof(Service::GSP::FrameBufferInfo, stride),
            std::uint32_t{0x00000280});
    StoreLe(framebuffer_bytes, offsetof(Service::GSP::FrameBufferInfo, format),
            std::uint32_t{0x00000002});
    std::memcpy(&framebuffer, framebuffer_bytes.data(), framebuffer_bytes.size());
    passed &= Expect(framebuffer.address_left == 0x18000000U &&
                         framebuffer.stride == 0x00000280U &&
                         framebuffer.GetPixelFormat() == 2U,
                     "GSP framebuffer LE shared-memory decoding");

    Service::HID::PadState pad{};
    pad.a.Assign(1);
    pad.circle_down.Assign(1);
    std::array<std::uint8_t, sizeof(pad)> pad_bytes{};
    std::memcpy(pad_bytes.data(), &pad, pad_bytes.size());
    passed &= Expect(pad_bytes ==
                         std::array<std::uint8_t, 4>{0x01, 0x00, 0x00, 0x80},
                     "HID pad state LE shared-memory encoding");
    Service::HID::PadState decoded_pad{};
    std::memcpy(&decoded_pad, pad_bytes.data(), pad_bytes.size());
    passed &= Expect(decoded_pad.a.Value() == 1 &&
                         decoded_pad.circle_down.Value() == 1,
                     "HID pad state LE shared-memory decoding");

    if (passed) {
        std::cout << "Azahar portability checks: PASS\n";
        return 0;
    }
    return 1;
}
