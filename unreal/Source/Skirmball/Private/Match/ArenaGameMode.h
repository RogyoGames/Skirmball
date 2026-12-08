#pragma once

#include "GameFramework/GameModeBase.h"
#include "SportMatch.h"
#include "RefereeTiming.h"
#include "ArenaGameMode.generated.h"

class AMatchController;
enum class ELocalMatchPhase : uint8 { Playing, Preparation, Paused, Finished };

UCLASS()
class AArenaGameMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    AArenaGameMode();
    virtual void InitGame(const FString& MapName, const FString& Options, FString& Error) override;
    virtual FString InitNewPlayer(APlayerController* NewPlayer, const FUniqueNetIdRepl& Id,
        const FString& Options, const FString& Portal) override;
    virtual void StartPlay() override;
    ELocalMatchPhase LocalPhase() const { return Phase; }
    Skirmball::FMatchPreparation& Preparation() { return Setup; }
    int SelectedLocal = 0;
    int LocalCount() const;
    void ChooseFormat(int Size);
    void SwapLocalTeams();
    void ReturnToPreparation();
    void StartLocalRound(bool bWatch);
    void ToggleLocalPause();
    bool IsExhibition() const { return bExhibition; }
    const Skirmball::FSportMatch& GetMatch() const { return Match; }
    int WinningTeam() const { return Match.Scorer(); }
    float LocalPresentationFraction() const;
    bool SampleLocalChallenger(int Seat, Skirmball::FChallengerPose& Pose, float& MatchSeconds) const;
    virtual void Logout(AController* Exiting) override;
    virtual void Tick(float DeltaSeconds) override;
private:
    void AssignLocalSeats();
    void ResetLocalRound();
    void RefreshLocalDevices();
    Skirmball::FSportMatch Match;
    Skirmball::FMatchPreparation Setup;
    ELocalMatchPhase Phase = ELocalMatchPhase::Playing;
    bool bExhibition = false;
    double NextDeviceRefresh = 0;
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
