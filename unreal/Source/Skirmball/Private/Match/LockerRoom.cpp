#include "LockerRoom.h"

namespace Skirmball
{
void FLoadout::Cycle(int Direction)
{
    Selected = (Selected + (Direction < 0 ? Count - 1 : 1)) % Count;
}

bool FLoadout::Buy(ECapacity Offer)
{
    const int Price = Offer == ECapacity::Pistol ? 2 : Offer == ECapacity::Heal || Offer == ECapacity::Boost ? 3 :
                      Offer == ECapacity::Rifle || Offer == ECapacity::Grenade ? 4 : 5;
    if (Money < Price || Count >= static_cast<int>(Items.size())) { return false; }
    if (std::find(Items.begin(), Items.begin() + Count, Offer) != Items.begin() + Count) { return false; }
    Items[Count] = Offer;
    Selected = Count++;
    Money -= Price;
    return true;
}

FPoint FLockerRoom::Station(int Index) const
{
    const int Owner = Index / 2;
    const float Y = Size == 2 ? .45f : Owner < 2 ? .28f : .73f;
    return {(Owner % 2 == 0 ? -1.f : 1.f) * (Width() / 2.f - 1.71f),
            Height() * (.5f - Y) - (Index % 2 - .5f) * 2.385f};
}

FPoint FLockerRoom::Walk(FPoint Point) const
{
    Point.X = std::clamp(Point.X, -Width() * .5f + .5f, Width() * .5f - .5f);
    Point.Y = std::clamp(Point.Y, -Height() * .5f + .5f, Height() * .5f - .5f);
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

bool FLockerRoom::Buy(int Owner, FPoint Position, FLoadout& Kit)
{
    for (int I = Owner * 2; I < Owner * 2 + 2; ++I)
    {
        if ((Station(I) - Position).LengthSquared() < 3.24f && !(Sold & (1u << I)) &&
            Kit.Buy(static_cast<ECapacity>((Rotation * 2 + I + 2) % 10)))
        {
            Sold |= 1u << I;
            return true;
        }
    }
    return false;
}
}
