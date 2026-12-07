#include "quickjs.h"
#include <array>
#include <cstring>
#include <memory>
#include <string>

namespace {
struct Show {
    JSRuntime* runtime = JS_NewRuntime();
    JSContext* context = runtime ? JS_NewContext(runtime) : nullptr;
    JSValue update = JS_UNDEFINED;
    std::array<float, 512> frame{};
    ~Show() {
        if (context) { JS_FreeValue(context, update); JS_FreeContext(context); }
        if (runtime) JS_FreeRuntime(runtime);
    }
};
thread_local std::string lastError;
bool Success(JSContext* ctx, JSValue result) {
    if (!JS_IsException(result)) { JS_FreeValue(ctx,result); return true; }
    JSValue exception = JS_GetException(ctx);
    const char* text = JS_ToCString(ctx,exception);
    lastError = text ? text : "Lighting script failed";
    JS_FreeCString(ctx,text);
    JS_FreeValue(ctx,exception);
    return false;
}
}
#define ILS_API extern "C" __declspec(dllexport)
ILS_API Show* IlsCreateShow(const char* source) {
    auto show = std::make_unique<Show>();
    auto ctx = show->context;
    if (!ctx) return nullptr;
    auto global = JS_GetGlobalObject(ctx);
    JS_SetPropertyStr(ctx, global, "stageBuffer", JS_NewArrayBuffer(ctx,
        reinterpret_cast<uint8_t*>(show->frame.data()), sizeof(show->frame), nullptr, nullptr, false));
    bool ok = Success(ctx, JS_Eval(ctx,source,strlen(source),"stadium-show",JS_EVAL_TYPE_GLOBAL));
    show->update = JS_GetPropertyStr(ctx,global,"updateShow");
    JS_FreeValue(ctx,global);
    return ok ? show.release() : nullptr;
}
ILS_API float* IlsStageFrame(Show* show) { return show->frame.data(); }
ILS_API int IlsAdvanceShow(Show* show) {
    return Success(show->context, JS_Call(show->context, show->update, JS_UNDEFINED, 0, nullptr));
}
ILS_API int IlsLoadShowLook(Show* show, const char* json) {
    auto ctx = show->context;
    auto global = JS_GetGlobalObject(ctx);
    auto fn = JS_GetPropertyStr(ctx, global, "loadLook");
    auto arg = JS_NewString(ctx,json);
    bool ok = Success(ctx, JS_Call(ctx,fn,JS_UNDEFINED,1,&arg));
    JS_FreeValue(ctx,arg); JS_FreeValue(ctx,fn); JS_FreeValue(ctx,global);
    return ok;
}
ILS_API const char* IlsShowError() { return lastError.c_str(); }
ILS_API void IlsDestroyShow(Show* show) { delete show; }
