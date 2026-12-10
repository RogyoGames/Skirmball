#include "../../unreal/Source/Skirmball/Private/Match/GeometryProgramApi.h"
#include <libplatform/libplatform.h>
#include <v8.h>
#include <array>
#include <memory>

namespace
{
class FProcessPlatform
{
public:
    FProcessPlatform() : Workers(v8::platform::NewDefaultPlatform(1))
    {
        v8::V8::InitializePlatform(Workers.get());
        v8::V8::Initialize();
    }
    ~FProcessPlatform()
    {
        v8::V8::Dispose();
        v8::V8::DisposePlatform();
    }
private:
    std::unique_ptr<v8::Platform> Workers;
};

struct FSeatGeometry
{
    v8::Global<v8::Function> Update, Resolver;
    std::shared_ptr<v8::BackingStore> Storage;
};

class FGeometryProgram
{
public:
    FGeometryProgram() : Allocator(v8::ArrayBuffer::Allocator::NewDefaultAllocator())
    {
        static FProcessPlatform Platform;
        v8::Isolate::CreateParams Params;
        Params.array_buffer_allocator = Allocator.get();
        Engine = v8::Isolate::New(Params);
    }

    ~FGeometryProgram()
    {
        Seats = {};
        Factory.Reset();
        Context.Reset();
        Engine->Dispose();
    }

    bool Load(const char* Source, int Length)
    {
        v8::Isolate::Scope IsolateScope(Engine);
        v8::HandleScope Handles(Engine);
        auto World = v8::Context::New(Engine);
        Context.Reset(Engine, World);
        v8::Context::Scope ContextScope(World);
        v8::Local<v8::String> Text;
        v8::Local<v8::Script> Script;
        v8::Local<v8::Value> Create;
        if (!v8::String::NewFromUtf8(Engine, Source, v8::NewStringType::kNormal, Length).ToLocal(&Text) ||
            !v8::Script::Compile(World, Text).ToLocal(&Script) || Script->Run(World).IsEmpty() ||
            !World->Global()->Get(World, v8::String::NewFromUtf8Literal(Engine, "createChallengerGeometry")).ToLocal(&Create) ||
            !Create->IsFunction()) { return false; }
        Factory.Reset(Engine, Create.As<v8::Function>());
        return true;
    }

    bool BeginRound(int Count)
    {
        if (Count < 1 || Count > int(Seats.size())) { return false; }
        v8::Isolate::Scope IsolateScope(Engine);
        v8::HandleScope Handles(Engine);
        auto World = Context.Get(Engine);
        v8::Context::Scope ContextScope(World);
        Seats = {};
        for (int Index = 0; Index < Count; ++Index)
        {
            auto& Seat = Seats[Index];
            auto Buffer = v8::ArrayBuffer::New(Engine, 41 * sizeof(float));
            v8::Local<v8::Value> Arguments[] = { Buffer, v8::True(Engine) };
            v8::Local<v8::Value> Update, Resolve;
            if (!Factory.Get(Engine)->Call(World, World->Global(), 2, Arguments).ToLocal(&Update) || !Update->IsFunction()) { return false; }
            auto Step = Update.As<v8::Function>();
            if (!Step->Get(World, v8::String::NewFromUtf8Literal(Engine, "resolve")).ToLocal(&Resolve) || !Resolve->IsFunction()) { return false; }
            Seat.Update.Reset(Engine, Step);
            Seat.Resolver.Reset(Engine, Resolve.As<v8::Function>());
            Seat.Storage = Buffer->GetBackingStore();
        }
        return true;
    }

    float* Channels(int Seat) { return static_cast<float*>(Seats[Seat].Storage->Data()); }

    bool Call(int Seat, bool Resolve)
    {
        v8::Isolate::Scope IsolateScope(Engine);
        v8::HandleScope Handles(Engine);
        auto World = Context.Get(Engine);
        v8::Context::Scope ContextScope(World);
        auto& Function = Resolve ? Seats[Seat].Resolver : Seats[Seat].Update;
        return !Function.Get(Engine)->Call(World, World->Global(), 0, nullptr).IsEmpty();
    }
private:
    std::unique_ptr<v8::ArrayBuffer::Allocator> Allocator;
    v8::Isolate* Engine;
    v8::Global<v8::Context> Context;
    v8::Global<v8::Function> Factory;
    std::array<FSeatGeometry, 8> Seats;
};

void* CreateProgram(const char* Source, int Length)
{
    auto Program = std::make_unique<FGeometryProgram>();
    return Program->Load(Source, Length) ? Program.release() : nullptr;
}
}

extern "C" __attribute__((visibility("default"))) const FGeometryProgramApi* SkirmballGeometryApiV1()
{
    static const FGeometryProgramApi Api = {
        &CreateProgram,
        [](void* Program) { delete static_cast<FGeometryProgram*>(Program); },
        [](void* Program, int Seats) { return static_cast<FGeometryProgram*>(Program)->BeginRound(Seats); },
        [](void* Program, int Seat) { return static_cast<FGeometryProgram*>(Program)->Channels(Seat); },
        [](void* Program, int Seat) { return static_cast<FGeometryProgram*>(Program)->Call(Seat, false); },
        [](void* Program, int Seat) { return static_cast<FGeometryProgram*>(Program)->Call(Seat, true); }
    };
    return &Api;
}
