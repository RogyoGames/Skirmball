#include "ArenaHud.h"
#include "../Match/ArenaGameMode.h"
#include "../Network/MatchController.h"
#include "../Network/MatchState.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/Texture2D.h"

bool AArenaHud::PrepareChallengers(const AMatchState& State, FVector2D (&Positions)[8])
{
    const FMatchFrame& Frame = State.GetFrame();
    const float ObservedSeconds = State.PresentationSeconds();
    bool Ready = Drawing && !Frame.Players.IsEmpty() && Frame.Players.Num() <= 8;
    for (int I = 0; I < FMath::Min(Frame.Players.Num(), 8); ++I)
    {
        const FVector2D P = State.SmoothedPlayer(I);
        const bool bHome = I < Frame.HomeSize;
        while (RigTextures.Num() <= I)
        {
            auto* Texture = UTexture2D::CreateTransient(FChallengerDrawing::Side, FChallengerDrawing::Side, PF_R8G8B8A8);
            Texture->NeverStream = true;
            Texture->UpdateResource();
            RigTextures.Add(Texture);
        }
        float Channels[32] {};
        const float Angle = Frame.Heading.IsValidIndex(I) ? Frame.Heading[I] * .0001f : 0.f;
        const uint8 Pose = Frame.Pose.IsValidIndex(I) ? Frame.Pose[I] : 0;
        Channels[0] = ObservedSeconds;
        Channels[1] = P.X * .01f;
        Channels[2] = P.Y * .01f;
        Channels[5] = Channels[7] = FMath::Cos(Angle);
        Channels[6] = Channels[8] = FMath::Sin(Angle);
        if (Pose & 2) { Channels[3] = Channels[5]; Channels[4] = Channels[6]; }
        Channels[9] = Frame.Equipment.IsValidIndex(I) ? Frame.Equipment[I] : 0;
        Channels[10] = bHome ? 0.f : 1.f;
        Channels[11] = (Pose & 1) ? 1.f : 0.f;
        Channels[15] = Frame.Carrier == I ? 1.f : 0.f;
        Channels[27] = 3.f;
        if (Frame.Gestures.IsValidIndex(I))
        {
            const auto& Gesture = Frame.Gestures[I];
            const float Direction = Gesture.Direction * (2.f * PI / 256.f);
            Channels[3] = Gesture.MoveX/127.f; Channels[4] = Gesture.MoveY/127.f;
            Channels[7] = FMath::Cos(Gesture.Sight*.0001f); Channels[8] = FMath::Sin(Gesture.Sight*.0001f);
            Channels[14] = (Pose & 16) != 0; Channels[20] = (Pose & 8) != 0;
            Channels[28] = Gesture.DashAge/255.f;
            Channels[12] = (Gesture.Effects & 1) != 0;
            Channels[16] = Gesture.Kind;
            Channels[17] = Gesture.Kind ? static_cast<uint16>(Frame.Tick - Gesture.LastThrow) / 60.f : 2.f;
            Channels[18] = FMath::Cos(Direction); Channels[19] = FMath::Sin(Direction);
            Channels[22] = Gesture.Power / 255.f;
            Channels[23] = (Gesture.Effects & 16) != 0;
            Channels[24] = (Gesture.Effects & 4) != 0;
            Channels[25] = FMath::Max(Gesture.Shield, Gesture.Reflector);
            if (Gesture.Effects & 8) { Channels[27] = static_cast<uint16>(Frame.Tick - Gesture.LastShot) / 60.f; }
            if (Frame.Carrier == I && Frame.BallCharge == Skirmball::Shot)
            {
                const float Power = Frame.ChargePower / 255.f;
                const float Windup = FMath::SmoothStep(0.f, 1.f, Power * (.65f / .48f));
                Channels[16] = 3; Channels[17] = FMath::Lerp(-.76f, -.13f, Windup) * (.52f + .48f * Power);
                Channels[22] = Power;
            }
        }
        if (const auto* Mode=GetWorld()->GetAuthGameMode<AArenaGameMode>())
        {
            Skirmball::FChallengerPose Sample;
            if (Mode->SampleLocalChallenger(I, Sample, Channels[0])) { Sample.Write(Channels); }
        }
        else if (const auto* Instance = GetGameInstance())
        {
            for (const ULocalPlayer* Local : Instance->GetLocalPlayers())
            {
                const auto* Controller = Cast<AMatchController>(Local->PlayerController);
                Skirmball::FChallengerPose Sample;
                if (Controller && Controller->GetSeat()==I && Controller->PredictLocalPose(Sample, &Channels[0]))
                {
                    Sample.Write(Channels);
                    break;
                }
            }
        }
        Channels[26] = Frame.Status.IsValidIndex(I) && Frame.Status[I] == 0 ? 1.f : 0.f;
        Positions[I] = FVector2D(Channels[1], Channels[2]);
        if (!Drawing || !Drawing->Draw(I, Channels, *RigTextures[I], BallSockets[I])) { Ready = false; }
    }
    return Ready;
}
