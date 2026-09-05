#pragma once

#include <cstdlib>
#include <iostream>
#include <string_view>

inline int test_failures = 0;

#define CHECK(...) do { \
    if (!(__VA_ARGS__)) { \
        std::cerr << __FILE__ << ':' << __LINE__ << ": CHECK failed: " #__VA_ARGS__ "\n"; \
        ++test_failures; \
    } \
} while (false)

inline int FinishTests(std::string_view name) {
    if (test_failures == 0) {
        std::cout << name << ": PASS\n";
        return EXIT_SUCCESS;
    }
    std::cerr << name << ": " << test_failures << " failure(s)\n";
    return EXIT_FAILURE;
}
