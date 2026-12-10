#include "StadiumFleet.h"
#include "SportCourt.h"
#include "SportMatch.h"
#include <limits>

namespace Skirmball
{
FWreckStyle::FWreckStyle(int Id, EFleetRole Model, float Angle)
{
    constexpr FPoint Footprints[] = {{12.1f, 16.6f}, {6.1f, 8.5f}, {8.4f, 10.9f}, {9.8f, 12.f},
        {9.6f, 11.6f}, {10.2f, 15.f}, {7.8f, 10.2f}};
    const uint32_t Seed = static_cast<uint32_t>(Id) * 2654435761u;
    const float Scale = .84f + ((Seed >> 16) % 47) / 100.f;
    const float Stretch = .89f + (Seed % 33) / 100.f;
    const auto Footprint = Footprints[static_cast<int>(Model)];
    Size = FPoint{Footprint.X * (Scale / Stretch), Footprint.Y * (Scale * Stretch)} * (2.f / 9);
    Stamp = Seed % 36;
    Turn = Angle + ((Seed >> 8) % 628) / 100.f;
    Opacity = .78f + ((Seed >> 12) % 16) / 100.f;
}

FWreckMark::FWreckMark(int Id, EFleetRole Model, FPoint At, float Angle, float Time)
    : Impact(At), Style(Id, Model, Angle), RobotId(Id), Role(Model), Created(Time), Bearing(Angle)
{
    Position = FSportCourt::Constrain(At, std::max(Style.Size.X, Style.Size.Y) * .5f);
}

void FStadiumFleet::AdvanceCleaner(FAutomaton& Cleaner)
{
    constexpr float Step = FSportMatch::RuleSeconds;
    if (DirtCount() >= 12) { Cleaner.bClearingBacklog = true; }
    else if (DirtCount() <= 3) { Cleaner.bClearingBacklog = false; }
    Cleaner.BoostRamp = std::clamp(Cleaner.BoostRamp + (Cleaner.bClearingBacklog ? Step : -Step) / .48f, 0.f, 1.f);
    Cleaner.ServiceBoost = Cleaner.BoostRamp * Cleaner.BoostRamp * (3.f - 2.f * Cleaner.BoostRamp);
    const float Rate = 1.f + 1.7f * Cleaner.ServiceBoost;

    // The automatic service dispatch admits one cleaner. Its chosen mark stays fixed during approach and wipe.
    if (Cleaner.WreckIndex < 0)
    {
        float Nearest = std::numeric_limits<float>::max();
        for (int I = 0; I < DirtCount(); ++I)
        {
            const float Distance = (Wrecks[I].Position - Cleaner.Position).LengthSquared();
            if (Distance < Nearest) { Nearest = Distance; Cleaner.WreckIndex = I; }
        }
    }
    const bool Returning = Cleaner.WreckIndex < 0;
    const auto Destination = Returning ? FSportCourt::TunnelEnd(Cleaner.Gate)
        : FSportCourt::OutsideCamps(Wrecks[Cleaner.WreckIndex].Position, .85f);
    if (Returning) { GateUntil[Cleaner.Gate] = Time + .55f; }
    Cleaner.Drive(Destination, 4.7f * Rate, true);
    const bool Arrived = (Cleaner.Position - Destination).LengthSquared() < .3f;
    Cleaner.bWiping = Arrived && !Returning;
    if (!Arrived) { return; }
    if (Returning) { Cleaner.bReturning = true; Cleaner.Health = 0; return; }
    auto& Mark = Wrecks[Cleaner.WreckIndex];
    Mark.Cleaning += Step * Rate;
    if (Mark.Cleaning >= FWreckMark::WipeSeconds)
    {
        Wrecks.erase(Wrecks.begin() + Cleaner.WreckIndex);
        Cleaner.WreckIndex = -1;
    }
}
}
