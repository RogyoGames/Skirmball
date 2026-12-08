#include "Drawing.h"
#ifdef _WIN32
#include <windows.h>
#endif
#include "quickjs.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <condition_variable>
#include <cstring>
#include <deque>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <thread>

namespace {
constexpr int InputCount = 32;
constexpr int OutputCount = 9;
using GaitPoses = std::array<float,193>;
using Input = std::array<float, InputCount>;
using Sockets = std::array<float, OutputCount>;

struct Pose {
    explicit Pose(size_t bytes = 0) : pixels(bytes) {}
    std::vector<uint8_t> pixels;
    Sockets sockets{};
    int holding = 0;
};

class Avatar final {
public:
    Avatar(const char* code, int size, float density) : drawing(size, density), working_(size_t(size) * size * 4),
        published_(working_.pixels.size()), readable_(working_.pixels.size()) {
        runtime_ = JS_NewRuntime();
        if (!runtime_) throw std::runtime_error("Cannot initialize the drawing engine");
        JS_SetMaxStackSize(runtime_, 2 * 1024 * 1024);
        context_ = JS_NewContext(runtime_);
        if (!context_) throw std::runtime_error("Cannot initialize the drawing context");
        JS_SetContextOpaque(context_, this);
        auto global = JS_GetGlobalObject(context_);
        JS_SetPropertyStr(context_, global, "drawingState", JS_NewArrayBuffer(context_,
            reinterpret_cast<uint8_t*>(values_.data()), values_.size() * sizeof(float), nullptr, nullptr, false));
        JS_SetPropertyStr(context_, global, "gaitPoses", JS_NewArrayBuffer(context_,
            reinterpret_cast<uint8_t*>(poses_.data()), poses_.size() * sizeof(float), nullptr, nullptr, false));
        JS_SetPropertyStr(context_, global, "beginInk", JS_NewCFunction(context_, Begin, "beginInk", 2));
        JS_SetPropertyStr(context_, global, "putInk", JS_NewCFunction(context_, Path, "putInk", 10));
        JS_SetPropertyStr(context_, global, "paintAffine", JS_NewCFunction(context_, Affine, "paintAffine", 13));
        JS_SetPropertyStr(context_, global, "putFoldedContour", JS_NewCFunction(context_, FoldedContour, "putFoldedContour", 14));
        auto script = JS_Eval(context_, code, strlen(code), "challenger-motion", JS_EVAL_TYPE_GLOBAL);
        if (JS_IsException(script)) {
            auto error = Exception();
            JS_FreeValue(context_, global);
            JS_FreeContext(context_);
            JS_FreeRuntime(runtime_);
            throw std::runtime_error(error);
        }
        JS_FreeValue(context_, script);
        step_ = JS_GetPropertyStr(context_, global, "drawChallenger");
        JS_FreeValue(context_, global);
        worker_ = std::thread([this] { Loop(); });
        SetVisible(false);
    }

    ~Avatar() {
        {
            std::lock_guard lock(mutex_);
            stopped_ = true;
        }
        wake_.notify_one();
        worker_.join();
        JS_UpdateStackTop(runtime_);
        JS_FreeValue(context_, step_);
        JS_FreeContext(context_);
        JS_FreeRuntime(runtime_);
    }

    void SetVisible(bool visible) {
#ifdef _WIN32
        SetThreadPriority(worker_.native_handle(), visible ? THREAD_PRIORITY_NORMAL : THREAD_PRIORITY_BELOW_NORMAL);
#endif
    }

    void Submit(const float* state, bool wait, const float* poses, float fraction) {
        std::unique_lock lock(mutex_);
        const auto ticket = Request(state, poses, fraction);
        wake_.notify_one();
        if (wait) finished_.wait(lock, [&] { return completed_ >= ticket || failed_; });
    }

    const uint8_t* Take(float* sockets) {
        std::lock_guard lock(mutex_);
        return Read(sockets);
    }

