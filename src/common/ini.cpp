#include "common/ini.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>

namespace azahar360 {
namespace {

std::string Trim(std::string value) {
    const auto not_space = [](unsigned char ch) { return std::isspace(ch) == 0; };
    value.erase(value.begin(), std::find_if(value.begin(), value.end(), not_space));
    value.erase(std::find_if(value.rbegin(), value.rend(), not_space).base(), value.end());
    return value;
}

} // namespace

bool IniFile::Parse(const std::string& text, std::string& error) {
    sections_.clear();
    sections_.emplace("", std::unordered_map<std::string, std::string>{});
    std::string section;
    std::istringstream input(text);
    std::string line;
    std::size_t line_number = 0;

    while (std::getline(input, line)) {
        ++line_number;
        line = Trim(line);
        if (line.empty() || line[0] == '#' || line[0] == ';') {
            continue;
        }

        if (line.front() == '[') {
            if (line.back() != ']') {
                error = "line " + std::to_string(line_number) + ": unterminated section";
                return false;
            }
            section = Trim(line.substr(1, line.size() - 2));
            if (section.empty()) {
                error = "line " + std::to_string(line_number) + ": empty section";
                return false;
            }
            sections_[section];
            continue;
        }

        const auto equal = line.find('=');
        if (equal == std::string::npos) {
            error = "line " + std::to_string(line_number) + ": expected key=value";
            return false;
        }
        const auto key = Trim(line.substr(0, equal));
        if (key.empty()) {
            error = "line " + std::to_string(line_number) + ": empty key";
            return false;
        }
        sections_[section][key] = Trim(line.substr(equal + 1));
    }

    error.clear();
    return true;
}

bool IniFile::LoadFile(const std::string& path, std::string& error) {
    std::ifstream input(path, std::ios::binary);
    if (!input) {
        error = "cannot open " + path;
        return false;
    }
    std::ostringstream text;
    text << input.rdbuf();
    return Parse(text.str(), error);
}

std::optional<std::string> IniFile::Get(const std::string& section,
                                        const std::string& key) const {
    const auto section_iter = sections_.find(section);
    if (section_iter == sections_.end()) {
        return std::nullopt;
    }
    const auto value = section_iter->second.find(key);
    if (value == section_iter->second.end()) {
        return std::nullopt;
    }
    return value->second;
}

void IniFile::Set(const std::string& section, const std::string& key,
                  const std::string& value) {
    sections_[section][key] = value;
}

} // namespace azahar360
