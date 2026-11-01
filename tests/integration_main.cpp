#include "test_harness.h"

#include <iostream>
#include <string>

int main(int argc, char** argv) {
    const std::string root =
        argc > 1 ? argv[1] : "azahar360-integration-runtime";
    const auto result =
        azahar360::tests::RunIntegrationTests(root, std::cerr);
    if (!result.passed()) {
        return 1;
    }
    std::cout << "integration checks: " << result.checks
              << " passed; frame_hash=" << result.frame_hash << '\n';
    return 0;
}
