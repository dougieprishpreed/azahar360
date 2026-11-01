#pragma once

#include <optional>
#include <string>
#include <unordered_map>

namespace azahar360 {

class IniFile {
public:
    bool Parse(const std::string& text, std::string& error);
    bool LoadFile(const std::string& path, std::string& error);

    std::optional<std::string> Get(const std::string& section,
                                   const std::string& key) const;
    void Set(const std::string& section, const std::string& key, const std::string& value);
    const std::unordered_map<std::string,
        std::unordered_map<std::string, std::string>>& sections() const noexcept {
        return sections_;
    }

private:
    std::unordered_map<std::string,
        std::unordered_map<std::string, std::string>> sections_;
};

} // namespace azahar360
