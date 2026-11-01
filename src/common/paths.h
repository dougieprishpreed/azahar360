#pragma once

#include <map>
#include <string>

namespace azahar360 {

std::string NormalizePath(const std::string& path);
std::string JoinPath(const std::string& base, const std::string& child);

class DevicePathResolver {
public:
    explicit DevicePathResolver(std::map<std::string, std::string> devices);

    bool Resolve(const std::string& device, const std::string& relative,
                 std::string& result) const;
    bool ResolveConfigured(const std::string& path, std::string& result) const;

private:
    std::map<std::string, std::string> devices_;
};

} // namespace azahar360
