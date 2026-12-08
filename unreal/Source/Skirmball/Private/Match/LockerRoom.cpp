#include "LockerRoom.h"

namespace Skirmball
{
void FLoadout::Cycle(int Direction)
{
    Selected = (Selected + (Direction < 0 ? Count - 1 : 1)) % Count;
}

int FLoadout::Price(ECapacity Item)
{
    switch (Item)
    {
        case ECapacity::Pistol: return 2;
        case ECapacity::Heal:
        case ECapacity::Boost: return 3;
        case ECapacity::Rifle:
        case ECapacity::Grenade: return 4;
        default: return 5;
    }
}

bool FLoadout::ReplaceStarting(ECapacity Offer)
{
    if (Offer == Active()) { return false; }
    const auto End = Items.begin() + Count;
    const auto Existing = std::find(Items.begin(), End, Offer);
    if (Existing != End)
    {
        std::swap(*Existing, Items[Selected]);
        return true;
    }
    const int Cost = Price(Offer) - Price(Active());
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
    if (Count >= 3) { return false; }
    int BestPrice = Money + 1;
    ECapacity Best = ECapacity::Pistol;
    for (int I = 0; I <= static_cast<int>(ECapacity::Sniper); ++I)
    {
        const auto Candidate = static_cast<ECapacity>(I);
        if (Price(Candidate) < BestPrice && std::find(Items.begin(), Items.begin() + Count, Candidate) == Items.begin() + Count)
        {
            Best = Candidate;
            BestPrice = Price(Candidate);
        }
    }
    if (BestPrice > Money) { return false; }
    Money -= BestPrice;
    Items[Count] = Best;
    Selected = Count++;
    return true;
}

bool FLoadout::Buy(ECapacity Offer)
{
    const int Cost = Price(Offer);
    if (Money < Cost) { return false; }
    if (std::find(Items.begin(), Items.begin() + Count, Offer) != Items.begin() + Count) { return false; }
    Items[Selected] = Offer;
    Money -= Cost;
    return true;
}

FPoint FLockerRoom::Station(int Index) const
{
    const int Owner = Index / 2;
    const float Y = Size <= 2 ? .45f : Owner < 2 ? .28f : .73f;
    return {(Owner % 2 == 0 ? -1.f : 1.f) * (Width() / 2.f - 1.71f),
            Height() * (.5f - Y) - (Index % 2 - .5f) * 2.385f};
}

FPoint FLockerRoom::Walk(FPoint Point) const
{
    Point.X = std::clamp(Point.X, -Width() * .5f + .75f, Width() * .5f - .75f);
    Point.Y = std::clamp(Point.Y, -Height() * .5f + .42f, Height() * .5f - .8f);
    for (int I = 0; I < Size * 2; ++I)
    {
        const FPoint Counter = Station(I);
        const FPoint Delta = Point - Counter;
        if (std::abs(Delta.X) < 1.07f && std::abs(Delta.Y) < 1.13f)
        {
            Point.X = Counter.X + std::copysign(1.07f, Delta.X);
        }
    }
    return Point;
}

int FLockerRoom::Nearest(FPoint Position) const
{
    for (int I = 0; I < Size*2; ++I)
    {
        if ((Station(I) - Position).LengthSquared() < 3.5f) { return I; }
    }
    return -1;
}

bool FLockerRoom::Buy(int Owner, FPoint Position, FLoadout& Kit)
{
    const int Index = Nearest(Position);
    if (Index < 0 || Index/2 != Owner || (Sold & (1u << Index)) || !Kit.Buy(Offer(Index))) { return false; }
    Sold |= 1u << Index;
    return true;
}
}
