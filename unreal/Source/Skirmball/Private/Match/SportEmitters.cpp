#include "SportMatch.h"
#include "SportCourt.h"

namespace Skirmball
{
void FSportMatch::UseEmitter(int Seat, const FSeatCommand &Input, bool FireEdge)
{
    auto &Player = Players[Seat];
    const bool Mobile = Player.Kit.Active() == ECapacity::Drone;
    int Index = 0;
    while (Index < EmitterCount && (Emitters[Index].Owner != Seat || Emitters[Index].bMobile != Mobile))
    {
        ++Index;
    }
    const auto Deploy = [&](FPoint Position) {
        if (Index == EmitterCount)
        {
            ++EmitterCount;
        }
        auto &Unit = Emitters[Index];
        Unit = {};
        Unit.Owner = Seat;
        Unit.bMobile = Mobile;
        Unit.PreviousPosition = Unit.Position = Position;
    };
    if (Mobile && Input.FocusPressed)
    {
        if (Index == EmitterCount)
        {
            Deploy(Player.Position);
        }
        else
        {
            auto &Unit = Emitters[Index];
            Unit.bOffensive = !Unit.bOffensive;
            if (Unit.bOffensive)
            {
                Unit.Order = Player.Position + Player.Sight * 4.f;
            }
        }
    }
    if (!FireEdge || Player.WeaponAge < .42f || (Player.Cover >= 0 && !Player.bPeeking))
    {
        return;
    }
    Player.WeaponAge = 0;
    Player.WeaponTick = TickNumber;
    if (Mobile && Index < EmitterCount)
    {
        Emitters[Index].bOffensive = true;
        Emitters[Index].Order = FSportCourt::Constrain(Player.Position + Player.Sight * 5.f, .5f);
        return;
    }
    Deploy(FSportCourt::Constrain(Player.Position + Player.Sight * (Mobile ? 1.6f : 3.2f), .4f));
}

void FSportMatch::AdvanceEmitters()
{
    for (int I = EmitterCount - 1; I >= 0; --I)
    {
        auto &Unit = Emitters[I];
        const auto &Owner = Players[Unit.Owner];
        if (Owner.IsDown() || (!Unit.bMobile && Unit.Age > 14.f))
        {
            std::move(Emitters.begin() + I + 1, Emitters.begin() + EmitterCount, Emitters.begin() + I);
            --EmitterCount;
            continue;
        }
        Unit.PreviousPosition = Unit.Position;
        Unit.Cooldown -= RuleSeconds;
        Unit.Age += RuleSeconds;
        if (Unit.bMobile)
        {
            const FPoint Follow = Owner.bInLocker ? Unit.Position : Owner.Position - Owner.Facing * 1.6f;
            Unit.Position =
                Unit.Position + ((Unit.bOffensive ? Unit.Order : Follow) - Unit.Position) * (4.f * RuleSeconds);
        }
        FPoint Target;
        if (Unit.Cooldown > 0 || ClosestEnemy(Owner.Team, Unit.Position, 10.f, Target) < 0 ||
            FSportCourt::Blocked(Unit.Position, Target))
        {
            continue;
        }
        const auto Ray = Target - Unit.Position;
        const float Length = std::sqrt(Ray.LengthSquared());
        const auto Heading = Length > .00001f ? Ray * (1.f / Length) : FPoint{1, 0};
        Fire(Unit.Position, Heading * 13.f, Owner.Team, 1, .85f, Unit.bMobile ? 5 : 8, .14f);
        Unit.Heading = Length > .00001f ? Heading : FPoint{0, 1};
        Unit.Cooldown = .70f;
    }
}
} // namespace Skirmball
