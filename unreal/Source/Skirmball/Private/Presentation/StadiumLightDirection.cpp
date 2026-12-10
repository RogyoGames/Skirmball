#include "StadiumLightDirection.h"
#include "../Match/SportCourt.h"
#include "../Network/MatchFrame.h"

void FStadiumLightDirection::FSpot::Follow(const FVector2D* Target, float Elapsed)
{
    if (Target)
    {
        Position = Gain <= .001f ? *Target : FMath::Lerp(Position, *Target, 1.f - FMath::Exp(-32.f * Elapsed));
    }
    Gain = FMath::Clamp(Gain + (Target ? 6.f : -6.f) * Elapsed, 0.f, 1.f);
}

void FStadiumLightDirection::Apply(float* Channels, const FMatchFrame& Frame, TConstArrayView<FVector2D> Positions,
                                   int Carrier, float Elapsed, float GoalAge, float FinishAge)
{
    if (Frame.Tick < LastTick || (Frame.LastScorer < 0 && LastScorer >= 0)) { *this = {}; }
    if (Frame.LastScorer >= 0 && (LastScorer != Frame.LastScorer || LastGoal != Frame.LastGoal))
    {
        const float WaveSpeed = FMath::Max(1.f, Channels[19 * 4 + 3]);
        ScoreTravel = FMath::Clamp(.7f + Skirmball::FSportCourt::GoalLine() / WaveSpeed, 1.8f, 3.2f);
    }
    LastTick = Frame.Tick;
    LastScorer = Frame.LastScorer;
    LastGoal = Frame.LastGoal;
    const float Goal = LastScorer < 0 ? 0.f : FMath::SmoothStep(0.f, .18f, GoalAge)
        * (1.f - FMath::SmoothStep(ScoreTravel, ScoreTravel + .55f, GoalAge));
    const float Hold = LastScorer < 0 ? 0.f : FMath::Max(0.f, 1.4f - (GoalAge - FinishAge));
    Victory = Frame.bFinished ? FMath::SmoothStep(0.f, .9f, FinishAge - Hold) : 0.f;
    const bool Home = Victory > 0.f ? Frame.Home > Frame.Away : LastScorer == 0;
    CourtCue = FVector4f(Goal, Victory, GoalAge / ScoreTravel, Home ? 1.f : -1.f);
    const FLinearColor Team = Home ? FLinearColor(.25f,.89f,.92f) : FLinearColor(1.f,.39f,.30f);
    const auto Tint = [&](int Index, float Blend, float Gain) {
        float* Channel = Channels + Index * 4;
        Channel[0] = FMath::Lerp(Channel[0], Team.R, Blend);
        Channel[1] = FMath::Lerp(Channel[1], Team.G, Blend);
        Channel[2] = FMath::Lerp(Channel[2], Team.B, Blend);
        Channel[3] *= Gain;
    };
    Tint(0, Victory * .55f, 1.f - Goal * .30f + Victory * .18f);
    Tint(1, Victory * .78f, 1.f - Goal * .25f + Victory * .40f);
    for (int Index = 2; Index < 14; ++Index) { Tint(Index, FMath::Max(Goal, Victory), 1.f + .25f * Victory); }

    const auto At = [&](int Seat) -> const FVector2D* { return Positions.IsValidIndex(Seat) ? &Positions[Seat] : nullptr; };
    const FVector2D Impact((LastScorer == 0 ? 1.f : -1.f) * (Skirmball::FSportCourt::GoalLine() + .37f), Frame.GoalY * .01f);
    const FVector2D* First = At(Carrier);
    const FVector2D* Second = At(Frame.LeadingDefender);
    if (Goal > .01f)
    {
        First = At(Frame.GoalFinisher);
        if (!First) { First = &Impact; }
        Second = At(Frame.GoalAssistant);
        if (!Second) { Second = First; }
    }
    Spots[0].Follow(First, Elapsed);
    Spots[1].Follow(Second, Elapsed);
    const FLinearColor Beams[] = {FLinearColor(1.f,.84f,.52f,1.f), FLinearColor(.66f,.88f,1.f,.90f)};
    for (int Head = 0; Head < 2; ++Head)
    {
        float* Aim = Channels + (14 + 2 * Head) * 4;
        Aim[0] = Spots[Head].Position.X;
        Aim[1] = Spots[Head].Position.Y;
        Aim[2] = 3.8f;
        Aim[3] = 3.15f;
        Aim[4] = Beams[Head].R;
        Aim[5] = Beams[Head].G;
        Aim[6] = Beams[Head].B;
        Aim[7] = Spots[Head].Gain * Beams[Head].A;
    }
}
