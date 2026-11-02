#pragma once

#include <cstdint>
#include <string>

namespace azahar360 {

struct RuntimeConfig {
    std::string content;
    std::string user_directory = "game:/azahar360-user";
    std::string input_script;
    std::uint64_t max_frames = 0;
    std::uint64_t hash_interval = 60;
    std::uint64_t log_interval_frames = 300;
    unsigned software_threads = 2;
};

bool LoadRuntimeConfig(const std::string& path, RuntimeConfig& config,
                       std::string& error);

} // namespace azahar360
