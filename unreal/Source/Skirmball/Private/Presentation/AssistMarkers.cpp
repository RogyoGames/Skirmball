#include "AssistMarkers.h"
#include "SpriteViewport.h"
#include "ChallengerMarkers.h"
#include "../Match/StadiumFleet.h"
#include "../Match/LockerRoom.h"
#include "../Network/RemoteMatchHistory.h"
#include "Engine/Canvas.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/GCObject.h"
#include "UObject/Package.h"

namespace
{
float RobotRadius(Skirmball::EFleetRole Role)
{
    using Skirmball::EFleetRole;
    switch (Role)
    {
        case EFleetRole::Rapid: return .315f + .54f;
        case EFleetRole::Carrier: return .315f + 1.035f;
        case EFleetRole::Diffuser: return .315f + 1.08f;
        case EFleetRole::Heavy: return .315f + .945f;
        case EFleetRole::Artillery: return .315f + .72f;
        default: return .315f + .90f;
    }
}
}

void FAssistMarkers::Load()
{
    auto* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/StadiumMaterials/M_StadiumLook.M_StadiumLook"));
    if (!ensure(Base)) { return; }
    const auto Prepare = [Base](FArc& Arc, FLinearColor Color)
    {
        Arc.Material = UMaterialInstanceDynamic::Create(Base, GetTransientPackage());
        Arc.Material->SetScalarParameterValue(TEXT("Mode"), 9.f);
        Arc.Material->SetVectorParameterValue(TEXT("TeamColor"), Color);
    };
    for (int Slot = 0; Slot < CouchLimit; ++Slot)
    {
        const FLinearColor Tint = FChallengerMarkers::SeatColor(Slot, true);
        Prepare(Locks[Slot], Tint);
        Prepare(Placements[Slot], Tint);
    }
    Receiver.Stroke = .155f;
    Prepare(Receiver, FLinearColor(FColor(255, 213, 82)));
}

void FAssistMarkers::Collect(FReferenceCollector& Collector)
{
    for (int Slot = 0; Slot < CouchLimit; ++Slot)
    {
        Collector.AddReferencedObject(Locks[Slot].Material);
        Collector.AddReferencedObject(Placements[Slot].Material);
    }
    Collector.AddReferencedObject(Receiver.Material);
}

void FAssistMarkers::FArc::Update(int Id, FVector2D Point, float Radius, float Seconds, bool Foreground)
{
    if (Id != Target) { Target = Id; Acquired = Seconds; }
    if (Id == INDEX_NONE) { return; }
    At = Point;
    bForeground = Foreground;
    const float Age = FMath::Max(0.f, Seconds - Acquired);
    const float Entry = FMath::Square(FMath::Max(0.f, 1.f - Age / .22f));
    const float Held = FMath::Max(0.f, Age - .22f);
    Radius += .63f * Entry + .063f * (1.f - FMath::Cos(Held * 2.f * PI / 1.7f));
    Width = 2.f * (Radius + Stroke + .08f);
    Angle = -(45.02f - Age * 56.25f + 60.f * Entry);
    if (Material) { Material->SetVectorParameterValue(TEXT("CueData"), FLinearColor(Radius, Stroke, Width, 0.f)); }
}

