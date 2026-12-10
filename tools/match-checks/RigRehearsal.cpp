#include "RulePoseReplay.h"
#include "SportMatch.h"
#include "quickjs.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <memory>
#include <stdexcept>
#include <string>

namespace
{
using namespace Skirmball;

class FRigRehearsal
{
public:
    FRigRehearsal()
        : Runtime(JS_NewRuntime(), JS_FreeRuntime),
          Context(Runtime ? JS_NewContext(Runtime.get()) : nullptr, JS_FreeContext)
    {
        if (!Context) { throw std::runtime_error("Cannot initialize the rig rehearsal runtime"); }
        Updates.fill(JS_UNDEFINED);
    }

    ~FRigRehearsal()
    {
        for (auto Update : Updates) { JS_FreeValue(Context.get(), Update); }
        JS_FreeValue(Context.get(), Factory);
    }

    void Load(const char* Path)
    {
        std::ifstream File(Path, std::ios::binary);
        if (!File) { throw std::runtime_error("Cannot open the shared rig program"); }
        const std::string Source{std::istreambuf_iterator<char>(File), std::istreambuf_iterator<char>()};
        auto* Ctx = Context.get();
        JS_FreeValue(Ctx, Checked(JS_Eval(Ctx, Source.c_str(), Source.size(), "challenger-geometry", JS_EVAL_TYPE_GLOBAL)));
        const auto Global = JS_GetGlobalObject(Ctx);
        Factory = JS_GetPropertyStr(Ctx, Global, "createChallengerGeometry");
        JS_FreeValue(Ctx, Global);
        if (!JS_IsFunction(Ctx, Factory)) { throw std::runtime_error("Missing rig factory"); }
    }

    void Step(FSportMatch& Match, int Number)
    {
        if (Number == 0) { Start(Match.NumPlayers()); }
        const auto Before = std::chrono::steady_clock::now();
        for (int Seat = 0; Seat < Match.NumPlayers(); ++Seat)
        {
            auto& Frame = Frames[Seat];
            float Pose[32]{};
            Match.WriteChallengerDrawing(Seat, FChallengerPose::Read(Match.Player(Seat)), Match.ElapsedSeconds(), Pose);
            std::copy_n(Pose, 32, Frame.begin());
            auto* Ctx = Context.get();
            JS_FreeValue(Ctx, Checked(JS_Call(Ctx, Updates[Seat], JS_UNDEFINED, 0, nullptr)));
            if (Frame[39] != Pose[0]) { throw std::runtime_error("Stale rig output"); }
            Match.CompleteChallengerPose(Seat, {{Frame[32], Frame[33]}, {Frame[34], Frame[35]},
                                                {Frame[36], Frame[37]}, Frame[39], static_cast<int>(Frame[40])});
        }
        Elapsed += std::chrono::steady_clock::now() - Before;
        Samples += Match.NumPlayers();
    }

    void Report() const
    {
        const double Seconds = std::chrono::duration<double>(Elapsed).count();
        std::printf("%d computed actor poses, %.3f seconds in pose sampling\n", Samples, Seconds);
    }

private:
    JSValue Checked(JSValue Value) const
    {
        if (!JS_IsException(Value)) { return Value; }
        auto* Ctx = Context.get();
        const auto Error = JS_GetException(Ctx);
        const char* Detail = JS_ToCString(Ctx, Error);
        const std::string Message = Detail ? Detail : "Unknown rig error";
        JS_FreeCString(Ctx, Detail);
        JS_FreeValue(Ctx, Error);
        throw std::runtime_error(Message);
    }

    void Start(int Count)
    {
        auto* Ctx = Context.get();
        for (int Seat = 0; Seat < Count; ++Seat)
        {
            JS_FreeValue(Ctx, Updates[Seat]);
            Updates[Seat] = JS_UNDEFINED;
            auto& Frame = Frames[Seat];
            Frame.fill(0.f);
            auto Buffer = Checked(JS_NewArrayBuffer(Ctx, reinterpret_cast<uint8_t*>(Frame.data()),
                                                         sizeof(Frame), nullptr, nullptr, false));
            const auto Update = JS_Call(Ctx, Factory, JS_UNDEFINED, 1, &Buffer);
            JS_FreeValue(Ctx, Buffer);
            Updates[Seat] = Checked(Update);
            if (!JS_IsFunction(Ctx, Updates[Seat])) { throw std::runtime_error("Cannot create the actor rig"); }
        }
    }

    std::array<std::array<float, 41>, FSportMatch::MaxPlayers> Frames{};
    std::unique_ptr<JSRuntime, decltype(&JS_FreeRuntime)> Runtime;
    std::unique_ptr<JSContext, decltype(&JS_FreeContext)> Context;
    JSValue Factory = JS_UNDEFINED;
    std::array<JSValue, FSportMatch::MaxPlayers> Updates;
    std::chrono::steady_clock::duration Elapsed{};
    int Samples = 0;
};
}

int RunRigRehearsal(bool Exhibition, const char* Program, const char* Scenario, const char* Output)
{
    try
    {
        FRigRehearsal Rig;
        Rig.Load(Program);
        const FRulePoseStep Completed = [&](Skirmball::FSportMatch& Match, int Step) { Rig.Step(Match, Step); };
        const int Result = Exhibition ? WriteExhibitionTrace(std::atoi(Scenario), Output, -1, Completed)
                                      : WriteBallTrace(Scenario, Output, false, Completed);
        Rig.Report();
        return Result;
    }
    catch (const std::exception& Error)
    {
        std::fprintf(stderr, "Rig rehearsal failed: %s\n", Error.what());
        return 2;
    }
}
