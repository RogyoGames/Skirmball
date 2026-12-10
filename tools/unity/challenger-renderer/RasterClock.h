#pragma once

#include <chrono>
#include <windows.h>
#include "ChallengerRasterSample.h"

namespace RasterClock {
using Clock = std::chrono::steady_clock;
using Time = Clock::time_point;

inline float Milliseconds(Time from, Time to) {
    return std::chrono::duration<float, std::milli>(to - from).count();
}

struct ThreadUsage {
    unsigned long long time = 0;
    unsigned long long cycles = 0;
};

inline ThreadUsage CurrentThreadUsage() {
    FILETIME creation{}, exit{}, kernel{}, user{};
    ULARGE_INTEGER kernelTime{}, userTime{};
    ThreadUsage usage;
    if (GetThreadTimes(GetCurrentThread(), &creation, &exit, &kernel, &user)) {
        kernelTime.HighPart = kernel.dwHighDateTime;
        kernelTime.LowPart = kernel.dwLowDateTime;
        userTime.HighPart = user.dwHighDateTime;
        userTime.LowPart = user.dwLowDateTime;
        usage.time = kernelTime.QuadPart + userTime.QuadPart;
    }
    QueryThreadCycleTime(GetCurrentThread(), &usage.cycles);
    return usage;
}
}
