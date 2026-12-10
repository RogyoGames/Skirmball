#pragma once

#include "Containers/Array.h"
#include "Templates/UniquePtr.h"

// A seat exchanges 32 drawing inputs and nine dated attachment outputs with the authored rig.
namespace Skirmball
{
class IChallengerGeometryProgram
{
public:
    virtual ~IChallengerGeometryProgram() = default;
    virtual void BeginRound(int Seats) = 0;
    virtual float* Channels(int Seat) = 0;
    virtual void Advance(int Seat) = 0;
    virtual void Resolve(int Seat) = 0;
};

TUniquePtr<IChallengerGeometryProgram> CreateQuickGeometryProgram(const TArray<uint8>& Program);
#if PLATFORM_LINUX && UE_SERVER && (!UE_BUILD_SHIPPING || SKIRMBALL_PREFER_V8)
TUniquePtr<IChallengerGeometryProgram> CreateV8GeometryProgram(const TArray<uint8>& Program);
#endif
}
