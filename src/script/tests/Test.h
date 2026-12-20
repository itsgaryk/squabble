// Minimal test registry (the project has no test framework yet).
#pragma once

#include <cstdio>
#include <functional>
#include <string>
#include <vector>

namespace script_test {

struct TestCase {
    const char* name;
    std::function<void()> body;
};

std::vector<TestCase>& Registry();
void Fail(const char* file, int line, const std::string& message);
void Skip(const std::string& reason);

struct Registrar {
    Registrar(const char* name, std::function<void()> body) { Registry().push_back({name, std::move(body)}); }
};

}  // namespace script_test

#define SCRIPT_TEST_CAT2(a, b) a##b
#define SCRIPT_TEST_CAT(a, b) SCRIPT_TEST_CAT2(a, b)
#define TEST_CASE(name)                                                                        \
    static void SCRIPT_TEST_CAT(TestBody_, __LINE__)();                                        \
    static script_test::Registrar SCRIPT_TEST_CAT(TestReg_, __LINE__)(name, &SCRIPT_TEST_CAT(TestBody_, __LINE__)); \
    static void SCRIPT_TEST_CAT(TestBody_, __LINE__)()

#define CHECK(cond)                                                                            \
    do {                                                                                       \
        if (!(cond)) script_test::Fail(__FILE__, __LINE__, "CHECK(" #cond ")");                \
    } while (0)

#define CHECK_EQ(a, b)                                                                         \
    do {                                                                                       \
        const auto& va_ = (a);                                                                 \
        const auto& vb_ = (b);                                                                 \
        if (!(va_ == vb_)) script_test::Fail(__FILE__, __LINE__, "CHECK_EQ(" #a ", " #b ")"); \
    } while (0)

#define CHECK_NEAR(a, b, eps)                                                                  \
    do {                                                                                       \
        const double d_ = static_cast<double>(a) - static_cast<double>(b);                     \
        if (d_ > (eps) || d_ < -(eps))                                                         \
            script_test::Fail(__FILE__, __LINE__, "CHECK_NEAR(" #a ", " #b ") = " + std::to_string(static_cast<double>(a))); \
    } while (0)
