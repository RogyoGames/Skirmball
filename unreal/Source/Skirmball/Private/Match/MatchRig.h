#pragma once

#include "SportMatch.h"
#include "Templates/UniquePtr.h"
#include <array>

#if UE_SERVER && !UE_BUILD_SHIPPING
class FRefereeTiming;
#endif

namespace Skirmball
{
class IChallengerGeometryProgram;

// One authoritative animation history per round. Network observers only receive its rule outcomes.
class FMatchRig final : public IMatchPoseEvaluator
{
public:
    FMatchRig();
    ~FMatchRig() override;
    void BeginRound(int PlayerCount);
#if UE_SERVER && !UE_BUILD_SHIPPING
    void SetTimingProbe(FRefereeTiming* Probe) { Timing = Probe; }
#endif
    void CompleteStep(FSportMatch& Match) override;
    void ResolveSockets(FSportMatch& Match, int Seat) override;

private:
#if UE_SERVER && !UE_BUILD_SHIPPING
    FRefereeTiming* Timing = nullptr;
#endif
    TUniquePtr<IChallengerGeometryProgram> Runtime;
    std::array<bool, FSportMatch::MaxPlayers> Pending{};
};
}
