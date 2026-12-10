#include "RescueSequenceReview.h"

#if !UE_BUILD_SHIPPING && !UE_SERVER
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

bool FRescueSequenceReview::Configure()
{
    return FParse::Value(FCommandLine::Get(), TEXT("SkirmballRescueSequence="), Directory) && !Directory.IsEmpty();
}

void FRescueSequenceReview::Drive(Skirmball::FSportMatch& Match,
    std::array<Skirmball::FSeatCommand, Skirmball::FSportMatch::MaxPlayers>& Commands)
{
    Commands = {};
    if (bKnockoutTriggered) { return; }
    if (Match.ElapsedSeconds() > 2.f)
    {
        Match.ApplyDamage(0, Skirmball::FPersonalCapacity::MaximumHealth);
        bKnockoutTriggered = true;
        return;
    }
    Commands[0].Move = {1.f, 0.f};
}

void FRescueSequenceReview::Capture(const Skirmball::FSportMatch& Match, FVector2D Origin, float PixelsPerMetre)
{
    if (!IsActive() || !bKnockoutTriggered || FScreenshotRequest::IsScreenshotRequested()) { return; }
    const auto& Patient = Match.Player(0);
    if (!Patient.IsDown()) { return; }
    const auto Photograph = [&](const TCHAR* Phase, int32 Index, float Progress) {
        const FVector2D At = Origin + FVector2D(Patient.Position.X, -Patient.Position.Y) * PixelsPerMetre;
        const FString Name = FString::Printf(TEXT("%s-%d"), Phase, Index);
        UE_LOG(LogTemp, Display, TEXT("Skirmball rescue sequence %s progress=%.6f x=%.3f y=%.3f"), *Name, Progress, At.X, At.Y);
        FScreenshotRequest::RequestScreenshot(FPaths::Combine(Directory, Name + TEXT(".png")), false, false);
    };
    constexpr float Contact[] = {.01f, .05f, .095f, .155f, .22f};
    if (ContactIndex < UE_ARRAY_COUNT(Contact) && Patient.DownAge >= Contact[ContactIndex])
    {
        Photograph(TEXT("contact"), ContactIndex++, Patient.DownAge);
        return;
    }
    constexpr float Scan[] = {.025f, .20f, .40f, .60f, .80f, .97f};
    const auto& Fleet = Match.Fleet();
    for (int32 I = 0; I < Fleet.Count(); ++I)
    {
        const auto& Unit = Fleet.Unit(I);
        if (Unit.Passenger != 0 || Unit.RescueSlot < 0) { continue; }
        const auto& Mission = Fleet.Rescue(Unit.RescueSlot);
        const float Progress = Mission.ScanProgress();
        if (Mission.Phase == Skirmball::ERescuePhase::Pickup && PickupIndex < UE_ARRAY_COUNT(Scan) && Progress >= Scan[PickupIndex])
        {
            Photograph(TEXT("pickup"), PickupIndex++, Progress);
        }
        else if (Mission.Phase == Skirmball::ERescuePhase::Delivery && DeliveryIndex < UE_ARRAY_COUNT(Scan) && Progress >= Scan[DeliveryIndex])
        {
            Photograph(TEXT("delivery"), DeliveryIndex++, Progress);
        }
        return;
    }
}
#endif
