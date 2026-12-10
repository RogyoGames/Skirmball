#include "ChallengerGeometryProgram.h"

#if PLATFORM_LINUX && UE_SERVER && (!UE_BUILD_SHIPPING || SKIRMBALL_PREFER_V8)
#include "GeometryProgramApi.h"
#include "HAL/PlatformProcess.h"
#include "Misc/Paths.h"

namespace Skirmball
{
namespace
{
const FGeometryProgramApi& LoadGeometryApi()
{
    const FString Library = FPaths::Combine(FPlatformProcess::BaseDir(), TEXT("SkirmballGeometry/libSkirmballGeometry.so"));
    void* Handle = FPlatformProcess::GetDllHandle(*Library);
    if (!Handle) { UE_LOG(LogTemp, Fatal, TEXT("Cannot load the Ubuntu geometry library %s"), *Library); }
    const auto GetApi = reinterpret_cast<FGetGeometryProgramApi>(FPlatformProcess::GetDllExport(Handle, TEXT("SkirmballGeometryApiV1")));
    if (!GetApi) { UE_LOG(LogTemp, Fatal, TEXT("Unsupported Ubuntu geometry library in %s"), *Library); }
    UE_LOG(LogTemp, Display, TEXT("Skirmball referee geometry runtime=V8"));
    return *GetApi();
}

class FV8GeometryProgram final : public IChallengerGeometryProgram
{
public:
    FV8GeometryProgram(const FGeometryProgramApi& InApi, const TArray<uint8>& Source) : Api(InApi)
    {
        Program = Api.Create(reinterpret_cast<const char*>(Source.GetData()), Source.Num() - 1);
        if (!Program) { UE_LOG(LogTemp, Fatal, TEXT("Cannot create the referee geometry program")); }
    }
    ~FV8GeometryProgram() override { Api.Destroy(Program); }
    void BeginRound(int Seats) override
    {
        if (!Api.BeginRound(Program, Seats)) { UE_LOG(LogTemp, Fatal, TEXT("Cannot start the referee geometry round")); }
    }
    float* Channels(int Seat) override { return Api.Channels(Program, Seat); }
    void Advance(int Seat) override
    {
        if (!Api.Advance(Program, Seat)) { UE_LOG(LogTemp, Fatal, TEXT("Cannot advance geometry for seat %d"), Seat); }
    }
    void Resolve(int Seat) override
    {
        if (!Api.Resolve(Program, Seat)) { UE_LOG(LogTemp, Fatal, TEXT("Cannot resolve geometry for seat %d"), Seat); }
    }
private:
    const FGeometryProgramApi& Api;
    void* Program;
};
}

TUniquePtr<IChallengerGeometryProgram> CreateV8GeometryProgram(const TArray<uint8>& Source)
{
    // V8's platform is process-wide. The library stays loaded across map and round changes.
    static const FGeometryProgramApi& Api = LoadGeometryApi();
    return MakeUnique<FV8GeometryProgram>(Api, Source);
}
}
#endif
