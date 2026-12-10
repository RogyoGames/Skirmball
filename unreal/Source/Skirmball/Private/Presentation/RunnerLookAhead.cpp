#include "RunnerLookAhead.h"

FVector2D FRunnerLookAhead::Advance(int Seat, FVector2D Stick, FVector2D Velocity, bool Interrupted, float Seconds)
{
    if (Player != Seat) { *this = {}; Player = Seat; }
    const FVector2D Direction = Stick.GetSafeNormal();
    const float Speed = FVector2D::DotProduct(Velocity, Direction);
    if (!Interrupted && Stick.SizeSquared() > .025 && Speed > .6f)
    {
        IdleAge = 0.f;
        bool Committed = true;
        if (FVector2D::DotProduct(Heading, Direction) < .76)
        {
            if (FVector2D::DotProduct(Candidate, Direction) < .86) { CandidateAge = 0.f; }
            Candidate = Direction;
            CandidateAge += Seconds;
            Committed = CandidateAge >= (Heading.IsZero() ? .10f : .28f);
            if (Committed) { Heading = Direction; }
        }
        if (Committed)
        {
            CandidateAge = 0.f;
            Heading = FMath::Lerp(Heading, Direction, 1. - FMath::Exp(-8. * Seconds)).GetSafeNormal();
            Distance = FMath::Clamp(6.f + 1.7f * Speed, 7.f, 19.f);
        }
    }
    else
    {
        CandidateAge = 0.f;
        IdleAge += Seconds;
        if (IdleAge > .32f) { Heading = FVector2D::ZeroVector; Distance = 0.f; }
    }
    Offset = FMath::Lerp(Offset, Heading * Distance, 1. - FMath::Exp(-(Distance > 0.f ? 6. : 2.4) * Seconds));
    return Offset;
}
