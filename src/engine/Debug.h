#pragma once
// XBJam debug output and assertions (..\Source\Misc\Debug.cpp).
//
// The original logs through a two-step call: a channel name first, then a
// printf-style message:
//     0x821ff740 Debug_SetChannel("CEntityManager");
//     0x821ff9f0 Debug_Printf("RemoveAll2D");
// and asserts through
//     0x821ff7b0 XBJam_Assert(expr, file, line, function, message)
// Retail builds keep the assert calls, so expressions, source files, line
// numbers and member names survive in the binary; they are the main source of
// names in docs/engine-architecture.md (quarrel-game).
#include <cstdarg>
#include <functional>
#include <string>

namespace XBJam {

struct SAssertInfo {
    const char* expression;
    const char* file;
    int line;
    const char* function;
    const char* message;
};

// Called for every failed assertion. The default handler logs and continues,
// as the retail game does. Tests install their own handler to count failures.
using AssertHandler = std::function<void(const SAssertInfo&)>;
void SetAssertHandler(AssertHandler handler);
void ResetAssertHandler();

// 0x821ff7b0
void Assert(const char* expression, const char* file, int line, const char* function,
            const char* message);

// 0x821ff740
void Debug_SetChannel(const char* channel);
// 0x821ff9f0
void Debug_Printf(const char* format, ...);

// Turns logging on or off (off by default in tests).
void Debug_SetEnabled(bool enabled);

} // namespace XBJam

#define XBJAM_ASSERT(expr, func, msg)                                              \
    do {                                                                           \
        if (!(expr)) ::XBJam::Assert(#expr, __FILE__, __LINE__, func, msg);        \
    } while (0)
