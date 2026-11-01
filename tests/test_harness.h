#pragma once

#include <cstddef>
#include <cstdint>
#include <iosfwd>
#include <string>

namespace azahar360::tests {

struct TestSuiteResult {
    std::size_t checks = 0;
    std::size_t failures = 0;
    std::uint64_t frame_hash = 0;

    bool passed() const noexcept { return failures == 0; }
};

TestSuiteResult RunPortableTests(std::ostream& output);
TestSuiteResult RunIntegrationTests(const std::string& runtime_root,
                                    std::ostream& output);

} // namespace azahar360::tests
