#include "RemoteShotMotion.h"
#include "../Match/SportCourt.h"
#include "../Match/SportMatch.h"
#include <array>

namespace Skirmball::RemoteShotMotion
{
bool SameTrajectory(const FShotAppearance& A, const FShotAppearance& B)
{
    return A.Id == B.Id && A.Style == B.Style && A.Born == B.Born && A.Team == B.Team &&
           A.Direction == B.Direction && A.Radius == B.Radius;
}

float RemainingOpacity(uint8 ReceivedFade, double ElapsedTicks)
{
    if (ElapsedTicks <= 0.) { return ReceivedFade / 255.f; }
    // Invert the referee's smoothstep once per possible byte value. Each frame resumes its received fade.
    static const std::array<double, 256> Phases = [] {
        std::array<double, 256> Values{};
        for (size_t I = 0; I < Values.size(); ++I)
        {
            Values[I] = .5 - FMath::Sin(FMath::Asin(2. * double(I) / 255. - 1.) / 3.);
        }
        return Values;
    }();
    const double Phase = Phases[ReceivedFade] + ElapsedTicks / (60. * FSportMatch::ProjectileFadeSeconds);
    return float(1. - FMath::SmoothStep(0., 1., Phase));
}

FTravel Observe(const FMatchFrame& Earlier, int PreviousIndex, const FMatchFrame& Latest, int Index)
{
    const auto& Shot = Latest.ShotViews[Index];
    const auto& Previous = Earlier.ShotViews[PreviousIndex];
    const bool bFading = Shot.Fade < 255 && Shot.Style != 1;
    const bool bFleet = (Shot.Style == 3 || Shot.Style == 4) && Shot.Team == -1;
    if ((!bFleet && !bFading) || Shot.Fade > Previous.Fade || !SameTrajectory(Shot, Previous) ||
        Latest.Tick <= Earlier.Tick || Latest.Tick - Earlier.Tick > 8 || Earlier.LastGoal != Latest.LastGoal ||
        Earlier.bFinished || Latest.bFinished) { return {}; }

    const double Interval = Latest.Tick - Earlier.Tick;
    const FVector2D Ground = FVector2D(Latest.Shots[Index]) * .01;
    const FVector2D Step = (Ground - FVector2D(Earlier.Shots[PreviousIndex]) * .01) / Interval;
    const double Speed = Step.Size();
    // Two rounded centimetre samples bound the uncertainty of the observed displacement.
    const double SpeedUpperBound = Speed + .015 / Interval;
    if (Speed < .01) { return {}; }
    const double AgeTicks = uint16(uint16(Latest.Tick) - Shot.Born);
    double SafeTicks = bFading ? HorizonTicks : FMath::Min(HorizonTicks, FStadiumFleet::RoundRange / SpeedUpperBound - AgeTicks - 1.);
    if (SafeTicks <= 0.) { return {}; }

    const FPoint Start{float(Ground.X), float(Ground.Y)};
    const FVector2D Destination = Ground + Step * SafeTicks;
    const FPoint End{float(Destination.X), float(Destination.Y)};
    const float Contact = FSportCourt::FirstShotContact(Start, End);
    constexpr double ClearanceMargin = .02;
    if (Contact <= 1.f)
    {
        const double ContactTicks = SafeTicks * Contact;
        SafeTicks = FMath::Max(0., ContactTicks - ClearanceMargin / Speed);
        if (bFading)
        {
            // Give the centimetre-quantized path half a simulation tick of tolerance at the rail.
            return {Step, SafeTicks, ContactTicks + .5};
        }
        if (SafeTicks <= 0.) { return {}; }
    }

    // The referee removes a spent round from combat before its visual fade begins.
    if (bFading) { return {Step, SafeTicks}; }

    // Even a runner starting a counter-dash straight at the round and raising a reflector
    // cannot intercept it sooner than clearance divided by the combined maximum speed.
    const double ContactRadius = FChallenger::ReflectorRadius + Shot.Radius * .01 + ClearanceMargin;
    const double ClosingSpeed = SpeedUpperBound + FChallenger::CounterDashSpeedLimit / 60.;
    for (const FIntPoint& Centimetres : Latest.Players)
    {
        const double DistanceSq = (FVector2D(Centimetres) * .01 - Ground).SizeSquared();
        if (DistanceSq >= FMath::Square(ContactRadius + ClosingSpeed * SafeTicks)) { continue; }
        SafeTicks = (FMath::Sqrt(DistanceSq) - ContactRadius) / ClosingSpeed;
        if (SafeTicks <= 0.) { return {}; }
    }
    return {Step, SafeTicks};
}
}
