#include "platform/host/host_platform.h"

#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <limits>
#include <stdexcept>
#include <utility>
#include <vector>

namespace azahar360::platform {
namespace {

std::uint64_t HashBytes(const std::uint8_t* bytes, std::size_t size) {
    std::uint64_t hash = 1469598103934665603ULL;
    for (std::size_t index = 0; index < size; ++index) {
        hash ^= bytes[index];
        hash *= 1099511628211ULL;
    }
    return hash;
}

void WriteLe16(std::ofstream& output, std::uint16_t value) {
    const char bytes[2] = {
        static_cast<char>(value & 0xFFU),
        static_cast<char>((value >> 8U) & 0xFFU),
    };
    output.write(bytes, sizeof(bytes));
}

void WriteLe32(std::ofstream& output, std::uint32_t value) {
    const char bytes[4] = {
        static_cast<char>(value & 0xFFU),
        static_cast<char>((value >> 8U) & 0xFFU),
        static_cast<char>((value >> 16U) & 0xFFU),
        static_cast<char>((value >> 24U) & 0xFFU),
    };
    output.write(bytes, sizeof(bytes));
}

} // namespace

HostPlatform::HostPlatform(HostPlatformOptions options)
    : options_(std::move(options)), pad_(options_.initial_pad) {
    std::filesystem::create_directories(options_.root_directory);
    std::filesystem::create_directories(
        std::filesystem::path(options_.root_directory) / "logs");
    log_file_.open(std::filesystem::path(options_.root_directory) / "logs" /
                       "azahar360.log",
                   std::ios::out | std::ios::app);

    wav_path_ = (std::filesystem::path(options_.root_directory) / "audio" /
                 "output.wav").string();
}

HostPlatform::~HostPlatform() {
    if (wav_open_ && wav_file_) {
        const auto data_end = wav_file_.tellp();
        const auto data_bytes = static_cast<std::uint64_t>(data_end) - 44U;
        if (data_bytes <= std::numeric_limits<std::uint32_t>::max() - 36U) {
            const auto riff_size = static_cast<std::uint32_t>(36U + data_bytes);
            const auto data_size = static_cast<std::uint32_t>(data_bytes);
            wav_file_.seekp(4);
            WriteLe32(wav_file_, riff_size);
            wav_file_.seekp(40);
            WriteLe32(wav_file_, data_size);
        }
        wav_file_.flush();
    }
}

std::uint64_t HostPlatform::MonotonicMilliseconds() noexcept {
    return static_cast<std::uint64_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now().time_since_epoch())
            .count());
}

bool HostPlatform::ReadFile(const std::string& path,
                            std::vector<std::uint8_t>& bytes) const {
    std::ifstream input(path, std::ios::binary);
    if (!input) {
        return false;
    }
    bytes.assign(std::istreambuf_iterator<char>(input),
                 std::istreambuf_iterator<char>());
    return true;
}

