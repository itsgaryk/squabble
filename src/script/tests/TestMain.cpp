#include "Test.h"

#include <exception>

namespace script_test {
namespace {
int gFailures = 0;
bool gSkipped = false;
}  // namespace

std::vector<TestCase>& Registry() {
    static std::vector<TestCase> registry;
    return registry;
}

void Fail(const char* file, int line, const std::string& message) {
    std::printf("    FAILED %s:%d: %s\n", file, line, message.c_str());
    ++gFailures;
}

void Skip(const std::string& reason) {
    std::printf("    skipped: %s\n", reason.c_str());
    gSkipped = true;
}

}  // namespace script_test

int main() {
    using namespace script_test;
    int failedTests = 0;
    for (const TestCase& test : Registry()) {
        std::printf("[ RUN  ] %s\n", test.name);
        const int before = gFailures;
        gSkipped = false;
        try {
            test.body();
        } catch (const std::exception& e) {
            Fail(__FILE__, __LINE__, std::string("exception: ") + e.what());
        }
        const bool ok = gFailures == before;
        if (!ok) ++failedTests;
        std::printf("[ %s ] %s\n", !ok ? "FAIL" : (gSkipped ? "SKIP" : " OK "), test.name);
    }
    std::printf("%zu tests, %d failed\n", Registry().size(), failedTests);
    return failedTests == 0 ? 0 : 1;
}
