#include "EmitterPresentation.h"
#include "../Match/SportMatch.h"
#include "../Network/RemoteMatchHistory.h"

FEmitterPresentation FEmitterPresentation::Sample(const Skirmball::FSportEmitter& Unit, float Fraction)
{
    const auto Ground = Unit.PreviousPosition.InterpolateTo(Unit.Position, Fraction);
    const float Behind = (1.f - Fraction) * Skirmball::FSportMatch::RuleSeconds;
    return {{Ground.X, Ground.Y}, FMath::Lerp(Unit.PreviousFlight, Unit.Flight, Fraction),
        FMath::Max(0.f, Unit.Age - Behind), FMath::Max(0.f, Unit.DeployAge - Behind),
        Unit.Cooldown, FMath::Atan2(Unit.Heading.X, Unit.Heading.Y), Unit.Owner,
        Unit.bMobile, Unit.bOffensive, Unit.bReleased};
}

FEmitterPresentation FEmitterPresentation::Sample(const FMatchView& View, int Index)
{
    const auto& From = View.From.Emitters[Index];
    const auto* Next = View.To.Emitters.FindByPredicate([&From](const FEmitterView& Other) {
        return Other.Owner == From.Owner && (Other.Flags & 1) == (From.Flags & 1)
            && FMath::Abs(int16(Other.Born - From.Born)) <= 1;
    });
    const auto& To = Next ? *Next : From;
    const auto BlendByte = [&View](uint8 A, uint8 B) { return FMath::Lerp(float(A), float(B), View.Fraction) / 255.f; };
    const float FromHeading = PI / 2.f - From.Direction * (2.f * PI / 256.f);
    const float ToHeading = PI / 2.f - To.Direction * (2.f * PI / 256.f);
    return {FMath::Lerp(FVector2D(From.At), FVector2D(To.At), double(View.Fraction)) * .01,
        BlendByte(From.Flight, To.Flight), FMath::Max(0.f, View.Age(From.Born)),
        BlendByte(From.Settling, To.Settling), BlendByte(From.Cooldown, To.Cooldown),
        FromHeading + View.Fraction * FMath::FindDeltaAngleRadians(FromHeading, ToHeading),
        From.Owner, !!(From.Flags & 1), !!(From.Flags & 2), !!(From.Flags & 4)};
}
