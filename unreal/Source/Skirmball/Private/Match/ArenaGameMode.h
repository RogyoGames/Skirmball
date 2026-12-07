#pragma once

#include "GameFramework/GameModeBase.h"
#include "SportMatch.h"
#include "RefereeTiming.h"
#include "ArenaGameMode.generated.h"

class AMatchController;

UCLASS()
class AArenaGameMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    AArenaGameMode();
    virtual void InitGame(const FString& MapName, const FString& Options, FString& Error) override;
    virtual FString InitNewPlayer(APlayerController* NewPlayer, const FUniqueNetIdRepl& Id,
        const FString& Options, const FString& Portal) override;
    bool SelectOfflineTeam(AMatchController& Controller, int Team);
    bool SampleLocalChallenger(int Seat, Skirmball::FChallengerPose& Pose, float& MatchSeconds) const;
    virtual void Logout(AController* Exiting) override;
    virtual void Tick(float DeltaSeconds) override;
private:
    Skirmball::FSportMatch Match;
    TWeakObjectPtr<AMatchController> Controllers[Skirmball::FSportMatch::MaxPlayers];
    double Accumulator = 0;
#if UE_SERVER && !UE_BUILD_SHIPPING
    bool bMeasureTicks = false;
    FRefereeTiming Timing;
#endif
#if !UE_BUILD_SHIPPING && !UE_SERVER
    bool bCircleReview = false;
#endif
};
