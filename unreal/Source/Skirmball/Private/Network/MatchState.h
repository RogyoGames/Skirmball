#pragma once

#include "GameFramework/GameStateBase.h"
#include "RemoteMatchHistory.h"
#include "MatchState.generated.h"

namespace Skirmball { class FSportMatch; }

UCLASS()
class AMatchState : public AGameStateBase
{
    GENERATED_BODY()

public:
    AMatchState();
    void Capture(const Skirmball::FSportMatch& Match);
    void SetReceipt(int Seat, uint32 Sequence);
    FMatchView SampleView(double Now);
    FMatchView DrawingAt(const FMatchView& Display, double MotionTick) const { return RemoteHistory.DrawingAt(Frame, Display, MotionTick); }
    FMatchView PrepareDrawing(const FMatchView& Display) const { return RemoteHistory.PrepareDrawing(Frame, Display); }
    const FMatchFrame& GetFrame() const { return Frame; }
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
    UFUNCTION() void OnRep_Frame();
    UPROPERTY(ReplicatedUsing=OnRep_Frame) FMatchFrame Frame;
    FRemoteMatchHistory RemoteHistory;
};
