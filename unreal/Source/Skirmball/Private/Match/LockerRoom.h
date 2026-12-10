#pragma once
#include "ArenaGeometry.h"
#include <array>
#include <cstdint>

namespace Skirmball
{
enum class ECapacity : uint8_t { Rifle, Grenade, Turret, Pistol, Drone, Shield, Reflector, Heal, Boost, Sniper };

class FLoadout
{
public:
    ECapacity Active() const { return Items[Selected]; }
    static constexpr int StartingBudget = 15;
    static constexpr int CapacityPrice = 5;
    static constexpr int Price(ECapacity) { return CapacityPrice; }
    int Slots() const { return Count; }
    int Selection() const { return Selected; }
    ECapacity Item(int Slot) const { return Items[Slot]; }
    void Select(int Slot) { if (Slot >= 0 && Slot < Count) { Selected = Slot; } }
    bool ReplaceStarting(ECapacity Item) { return Equip(Item, true); }
    bool AddStartingSlot();
    bool RemoveStartingSlot();
    void Cycle(int Direction);
    bool Contains(ECapacity Item) const { return std::find(Items.begin(), Items.begin() + Count, Item) != Items.begin() + Count; }
    bool Buy(ECapacity Offer) { return Equip(Offer, false); }
    int Credits() const { return Money; }
private:
    std::array<ECapacity, 3> Items {ECapacity::Rifle, ECapacity::Grenade, ECapacity::Heal};
    int Count = 3;
    int Selected = 0;
    int Money = StartingBudget - 3 * CapacityPrice;
    bool Equip(ECapacity Offer, bool Starting);
};

class FLockerRoom
{
public:
    explicit FLockerRoom(int TeamSize = 2, int Team = 0);
    float Width() const;
    float Height() const;
    FPoint Centre() const;
    FPoint ToWorld(FPoint Local) const;
    FPoint ToLocal(FPoint World) const;
    FPoint ExitDirection(FPoint Position) const;
    FPoint Walk(FPoint Position) const;
    FPoint Station(int Index) const;
    int Nearest(FPoint Position) const;
    int OfferInReach(int Owner, FPoint Position, FPoint Facing) const;
    static ECapacity OfferAt(int Cycle, int Index) { return static_cast<ECapacity>((Cycle * 2 + Index + 2) % 10); }
    ECapacity Offer(int Index) const { return OfferAt(StockCycle(), Index); }
    bool Buy(int Owner, FPoint Position, FPoint Facing, FLoadout& Kit);
    uint8_t SoldMask() const { return Sold; }
    uint8_t StockCycle() const { return static_cast<uint8_t>(Rotation % 5); }
    void Refresh() { ++Rotation; Sold = 0; }
private:
    int Size;
    int PlanIndex;
    FPoint Door;
    FPoint Inward;
    FPoint Across;
    int Rotation = 0;
    uint8_t Sold = 0;
};
}