    // Presentation may reuse its last image. Never park the Unity thread behind a raster worker.
    int Exchange(const float* state, const float* poses, float fraction, float* sockets, const void** pixels) {
        *pixels = nullptr;
        if (failed_.load(std::memory_order_acquire)) return -1;
        std::unique_lock lock(mutex_, std::try_to_lock);
        if (!lock.owns_lock()) return 0;
        if (state) Request(state, poses, fraction);
        *pixels = Read(sockets);
        lock.unlock();
        if (state) wake_.notify_one();
        return (state ? 2 : 0) | (*pixels ? 1 : 0);
    }

    // Remote inputs are ordered samples of already received history. Keep completed images until playback reaches them.
    void Schedule(const float* states, int count, float display, bool reset) {
        std::lock_guard lock(mutex_);
        if (!timed_ || reset || display < displayTime_) {
            ResetTimeline(true);
        }
        displayTime_ = display;
        while (pending_.size() > 1 && pending_[1][0] <= display) pending_.pop_front();
        for (int i = 0; i < count; ++i) {
            const float* state = states + i * InputCount;
            if (state[0] <= lastScheduled_ || pending_.size() == TimelineCapacity) continue;
            std::copy_n(state, InputCount, pending_.emplace_back().begin());
            lastScheduled_ = state[0];
        }
        wake_.notify_one();
    }

    int TakeScheduled(float display, float* sockets, const void** pixels, float* completedTime, int* holding) {
        *pixels = nullptr;
        *completedTime = -1.f;
        *holding = 0;
        if (failed_.load(std::memory_order_acquire)) return -1;
        std::unique_lock lock(mutex_, std::try_to_lock);
        if (!lock.owns_lock() || !timed_) return 0;
        *completedTime = newestCompleted_;
        bool found = false;
        while (readyCount_ && ready_[firstReady_].sockets[7] <= display) {
            auto& current = ready_[firstReady_];
            std::swap(readable_, current);
            firstReady_ = (firstReady_ + 1) % TimelineCapacity;
            --readyCount_;
            found = true;
        }
        if (!found) return 0;
        std::copy(readable_.sockets.begin(), readable_.sockets.end(), sockets);
        *pixels = readable_.pixels.data();
        *holding = readable_.holding;
        wake_.notify_one();
        return 1;
    }

    std::string Error() {
        std::lock_guard lock(mutex_);
        return error_;
    }

    Drawing drawing;
private:
    void ResetTimeline(bool timed) {
        timed_ = timed;
        ++generation_;
        readyCount_ = firstReady_ = 0;
        pending_.clear();
        lastScheduled_ = newestCompleted_ = -1.f;
        fresh_ = false;
    }

    uint64_t Request(const float* state, const float* poses, float fraction) {
        if (timed_) ResetTimeline(false);
        std::copy_n(state, InputCount, requested_.begin());
        if (poses) std::copy_n(poses, 192, requestedPoses_.begin());
        else requestedPoses_[0] = 0;
        requestedPoses_[192] = fraction;
        return ++submitted_;
    }

    const uint8_t* Read(float* sockets) {
        if (!fresh_) return nullptr;
        std::swap(readable_, published_);
        fresh_ = false;
        std::copy(readable_.sockets.begin(), readable_.sockets.end(), sockets);
        return readable_.pixels.data();
    }

    std::string Exception() {
        auto error = JS_GetException(context_);
        const char* text = JS_ToCString(context_, error);
        std::string message = text ? text : "Unknown character drawing error";
        JS_FreeCString(context_, text);
        JS_FreeValue(context_, error);
        return message;
    }

    static JSValue Begin(JSContext* ctx, JSValueConst, int, JSValueConst* args) {
        double yaw = 0, collapse = 0;
        JS_ToFloat64(ctx, &yaw, args[0]);
        JS_ToFloat64(ctx, &collapse, args[1]);
        static_cast<Avatar*>(JS_GetContextOpaque(ctx))->drawing.Begin(static_cast<float>(yaw), static_cast<float>(collapse));
        return JS_UNDEFINED;
    }

