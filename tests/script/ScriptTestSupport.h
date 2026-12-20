// Additions to support/Check.h used by the script tests.
#pragma once

#include "support/Check.h"

#include <cstdio>
#include <string>

#define CHECK_NEAR(a, b, eps)                                                                         \
    do {                                                                                              \
        const double check_d_ = static_cast<double>(a) - static_cast<double>(b);                      \
        if (check_d_ > (eps) || check_d_ < -(eps))                                                    \
            ::test::Fail(__FILE__, __LINE__, std::string(#a " ~= " #b " (") +                         \
                                                 std::to_string(static_cast<double>(a)) + ")");       \
    } while (0)

// Tests that need the original scripts return early through this.
inline void Skip(const std::string& reason) { std::printf("  skipped: %s\n", reason.c_str()); }
