#include "EquipmentSequenceReview.h"

#if !UE_BUILD_SHIPPING && !UE_SERVER
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

void FEquipmentSequenceReview::Configure()
{
    FParse::Value(FCommandLine::Get(), TEXT("SkirmballEquipmentSequence="), Directory);
}

void FEquipmentSequenceReview::Drive(Skirmball::FSportMatch& Match, Skirmball::FMatchPreparation& Setup,
                                     std::array<Skirmball::FSeatCommand, Skirmball::FSportMatch::MaxPlayers>& Commands)
{
    using namespace Skirmball;
    Commands = {};
    const int32 Item = FMath::Min(int32(ECapacity::Sniper), int32(Match.ElapsedSeconds()) / 2);
    if (Item != CurrentItem)
    {
        CurrentItem = Item;
        Setup.Kits[0][0].ReplaceStarting(static_cast<ECapacity>(Item));
        Match.ApplyPreparation(Setup);
        if (Item == int32(ECapacity::Heal)) { Match.ApplyDamage(0, 45); }
    }
    const float Phase = Match.ElapsedSeconds() - Item * 2.f;
    const bool Activate = Phase > .35f && Phase < 1.f;
    auto& Input = Commands[0];
    Input.Move = {0, .25f};
    Input.Aim = {1, 0};
    Input.Focus = Activate ? 255 : 0;
    Input.FocusPressed = Activate && !bActivated;
    Input.Held = Activate ? Fire : 0;
    Input.Pressed = Activate && !bActivated ? Fire : 0;
    Input.Released = !Activate && bActivated ? Fire : 0;
    bActivated = Activate;
}

void FEquipmentSequenceReview::Capture(const Skirmball::FSportMatch& Match, FVector2D Origin, float PixelsPerMetre)
{
    if (!IsActive() || NextImage > int32(Skirmball::ECapacity::Sniper) || Match.ElapsedSeconds() < NextImage * 2.f + .75f ||
        FScreenshotRequest::IsScreenshotRequested()) { return; }
    const auto& Body = Match.Player(0);
    const FVector2D At = Origin + FVector2D(Body.Position.X, -Body.Position.Y) * PixelsPerMetre;
    UE_LOG(LogTemp, Display, TEXT("Skirmball equipment image=%d time=%.5f item=%d age=%.5f health=%d x=%.3f y=%.3f"),
           NextImage, Match.ElapsedSeconds(), int32(Body.Kit.Active()), Body.WeaponAge, Body.Health, At.X, At.Y);
    FScreenshotRequest::RequestScreenshot(FPaths::Combine(Directory, FString::Printf(TEXT("capacity-%d.png"), NextImage)), false, false);
    ++NextImage;
}
#endif