    static JSValue Path(JSContext* ctx, JSValueConst, int, JSValueConst* args) {
        const char* path = JS_ToCString(ctx, args[0]);
        uint32_t fill = 0, stroke = 0;
        JS_ToUint32(ctx, &fill, args[1]);
        JS_ToUint32(ctx, &stroke, args[2]);
        double values[6]{};
        for (int i = 0; i < 6; i++) JS_ToFloat64(ctx, &values[i], args[3+i]);
        bool ok = path && static_cast<Avatar*>(JS_GetContextOpaque(ctx))->drawing.Path(path, fill, stroke,
            float(values[0]), float(values[1]), float(values[2]), float(values[3]), float(values[4]), float(values[5]), JS_ToBool(ctx, args[9]) != 0);
        JS_FreeCString(ctx, path);
        if (!ok) return JS_ThrowInternalError(ctx, "Invalid contour in the Challenger drawing");
        return JS_UNDEFINED;
    }

    static JSValue FoldedContour(JSContext* ctx, JSValueConst, int argc, JSValueConst* args) {
        if (argc != 14) return JS_ThrowTypeError(ctx, "Invalid contour placement");
        size_t bytes = 0;
        auto* raw = JS_GetArrayBuffer(ctx, &bytes, args[0]);
        size_t count = bytes / sizeof(double);
        if (!raw || bytes % sizeof(double) || count < 8 || (count - 2) % 6)
            return JS_ThrowTypeError(ctx, "Invalid cubic contour");
        uint32_t fill = 0, stroke = 0;
        JS_ToUint32(ctx, &fill, args[1]);
        JS_ToUint32(ctx, &stroke, args[2]);
        double placement[11];
        for (int i = 0; i < 11; i++) JS_ToFloat64(ctx, &placement[i], args[3 + i]);
        static_cast<Avatar*>(JS_GetContextOpaque(ctx))->drawing.FoldedContour(reinterpret_cast<const double*>(raw), count, fill, stroke, placement);
        return JS_UNDEFINED;
    }

    static JSValue Affine(JSContext* ctx, JSValueConst, int, JSValueConst* args) {
        const char* path = JS_ToCString(ctx, args[0]);
        uint32_t fill = 0, stroke = 0;
        JS_ToUint32(ctx, &fill, args[1]);
        JS_ToUint32(ctx, &stroke, args[2]);
        double values[7]{};
        for (int i = 0; i < 7; i++) JS_ToFloat64(ctx, &values[i], args[3+i]);
        sk_matrix_t matrix{float(values[1]), float(values[3]), float(values[5]),
                           float(values[2]), float(values[4]), float(values[6]), 0, 0, 1};
        int cap = 0, join = 0;
        JS_ToInt32(ctx, &cap, args[11]);
        JS_ToInt32(ctx, &join, args[12]);
        bool valid = path && static_cast<Avatar*>(JS_GetContextOpaque(ctx))->drawing.Path(path, fill, stroke,
            float(values[0]), matrix, JS_ToBool(ctx, args[10]) != 0, cap, join);
        JS_FreeCString(ctx, path);
        if (!valid) return JS_ThrowInternalError(ctx, "Invalid contour in a field effect");
        return JS_UNDEFINED;
    }

