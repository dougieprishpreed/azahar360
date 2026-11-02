#include "app/runtime_config.h"

#include "common/ini.h"

#include <cerrno>
#include <cstdlib>
#include <limits>

namespace azahar360 {
namespace {

bool ParseUnsigned(const std::string& value, std::uint64_t& result) {
    if (value.empty() || value.front() == '-') {
        return false;
    }
    errno = 0;
    char* end = nullptr;
    const unsigned long long parsed =
        std::strtoull(value.c_str(), &end, 10);
    if (errno == ERANGE || end == value.c_str() || *end != '\0') {
        return false;
    }
    result = static_cast<std::uint64_t>(parsed);
    return true;
}

} // namespace

bool LoadRuntimeConfig(const std::string& path, RuntimeConfig& config,
                       std::string& error) {
    IniFile ini;
    if (!ini.LoadFile(path, error)) {
        return false;
    }
    if (const auto value = ini.Get("", "content"); value) {
        config.content = *value;
    }
    if (const auto value = ini.Get("", "user_dir"); value) {
        config.user_directory = *value;
    }
    if (const auto value = ini.Get("", "input_script"); value) {
        config.input_script = *value;
    }
    for (const auto& item :
         {std::pair<const char*, std::uint64_t*>(
              "max_frames", &config.max_frames),
          std::pair<const char*, std::uint64_t*>(
              "hash_interval", &config.hash_interval),
          std::pair<const char*, std::uint64_t*>(
              "log_interval_frames", &config.log_interval_frames)}) {
        if (const auto value = ini.Get("", item.first); value &&
            !ParseUnsigned(*value, *item.second)) {
            error = std::string("invalid unsigned config value: ") + item.first;
            return false;
        }
    }
    if (const auto value = ini.Get("", "software_threads"); value) {
        std::uint64_t threads = 0;
        if (!ParseUnsigned(*value, threads) || threads < 1U || threads > 32U) {
            error = "software_threads must be from 1 through 32";
            return false;
        }
        config.software_threads = static_cast<unsigned>(threads);
    }
    if (config.content.empty()) {
        error = "config requires content=...";
        return false;
    }
    if (config.user_directory.empty()) {
        error = "config user_dir must not be empty";
        return false;
    }
    error.clear();
    return true;
}

} // namespace azahar360
