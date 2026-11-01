#include "common/paths.h"

#include <algorithm>
#include <cctype>
#include <vector>

namespace azahar360 {
namespace {

std::string Lower(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char ch) {
        return static_cast<char>(std::tolower(ch));
    });
    return value;
}

bool IsDrivePrefix(const std::string& component) {
    if (component.empty() || component.back() != ':' || component.size() < 2) {
        return false;
    }
    return std::all_of(component.begin(), component.end() - 1, [](unsigned char ch) {
        return std::isalnum(ch) != 0 || ch == '_' || ch == '-';
    });
}

} // namespace

std::string NormalizePath(const std::string& path) {
    std::string replaced = path;
    std::replace(replaced.begin(), replaced.end(), '\\', '/');

    const bool rooted = !replaced.empty() && replaced.front() == '/';
    std::vector<std::string> components;
    std::string current;
    for (const char ch : replaced) {
        if (ch == '/') {
            if (!current.empty()) {
                components.push_back(current);
                current.clear();
            }
        } else {
            current.push_back(ch);
        }
    }
    if (!current.empty()) {
        components.push_back(current);
    }

    std::string prefix;
    std::size_t first_component = 0;
    if (!components.empty() && IsDrivePrefix(components.front())) {
        prefix = Lower(components.front()) + "/";
        first_component = 1;
    } else if (rooted) {
        prefix = "/";
    }

    std::vector<std::string> normalized;
    for (std::size_t index = first_component; index < components.size(); ++index) {
        const auto& component = components[index];
        if (component == ".") {
            continue;
        }
        if (component == "..") {
            if (!normalized.empty()) {
                normalized.pop_back();
            }
            continue;
        }
        normalized.push_back(component);
    }

    std::string result = prefix;
    for (std::size_t index = 0; index < normalized.size(); ++index) {
        if (index != 0) {
            result.push_back('/');
        }
        result += normalized[index];
    }
    if (result.empty()) {
        return ".";
    }
    return result;
}

std::string JoinPath(const std::string& base, const std::string& child) {
    if (base.empty()) {
        return NormalizePath(child);
    }
    if (child.empty()) {
        return NormalizePath(base);
    }
    const char last = base.back();
    return NormalizePath(base + (last == '/' || last == '\\' ? "" : "/") + child);
}

DevicePathResolver::DevicePathResolver(std::map<std::string, std::string> devices) {
    for (auto& item : devices) {
        devices_.emplace(Lower(item.first), item.second);
    }
}

bool DevicePathResolver::Resolve(const std::string& device,
                                 const std::string& relative,
                                 std::string& result) const {
    const auto found = devices_.find(Lower(device));
    if (found == devices_.end()) {
        return false;
    }
    result = JoinPath(found->second, relative);
    return true;
}

bool DevicePathResolver::ResolveConfigured(const std::string& path,
                                           std::string& result) const {
    std::string normalized = path;
    std::replace(normalized.begin(), normalized.end(), '\\', '/');
    const auto colon = normalized.find(':');
    const auto slash = normalized.find('/');
    if (colon == std::string::npos || (slash != std::string::npos && slash < colon)) {
        result = NormalizePath(path);
        return true;
    }
    const auto device = normalized.substr(0, colon);
    auto relative = normalized.substr(colon + 1);
    while (!relative.empty() && relative.front() == '/') {
        relative.erase(relative.begin());
    }
    return Resolve(device, relative, result);
}

} // namespace azahar360
