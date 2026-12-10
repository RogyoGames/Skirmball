#include "ChallengerGeometryProgram.h"
#include "SportMatch.h"

THIRD_PARTY_INCLUDES_START
#include <quickjs.h>
THIRD_PARTY_INCLUDES_END

namespace Skirmball
{
class FQuickGeometryProgram final : public IChallengerGeometryProgram
{
public:
    explicit FQuickGeometryProgram(const TArray<uint8>& Program)
    {
        Engine = JS_NewRuntime();
        if (!Engine) { UE_LOG(LogTemp, Fatal, TEXT("Cannot allocate the match rig runtime")); }
        Context = JS_NewContext(Engine);
        if (!Context) { UE_LOG(LogTemp, Fatal, TEXT("Cannot create the match rig context")); }
        Updates.fill(JS_UNDEFINED);
        Resolvers.fill(JS_UNDEFINED);

        Release(Checked(JS_Eval(Context, reinterpret_cast<const char*>(Program.GetData()), Program.Num() - 1,
                                "ChallengerGeometry.js", JS_EVAL_TYPE_GLOBAL)));
        const auto Global = JS_GetGlobalObject(Context);
        Factory = Checked(JS_GetPropertyStr(Context, Global, "createChallengerGeometry"));
        Release(Global);
        if (!JS_IsFunction(Context, Factory)) { UE_LOG(LogTemp, Fatal, TEXT("Invalid match rig factory")); }
    }

    ~FQuickGeometryProgram() override
    {
        for (auto Update : Updates) { Release(Update); }
        for (auto Resolve : Resolvers) { Release(Resolve); }
        Release(Factory);
        JS_FreeContext(Context);
        JS_FreeRuntime(Engine);
    }

    void BeginRound(int Players) override
    {
        for (int Seat = 0; Seat < FSportMatch::MaxPlayers; ++Seat)
        {
            Release(Updates[Seat]);
            Release(Resolvers[Seat]);
            Updates[Seat] = Resolvers[Seat] = JS_UNDEFINED;
            if (Seat >= Players) { continue; }
            auto& Frame = Frames[Seat];
            Frame.fill(0.f);
            auto Buffer = Checked(JS_NewArrayBuffer(Context, reinterpret_cast<uint8_t*>(Frame.data()),
                                        sizeof(Frame), nullptr, nullptr, false));
            JSValue Args[] = { Buffer, JS_TRUE };
            Updates[Seat] = Checked(JS_Call(Context, Factory, JS_UNDEFINED, 2, Args));
            Release(Buffer);
            Resolvers[Seat] = Checked(JS_GetPropertyStr(Context, Updates[Seat], "resolve"));
            if (!JS_IsFunction(Context, Updates[Seat]) || !JS_IsFunction(Context, Resolvers[Seat]))
            {
                UE_LOG(LogTemp, Fatal, TEXT("Invalid actor rig"));
            }
        }
    }

    float* Channels(int Seat) override { return Frames[Seat].data(); }

    void Advance(int Seat) override
    {
        Release(Checked(JS_Call(Context, Updates[Seat], JS_UNDEFINED, 0, nullptr)));
    }

    void Resolve(int Seat) override
    {
        Release(Checked(JS_Call(Context, Resolvers[Seat], JS_UNDEFINED, 0, nullptr)));
    }

private:
    JSValue Checked(JSValue Value) const
    {
        if (JS_IsException(Value))
        {
            const auto Error = JS_GetException(Context);
            const char* Detail = JS_ToCString(Context, Error);
            UE_LOG(LogTemp, Fatal, TEXT("Match rig failed: %s"), Detail ? UTF8_TO_TCHAR(Detail) : TEXT("unknown error"));
        }
        return Value;
    }
    void Release(JSValue Value) const { JS_FreeValue(Context, Value); }

    JSRuntime* Engine = nullptr;
    JSContext* Context = nullptr;
    JSValue Factory = JS_UNDEFINED;
    std::array<JSValue, FSportMatch::MaxPlayers> Updates, Resolvers;
    std::array<std::array<float, 41>, FSportMatch::MaxPlayers> Frames{};
};

TUniquePtr<IChallengerGeometryProgram> CreateQuickGeometryProgram(const TArray<uint8>& Program)
{
    return MakeUnique<FQuickGeometryProgram>(Program);
}
}
