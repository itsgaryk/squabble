#pragma once
// Tiny dependency-free test harness shared by the unit-test executables.
//
//   #include "support/Check.h"
//   TEST(JsonRoundTrip) { CHECK(1 + 1 == 2); CHECK_EQ(a, b); }
//   int main() { return test::RunAll(); }
//
// Tests that need imported game data must skip (return early) when
// SQUABBLE_ASSETS / QUARREL_PACKAGE are unset: this repository has no game data.
#include <cstdio>
#include <cstdlib>
#include <sstream>
#include <string>
#include <vector>

namespace test {

struct Case {
    const char* name;
    void (*fn)();
};

inline std::vector<Case>& Cases() {
    static std::vector<Case> cases;
    return cases;
}

inline int& Failures() {
    static int failures = 0;
    return failures;
}

struct Registrar {
    Registrar(const char* name, void (*fn)()) { Cases().push_back({name, fn}); }
};

inline void Fail(const char* file, int line, const std::string& what) {
    std::fprintf(stderr, "%s:%d: FAILED: %s\n", file, line, what.c_str());
    ++Failures();
}

template <typename T>
std::string Show(const T& v) {
    std::ostringstream s;
    if constexpr (requires { s << v; }) s << v;
    else s << "?";
    return s.str();
}

// Runs every TEST (optionally only those whose name contains argv[1]).
inline int RunAll(int argc = 0, char** argv = nullptr) {
    int run = 0;
    for (const Case& c : Cases()) {
        if (argc > 1 && std::string(c.name).find(argv[1]) == std::string::npos) continue;
        int before = Failures();
        c.fn();
        ++run;
        std::printf("%s %s\n", Failures() == before ? "ok  " : "FAIL", c.name);
    }
    std::printf("%d tests, %d failed checks\n", run, Failures());
    return Failures() == 0 ? 0 : 1;
}

}  // namespace test

#define TEST(name)                                                   \
    static void name();                                              \
    static const ::test::Registrar name##_registrar(#name, &name);   \
    static void name()

#define CHECK(cond)                                                  \
    do {                                                             \
        if (!(cond)) ::test::Fail(__FILE__, __LINE__, #cond);        \
    } while (0)

#define CHECK_EQ(a, b)                                                                     \
    do {                                                                                   \
        const auto& check_a_ = (a);                                                        \
        const auto& check_b_ = (b);                                                        \
        if (!(check_a_ == check_b_))                                                       \
            ::test::Fail(__FILE__, __LINE__,                                               \
                         std::string(#a " == " #b " (") + ::test::Show(check_a_) + " vs " + \
                             ::test::Show(check_b_) + ")");                                \
    } while (0)