void FAssistMarkers::Update(const FMatchView& View, TConstArrayView<int> LocalSlots, TConstArrayView<FVector2D> Positions,
                            const Skirmball::FStadiumFleet* LocalFleet, float Fraction, float Seconds)
{
    const FMatchFrame& Frame = View.From;
    const bool Rewound = Seconds < PreviousSeconds;
    PreviousSeconds = Seconds;
    int Seats[CouchLimit] = {INDEX_NONE, INDEX_NONE, INDEX_NONE, INDEX_NONE};
    int Connected = 0;
    for (int Seat = 0; Seat < Frame.Players.Num(); ++Seat)
    {
        const int Slot = LocalSlots[Seat];
        if (Slot >= 0 && Slot < CouchLimit) { Seats[Slot] = Seat; ++Connected; }
    }
    if (Rewound) { Receiver.Target = INDEX_NONE; }
    for (int Slot = 0; Slot < CouchLimit; ++Slot)
    {
        const int Seat = Seats[Slot];
        if (Seat == INDEX_NONE || SeatForSlot[Slot] != Seat || Rewound)
        {
            Locks[Slot].Target = Placements[Slot].Target = INDEX_NONE;
        }
        SeatForSlot[Slot] = Seat;
        if (Seat == INDEX_NONE) { continue; }
        const auto& Gesture = Frame.Gestures[Seat];
        const bool Manual = Gesture.AimKind == FChallengerGesture::ManualAim;
        const bool Ground = Gesture.AimKind == FChallengerGesture::GroundAim;
        const auto Item = static_cast<Skirmball::ECapacity>(Frame.Equipment[Seat]);
        const float Area = Item == Skirmball::ECapacity::Grenade ? 3.8f : Item == Skirmball::ECapacity::Turret ? .88f : .72f;
        FVector2D Cursor = FVector2D(Gesture.AimPoint) * .01;
        if (!LocalFleet && (Manual || Ground) && View.To.Gestures.IsValidIndex(Seat) &&
            View.To.Gestures[Seat].AimKind == Gesture.AimKind && View.To.Equipment[Seat] == Frame.Equipment[Seat])
        {
            Cursor = FMath::Lerp(Cursor, FVector2D(View.To.Gestures[Seat].AimPoint) * .01, double(View.Fraction));
        }
        Placements[Slot].Update(Manual || Ground ? int(Item) : INDEX_NONE, Cursor, Manual ? .38f : Area, Seconds, Manual);

        int Target = Gesture.AimKind == FChallengerGesture::LockedAim ? Gesture.Target : INDEX_NONE;
        float Radius = .98f;
        FVector2D Point = FVector2D::ZeroVector;
        if (Frame.Players.IsValidIndex(Target)) { Point = Positions[Target]; }
        else if (Target >= 0)
        {
            const int Index = Frame.RobotViews.IndexOfByPredicate([Target](const FRobotAppearance& Robot) { return Robot.Id == uint32(Target); });
            if (Index == INDEX_NONE) { Target = INDEX_NONE; }
            else
            {
                Radius = RobotRadius(static_cast<Skirmball::EFleetRole>(Frame.RobotViews[Index].Role));
                Point = View.RobotPosition(Index);
                if (LocalFleet && Index < LocalFleet->Count() && uint32(LocalFleet->Unit(Index).Id) == Frame.RobotViews[Index].Id)
                {
                    const auto& Unit = LocalFleet->Unit(Index);
                    const auto Position = Unit.PreviousPosition.InterpolateTo(Unit.Position, Fraction);
                    Point = {Position.X, Position.Y};
                }
            }
        }
        for (int Earlier = 0; Target >= 0 && Earlier < Slot; ++Earlier)
        {
            if (Locks[Earlier].Target == Target) { Radius += .22f; }
        }
        Locks[Slot].Update(Target, Point, Radius, Seconds, Connected == 1);
    }
    const int Carrier = View.Ball.State.Carrier;
    int PassTo = Frame.Gestures.IsValidIndex(Carrier) ? Frame.Gestures[Carrier].Receiver : INDEX_NONE;
    if (!Frame.Players.IsValidIndex(PassTo) || PassTo == Carrier || (PassTo < Frame.HomeSize) != (Carrier < Frame.HomeSize) ||
        !Frame.Status[PassTo] || (Frame.Pose[PassTo] & 4) ||
        FVector2D::DistSquared(Positions[Carrier], Positions[PassTo]) > 11.655 * 11.655)
    {
        PassTo = INDEX_NONE;
    }
    Receiver.Update(PassTo, PassTo >= 0 ? Positions[PassTo] : FVector2D::ZeroVector, .79f, Seconds, false);
}

void FAssistMarkers::Draw(UCanvas& Canvas, FVector2D Origin, float Scale, bool Foreground) const
{
    const auto Paint = [&](const FArc& Arc)
    {
        if (Arc.Target < 0 || !Arc.Material || Arc.bForeground != Foreground) { return; }
        const FVector2D Size(Arc.Width * Scale, Arc.Width * Scale);
        const FVector2D Center = Origin + FVector2D(Arc.At.X, -Arc.At.Y) * Scale;
        const auto Corner = Center - Size * .5;
        if (Skirmball::ShouldDrawSprite(Canvas, Corner, Size, {.5,.5}, Arc.Angle))
        {
            Canvas.K2_DrawMaterial(Arc.Material, Corner, Size, {0,0}, {1,1}, Arc.Angle, {.5,.5});
        }
    };
    for (int Slot = 0; Slot < CouchLimit; ++Slot) { Paint(Placements[Slot]); Paint(Locks[Slot]); }
    Paint(Receiver);
}
