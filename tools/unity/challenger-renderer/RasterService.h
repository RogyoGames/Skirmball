#pragma once
#ifdef _WIN32
#include <chrono>
#include <windows.h>

// The presentation thread owns this policy. The drawing worker only receives the resulting scheduler priority.
class RasterService final {
public:
    void SetVisible(HANDLE worker, bool visible) {
        visible_ = visible;
        Apply(worker, false);
    }

    bool IsOverdue(float display, float newest, bool queued) const {
        if (!enabled_ || !visible_ || !queued || newest < 0.f) return false;
        // A visible rig may borrow priority after missing two authored exposures. Release it once
        // the completed image is within half an exposure of the displayed match clock.
        const float allowedDelay = priority_ == THREAD_PRIORITY_ABOVE_NORMAL ? 1.f/240.f : 1.f/60.f;
        return newest < display - allowedDelay;
    }

    void Apply(HANDLE worker, bool overdue) {
        int wanted = THREAD_PRIORITY_BELOW_NORMAL;
        if (visible_) wanted = overdue ? THREAD_PRIORITY_ABOVE_NORMAL : THREAD_PRIORITY_NORMAL;
        if (wanted == priority_ || !SetThreadPriority(worker, wanted)) return;
        const auto now = Clock::now();
        if (wanted == THREAD_PRIORITY_ABOVE_NORMAL) {
            began_ = now;
            ++episodes_;
        } else if (priority_ == THREAD_PRIORITY_ABOVE_NORMAL) {
            duration_ += now - began_;
        }
        priority_ = wanted;
    }

    void Stats(int& episodes, float& milliseconds) const {
        const auto running = priority_ == THREAD_PRIORITY_ABOVE_NORMAL ? Clock::now() - began_ : Clock::duration{};
        milliseconds = std::chrono::duration<float,std::milli>(duration_ + running).count();
        episodes = episodes_;
    }

private:
    static bool UseDeadlines() {
        wchar_t value[2]{};
        return GetEnvironmentVariableW(L"SKIRMBALL_RASTER_DEADLINES", value, 2) != 1 || value[0] != L'0';
    }

    using Clock = std::chrono::steady_clock;
    const bool enabled_ = UseDeadlines();
    bool visible_ = false;
    int priority_ = THREAD_PRIORITY_NORMAL;
    int episodes_ = 0;
    Clock::time_point began_{};
    Clock::duration duration_{};
};
#endif