    void Loop() {
        JS_UpdateStackTop(runtime_);
        for (;;) {
            uint64_t ticket = 0, generation;
            bool timed;
            {
                std::unique_lock lock(mutex_);
                wake_.wait(lock, [&] {
                    return stopped_ || (timed_ ? !pending_.empty() && readyCount_ < TimelineCapacity : submitted_ > completed_);
                });
                if (stopped_) return;
                generation = generation_;
                timed = timed_;
                if (timed) {
                    // After a stall, catch up to the latest due sample before preparing the remaining future poses.
                    while (pending_.size() > 1 && pending_[1][0] <= displayTime_) pending_.pop_front();
                    std::copy(pending_.front().begin(), pending_.front().end(), values_.begin());
                    pending_.pop_front();
                    poses_[0] = 0;
                    poses_[192] = 1.f;
                } else {
                    std::copy(requested_.begin(), requested_.end(), values_.begin());
                    poses_ = requestedPoses_;
                    ticket = submitted_;
                }
            }
            auto call = JS_Call(context_, step_, JS_UNDEFINED, 0, nullptr);
            if (JS_IsException(call)) {
                std::lock_guard lock(mutex_);
                error_ = Exception();
                failed_ = true;
                finished_.notify_all();
                return;
            }
            JS_FreeValue(context_, call);
            try {
                drawing.CopyTo(working_.pixels);
            } catch (const std::exception& error) {
                std::lock_guard lock(mutex_);
                error_ = error.what();
                failed_ = true;
                finished_.notify_all();
                return;
            }
            std::copy_n(values_.begin() + InputCount, OutputCount, working_.sockets.begin());
            working_.holding = values_[15] != 0.f;
            {
                std::lock_guard lock(mutex_);
                if (!timed) completed_ = ticket;
                if (generation == generation_) {
                    if (timed) {
                        auto& target = ready_[(firstReady_ + readyCount_) % TimelineCapacity];
                        target.pixels.resize(working_.pixels.size());
                        std::swap(target, working_);
                        newestCompleted_ = target.sockets[7];
                        ++readyCount_;
                    } else {
                        std::swap(working_, published_);
                        fresh_ = true;
                    }
                }
            }
            finished_.notify_all();
        }
    }

    JSRuntime* runtime_ = nullptr;
    JSContext* context_ = nullptr;
    JSValue step_ = JS_UNDEFINED;
    std::array<float, InputCount + OutputCount> values_{};
    std::thread worker_;
    std::mutex mutex_;
    std::condition_variable wake_, finished_;
    static constexpr int TimelineCapacity = 24;
    std::deque<Input> pending_;
    std::array<Pose, TimelineCapacity> ready_;
    int firstReady_ = 0, readyCount_ = 0;
    uint64_t generation_ = 0;
    float displayTime_ = -1.f, lastScheduled_ = -1.f, newestCompleted_ = -1.f;
    bool timed_ = false;
    Input requested_{};
    GaitPoses poses_{}, requestedPoses_{};
    Pose working_, published_, readable_;
    uint64_t submitted_ = 0, completed_ = 0;
    bool stopped_ = false, fresh_ = false;
    std::atomic<bool> failed_{false};
    std::string error_;
};
thread_local std::string lastError;
}

#define ILS_API extern "C" __declspec(dllexport)
ILS_API void* IlsCreate(const char* script, int size, float density) {
    try {
        return new Avatar(script, size, density);
    } catch (const std::exception& error) {
        lastError = error.what();
        return nullptr;
    }
}
ILS_API void IlsSetVisible(Avatar* avatar, int visible) { avatar->SetVisible(visible != 0); }
ILS_API void IlsSubmit(Avatar* avatar, const float* values, int wait, const float* poses, float fraction) { avatar->Submit(values, wait != 0, poses, fraction); }
ILS_API const void* IlsTake(Avatar* avatar, float* sockets) { return avatar->Take(sockets); }
ILS_API int IlsExchange(Avatar* avatar, const float* state, const float* poses, float fraction, float* sockets, const void** pixels) {
    return avatar->Exchange(state, poses, fraction, sockets, pixels);
}
ILS_API const char* IlsError(Avatar* avatar) {
    if (avatar) lastError = avatar->Error();
    return lastError.c_str();
}
ILS_API void SkirmballSchedulePoses(Avatar* avatar, const float* states, int count, float display, int reset) {
    avatar->Schedule(states, count, display, reset != 0);
}
ILS_API int SkirmballTakePose(Avatar* avatar, float display, float* sockets, const void** pixels, float* completedTime, int* holding) {
    return avatar->TakeScheduled(display, sockets, pixels, completedTime, holding);
}
ILS_API void IlsDestroy(Avatar* avatar) { delete avatar; }
