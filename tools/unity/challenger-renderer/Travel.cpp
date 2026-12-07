#include "quickjs.h"
#include <algorithm>
#include <array>
#include <cstring>
#include <memory>
#include <string>

namespace {
using Collision = void (*)(float, float, float*, float*);
struct Travel {
    JSRuntime* runtime = nullptr;
    JSContext* context = nullptr;
    JSValue update = JS_UNDEFINED;
    std::array<float, 32> state{};
    std::array<float, 192> poses{};
    Collision resolve = nullptr;

    ~Travel() {
        if (context) {
            JS_FreeValue(context, update);
            JS_FreeContext(context);
        }
        if (runtime) JS_FreeRuntime(runtime);
    }
};
thread_local std::string lastTravelError;

void RecordError(JSContext* context) {
    auto exception = JS_GetException(context);
    const char* text = JS_ToCString(context, exception);
    lastTravelError = text ? text : "Unknown Challenger travel error";
    JS_FreeCString(context, text);
    JS_FreeValue(context, exception);
}

JSValue Constrain(JSContext* context, JSValueConst, int, JSValueConst*) {
    auto& travel = *static_cast<Travel*>(JS_GetContextOpaque(context));
    auto& s = travel.state;
    travel.resolve(s[18], s[19], &s[20], &s[21]);
    return JS_UNDEFINED;
}
}

#define ILS_API extern "C" __declspec(dllexport)
ILS_API Travel* IlsCreateGait(const char* source) {
    auto travel = std::make_unique<Travel>();
    travel->runtime = JS_NewRuntime();
    if (!travel->runtime) return nullptr;
    travel->context = JS_NewContext(travel->runtime);
    if (!travel->context) return nullptr;
    auto ctx = travel->context;
    JS_SetContextOpaque(ctx, travel.get());
    auto global = JS_GetGlobalObject(ctx);
    JS_SetPropertyStr(ctx, global, "gaitState", JS_NewArrayBuffer(ctx,
        reinterpret_cast<uint8_t*>(travel->state.data()), travel->state.size()*sizeof(float), nullptr, nullptr, false));
    JS_SetPropertyStr(ctx, global, "gaitPoses", JS_NewArrayBuffer(ctx,
        reinterpret_cast<uint8_t*>(travel->poses.data()), travel->poses.size()*sizeof(float), nullptr, nullptr, false));
    JS_SetPropertyStr(ctx, global, "constrainTravel", JS_NewCFunction(ctx, Constrain, "constrainTravel", 0));
    auto script = JS_Eval(ctx, source, strlen(source), "challenger-gait", JS_EVAL_TYPE_GLOBAL);
    if (JS_IsException(script)) { RecordError(ctx); JS_FreeValue(ctx, global); return nullptr; }
    JS_FreeValue(ctx, script);
    travel->update = JS_GetPropertyStr(ctx, global, "moveChallenger");
    JS_FreeValue(ctx, global);
    return travel.release();
}

ILS_API int IlsAdvanceGait(Travel* travel, float* state, Collision resolve) {
    std::copy_n(state, 18, travel->state.begin());
    travel->resolve = resolve;
    auto result = JS_Call(travel->context, travel->update, JS_UNDEFINED, 0, nullptr);
    if (JS_IsException(result)) { RecordError(travel->context); return 0; }
    JS_FreeValue(travel->context, result);
    std::copy(travel->state.begin()+18, travel->state.end(), state+18);
    return 1;
}
ILS_API const float* IlsGaitPoses(Travel* travel) { return travel->poses.data(); }
ILS_API const char* IlsGaitError() { return lastTravelError.c_str(); }
ILS_API void IlsDestroyGait(Travel* travel) { delete travel; }
