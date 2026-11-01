#include "test_harness.h"

#include <iostream>

int main() {
    const auto result = azahar360::tests::RunPortableTests(std::cerr);
    if (!result.passed()) {
        return 1;
    }
    std::cout << "portable checks: " << result.checks << " passed\n";
    return 0;
}
