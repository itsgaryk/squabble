#include "engine/Debug.h"

#include <cstdio>
#include <mutex>

namespace XBJam {
namespace {
std::mutex g_debugMutex;
AssertHandler g_assertHandler;
std::string g_channel = "XBJam";
bool g_logEnabled = true;

void DefaultAssert(const SAssertInfo& info) {
    std::fprintf(stderr, "ASSERT %s (%s:%d %s): %s\n", info.expression, info.file, info.line,
                 info.function ? info.function : "?", info.message ? info.message : "");
}
} // namespace

void SetAssertHandler(AssertHandler handler) {
    std::lock_guard lock(g_debugMutex);
    g_assertHandler = std::move(handler);
}

void ResetAssertHandler() { SetAssertHandler({}); }

void Assert(const char* expression, const char* file, int line, const char* function,
            const char* message) {
    SAssertInfo info{expression, file, line, function, message};
    AssertHandler handler;
    {
        std::lock_guard lock(g_debugMutex);
        handler = g_assertHandler;
    }
    if (handler) handler(info);
    else DefaultAssert(info);
}

void Debug_SetChannel(const char* channel) {
    std::lock_guard lock(g_debugMutex);
    g_channel = channel ? channel : "";
}

void Debug_Printf(const char* format, ...) {
    std::lock_guard lock(g_debugMutex);
    if (!g_logEnabled) return;
    char buffer[1024];
    va_list args;
    va_start(args, format);
    std::vsnprintf(buffer, sizeof buffer, format, args);
    va_end(args);
    std::fprintf(stderr, "[%s] %s\n", g_channel.c_str(), buffer);
}

void Debug_SetEnabled(bool enabled) {
    std::lock_guard lock(g_debugMutex);
    g_logEnabled = enabled;
}

} // namespace XBJam
