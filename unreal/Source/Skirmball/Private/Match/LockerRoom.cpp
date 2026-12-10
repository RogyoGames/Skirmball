#include "LockerRoom.h"
#include "SportCourt.h"

namespace Skirmball
{
void FLoadout::Cycle(int Direction)
{
    Selected = (Selected + (Direction > 0) - (Direction < 0) + Count) % Count;
}

bool FLoadout::Equip(ECapacity Offer, bool Starting)
{
    if (Offer == Active()) { return false; }
    const auto End = Items.begin() + Count;
    const auto Existing = std::find(Items.begin(), End, Offer);
    if (Existing != End)
    {
        std::swap(*Existing, Items[Selected]);
        return true;
    }
    const int Cost = Starting ? 0 : CapacityPrice;
    if (Money < Cost) { return false; }
    Money -= Cost;
    Items[Selected] = Offer;
    return true;
}

bool FLoadout::RemoveStartingSlot()
{
    if (Count <= 1) { return false; }
    Money += Price(Active());
    std::move(Items.begin() + Selected + 1, Items.begin() + Count, Items.begin() + Selected);
    --Count;
    Selected = std::min(Selected, Count - 1);
    return true;
}

bool FLoadout::AddStartingSlot()
{
    if (Count >= static_cast<int>(Items.size()) || Money < CapacityPrice) { return false; }
    const auto End = Items.begin() + Count;
    for (int I = 0; I <= static_cast<int>(ECapacity::Sniper); ++I)
    {
        const auto Candidate = static_cast<ECapacity>(I);
        if (std::find(Items.begin(), End, Candidate) == End)
        {
            Money -= CapacityPrice;
            Items[Count] = Candidate;
            Selected = Count++;
            return true;
        }
    }
    return false;
}

namespace
{
struct FLockerPlan
{
    float Width, Height, CentreDepth;
    FPoint Outline[14];
    FPoint Stations[8];
    int StationCount;
};
#include "LockerPlans.inl"
}

FLockerRoom::FLockerRoom(int TeamSize, int Team)
    : Size(std::clamp(TeamSize, 1, 4)), PlanIndex((Size > 2 ? 2 : 0) + Team),
      Door(FSportCourt::Gate(4 + Team)), Inward(FSportCourt::Inward(4 + Team)), Across{-Inward.Y, Inward.X}
{
}

float FLockerRoom::Width() const { return LockerPlans[PlanIndex].Width; }
float FLockerRoom::Height() const { return LockerPlans[PlanIndex].Height; }
FPoint FLockerRoom::Centre() const { return ToWorld({0, LockerPlans[PlanIndex].CentreDepth}); }
FPoint FLockerRoom::ToWorld(FPoint Local) const { return Door + Across * Local.X - Inward * Local.Y; }

FPoint FLockerRoom::ToLocal(FPoint World) const
{
    const FPoint Offset = World - Door;
    return {Offset.Dot(Across), -Offset.Dot(Inward)};
}

FPoint FLockerRoom::ExitDirection(FPoint Position) const
{
    const FPoint Local = ToLocal(Position);
    return UnitDirection(ToWorld({0, std::abs(Local.X) > .65f ? Local.Y : -2.f}) - Position, Inward);
}

FPoint FLockerRoom::Station(int Index) const
{
    return ToWorld(LockerPlans[PlanIndex].Stations[Index]);
}

FPoint FLockerRoom::Walk(FPoint World) const
{
    FPoint Local = ToLocal(World);
    const auto& Plan = LockerPlans[PlanIndex];
    // The final segment closes the drawing across the open entrance. Only the other segments collide.
    for (int Pass = 0; Pass < 2; ++Pass)
    {
        for (int I = 1; I < 14; ++I)
        {
            const FPoint Start = Plan.Outline[I - 1];
            const FPoint Edge = Plan.Outline[I] - Start;
            const float Fraction = std::clamp((Local - Start).Dot(Edge) / std::max(.000001f, Edge.LengthSquared()), 0.f, 1.f);
            const FPoint Delta = Local - (Start + Edge * Fraction);
            const float Squared = Delta.LengthSquared();
            if (Squared < .49f * .49f)
            {
                Local = Local + UnitDirection(Delta, {-Edge.Y, Edge.X}) * (.49f - std::sqrt(Squared));
            }
        }
    }

    for (int I = 0; I < Plan.StationCount; ++I)
    {
        const FPoint Delta = Local - Plan.Stations[I];
        const float X = 1.07f - std::abs(Delta.X);
        const float Y = 1.13f - std::abs(Delta.Y);
        if (X > 0 && Y > 0)
        {
            if (X < Y) { Local.X += Delta.X < 0.f ? -X : X; }
            else { Local.Y += Delta.Y < 0.f ? -Y : Y; }
        }
    }
    return ToWorld(Local);
}

int FLockerRoom::Nearest(FPoint Position) const
{
    for (int I = 0; I < Size*2; ++I)
    {
        if ((Station(I) - Position).LengthSquared() < 3.5f) { return I; }
    }
    return -1;
}

int FLockerRoom::OfferInReach(int Owner, FPoint Position, FPoint Facing) const
{
    if (Owner < 0 || Owner >= Size) { return -1; }
    for (int I = Owner * 2; I < Owner * 2 + 2; ++I)
    {
        const FPoint Delta = Station(I) - Position;
        if (Delta.LengthSquared() < 3.5f && Facing.Dot(UnitDirection(Delta, Facing)) > .35f) { return I; }
    }
    return -1;
}

bool FLockerRoom::Buy(int Owner, FPoint Position, FPoint Facing, FLoadout& Kit)
{
    const int StationIndex = OfferInReach(Owner, Position, Facing);
    if (StationIndex < 0) { return false; }
    const ECapacity Item = Offer(StationIndex);
    if ((Sold & (1u << StationIndex)) || Kit.Contains(Item) || !Kit.Buy(Item)) { return false; }
    Sold |= 1u << StationIndex;
    return true;
}
}