bool HostPlatform::WriteFile(const std::string& path,
                             const std::vector<std::uint8_t>& bytes) {
    const auto parent = std::filesystem::path(path).parent_path();
    if (!parent.empty()) {
        std::filesystem::create_directories(parent);
    }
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

void HostPlatform::Log(const std::string& message) {
    std::lock_guard<std::mutex> lock(log_mutex_);
    if (log_file_) {
        log_file_ << MonotonicMilliseconds() << " " << message << '\n';
        log_file_.flush();
    }
}

void HostPlatform::ConfigureAv(double sample_rate, double fps) {
    (void)fps;
    if (!std::isfinite(sample_rate) || sample_rate < 1.0 ||
        sample_rate >
            static_cast<double>(std::numeric_limits<std::uint32_t>::max() / 4U) ||
        std::floor(sample_rate) != sample_rate) {
        throw std::invalid_argument(
            "invalid or unrepresentable WAV sample rate");
    }
    const auto configured_rate =
        static_cast<std::uint32_t>(std::lround(sample_rate));
    if (!options_.write_wav) {
        sample_rate_ = configured_rate;
        return;
    }
    if (wav_open_ && audio_frame_count_ != 0 &&
        sample_rate_ != configured_rate) {
        throw std::runtime_error(
            "WAV sample rate change rejected after PCM frames were written");
    }
    sample_rate_ = configured_rate;
    if (!wav_open_) {
        OpenWav();
    } else if (wav_file_) {
        const auto end = wav_file_.tellp();
        wav_file_.seekp(24);
        WriteLe32(wav_file_, sample_rate_);
        wav_file_.seekp(28);
        WriteLe32(wav_file_, sample_rate_ * 2U * 2U);
        wav_file_.seekp(end);
    }
}

std::size_t HostPlatform::WriteAudio(const std::int16_t* samples,
                                     std::size_t frames) {
    if (samples == nullptr) {
        return 0;
    }
    const std::size_t maximum =
        std::numeric_limits<std::size_t>::max() / (static_cast<std::size_t>(2) *
                                                   sizeof(std::int16_t));
    if (frames > maximum) {
        return 0;
    }
    if (wav_open_ && wav_file_) {
        std::vector<char> pcm(frames * 4U);
        for (std::size_t frame = 0; frame < frames; ++frame) {
            const auto left = static_cast<std::uint16_t>(samples[frame * 2U]);
            const auto right =
                static_cast<std::uint16_t>(samples[frame * 2U + 1U]);
            pcm[frame * 4U] = static_cast<char>(left & 0xFFU);
            pcm[frame * 4U + 1U] = static_cast<char>((left >> 8U) & 0xFFU);
            pcm[frame * 4U + 2U] = static_cast<char>(right & 0xFFU);
            pcm[frame * 4U + 3U] = static_cast<char>((right >> 8U) & 0xFFU);
        }
        wav_file_.write(pcm.data(), static_cast<std::streamsize>(pcm.size()));
        if (!wav_file_) {
            return 0;
        }
    }
    audio_frame_count_ += frames;
    return frames;
}

void HostPlatform::PresentFrame(const std::uint8_t* rgba, std::uint32_t width,
                                std::uint32_t height) {
    if (rgba == nullptr || width == 0 || height == 0 ||
        width > std::numeric_limits<std::size_t>::max() / 4U ||
        height > std::numeric_limits<std::size_t>::max() /
                     (static_cast<std::size_t>(width) * 4U)) {
        ++dropped_frame_count_;
        Log("frame dropped: invalid presentation arguments");
        return;
    }
    const auto size = static_cast<std::size_t>(width) * height * 4U;
    last_frame_hash_ = HashBytes(rgba, size);
    ++frame_count_;
    if (options_.write_ppm) {
        const auto path = std::filesystem::path(options_.root_directory) /
                          "frames" / ("frame-" + std::to_string(frame_count_) + ".ppm");
        WritePpm(path.string(), rgba, width, height);
    }
}

PadState HostPlatform::ReadPad() {
    ++pad_poll_count_;
    return pad_;
}

void HostPlatform::SetPad(const PadState& pad) {
    pad_ = pad;
}

void HostPlatform::WritePpm(const std::string& path, const std::uint8_t* rgba,
                            std::uint32_t width, std::uint32_t height) {
    std::filesystem::create_directories(std::filesystem::path(path).parent_path());
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    if (!output) {
        return;
    }
    output << "P6\n" << width << " " << height << "\n255\n";
    for (std::size_t index = 0;
         index < static_cast<std::size_t>(width) * height * 4U; index += 4U) {
        output.write(reinterpret_cast<const char*>(rgba + index), 3);
    }
}

void HostPlatform::WriteWavHeader() {
    wav_file_.write("RIFF", 4);
    WriteLe32(wav_file_, 36);
    wav_file_.write("WAVEfmt ", 8);
    WriteLe32(wav_file_, 16);
    WriteLe16(wav_file_, 1);
    WriteLe16(wav_file_, 2);
    WriteLe32(wav_file_, sample_rate_);
    WriteLe32(wav_file_, sample_rate_ * 2U * 2U);
    WriteLe16(wav_file_, 4);
    WriteLe16(wav_file_, 16);
    wav_file_.write("data", 4);
    WriteLe32(wav_file_, 0);
}

void HostPlatform::OpenWav() {
    std::filesystem::create_directories(
        std::filesystem::path(wav_path_).parent_path());
    wav_file_.open(wav_path_, std::ios::binary | std::ios::trunc);
    if (wav_file_) {
        wav_open_ = true;
        WriteWavHeader();
    }
}

} // namespace azahar360::platform
