#include "ArenaGameMode.h"
#include "SportCourt.h"
#include "../Network/MatchController.h"
#include "../Network/SportLocalPlayer.h"
#include "Engine/GameInstance.h"

namespace
{
USportLocalPlayer* LocalSlot(const AArenaGameMode& Mode, int Slot)
{
    const auto& Players = Mode.GetGameInstance()->GetLocalPlayers();
    return Slot >= 0 && Slot < 4 && Players.IsValidIndex(Slot) ? Cast<USportLocalPlayer>(Players[Slot]) : nullptr;
}

Skirmball::FPoint Follow(const Skirmball::FSportMatch& Match, int Seat, int Driver)
{
    using namespace Skirmball;
    const auto& Body = Match.Player(Seat);
    const auto& Pilot = Match.Player(Driver);
    const int Gate = 4 + Body.Team;
    if (Body.bInLocker && (!Pilot.bInLocker || Body.Team != Pilot.Team))
    {
        return Match.Room(Body.Team).ExitDirection(Body.Position);
    }
    FPoint Target = Pilot.Position;
    if (Pilot.bInLocker && !Body.bInLocker)
    {
        if (Body.Team != Pilot.Team)
        {
            const int OtherGate = 4 + Pilot.Team;
            Target = FSportCourt::Gate(OtherGate) + FSportCourt::Inward(OtherGate) * 2.f;
        }
        else
        {
            const FPoint Door = FSportCourt::Gate(Gate);
            Target = Door + FSportCourt::Inward(Gate) * ((Body.Position - Door).LengthSquared() > 6.25f ? 1.f : -1.f);
        }
    }
    const FPoint Delta = Target - Body.Position;
    if (Delta.LengthSquared() < .64f) { return {}; }
    return Body.bInLocker ? Delta.Normalized() : FSportCourt::SteerAroundCover(Body.Position, Target);
}
}

bool AArenaGameMode::CouchSlotActive(int Slot) const
{
    const auto* Player = LocalSlot(*this, Slot);
    return Player && Player->bCouchActive;
}

bool AArenaGameMode::CouchSlotSimulated(int Slot) const
{
    const auto* Player = LocalSlot(*this, Slot);
    return Player && Player->bCouchActive && Player->bSimulatedSeat;
}

int AArenaGameMode::PrimaryCouchSlot() const
{
    int First = INDEX_NONE;
    for (int Slot = 0; Slot < 4; ++Slot)
    {
        if (!CouchSlotActive(Slot)) { continue; }
        if (!CouchSlotSimulated(Slot)) { return Slot; }
        if (First == INDEX_NONE) { First = Slot; }
    }
    return First;
}

int AArenaGameMode::CouchDriver() const
{
    return CouchSlotSimulated(SelectedDriver) ? SelectedDriver : PrimaryCouchSlot();
}

int AArenaGameMode::LocalControlSeat(const AMatchController& Controller) const
{
    const ULocalPlayer* Local = Controller.GetLocalPlayer();
    const int Primary = PrimaryCouchSlot();
    if (!Local || Primary < 0) { return Controller.GetSeat(); }
    const int Source = CouchSlotSimulated(Primary) ? 0 : Primary;
    return Local->GetIndexInGameInstance() == Source ? Setup.LocalSeat(CouchDriver()) : Controller.GetSeat();
}

FString AArenaGameMode::CouchInputSource(int Slot) const
{
    const auto* Player = LocalSlot(*this, Slot);
    if (!Player || !Player->bCouchActive) { return TEXT("IA de l’équipe"); }
    if (Player->bPadMissing) { return TEXT("Manette absente"); }
    const bool Driver = Slot == CouchDriver();
    if (Player->bSimulatedSeat)
    {
        if (Driver) { return TEXT("Simulation · pilotée"); }
        return (GatherMask & (1u << Slot)) ? TEXT("Regroupement") : TEXT("Simulation");
    }
    if (Player->MatchPad.IsValid()) { return Driver ? TEXT("Manette · pilote") : TEXT("Manette"); }
    return Driver ? TEXT("Clavier · pilote") : TEXT("Clavier / souris");
}

void AArenaGameMode::CycleCouchDriver()
{
    const int Primary = PrimaryCouchSlot(), Current = CouchDriver();
    for (int Offset = 1; Offset <= 4; ++Offset)
    {
        const int Next = (Current + Offset) % 4;
        if (Next == Primary || CouchSlotSimulated(Next)) { SelectedDriver = Next; return; }
    }
}

void AArenaGameMode::AddCouchSeat()
{
    if (GetNetMode() != NM_Standalone || !CanAddCouchSeat()) { return; }
    for (int Slot = 0; Slot < 4; ++Slot)
    {
        if (const auto* Player = LocalSlot(*this, Slot); Player && Player->bCouchActive) { continue; }
        USportLocalPlayer* Player = LocalSlot(*this, Slot);
        if (!Player)
        {
            FString Error;
            Player = Cast<USportLocalPlayer>(GetGameInstance()->CreateLocalPlayer(-1, Error, true));
        }
        if (!Player) { return; }
        Player->bSimulatedSeat = Slot > 0;
        Player->bCouchActive = true;
        Player->bPadMissing = false;
        Player->MatchPad = INPUTDEVICEID_NONE;
        bExhibition = false;
        SetCouchDirection(Slot, {});
        AssignLocalSeats();
        RefreshControllerPause();
        return;
    }
}

void AArenaGameMode::ToggleCouchSeat(int Slot)
{
    auto* Player = LocalSlot(*this, Slot);
    if (GetNetMode() != NM_Standalone || !Player) { return; }
    Player->bCouchActive = !Player->bCouchActive;
    if (Player->bCouchActive) { bExhibition = false; }
    SetCouchDirection(Slot, {});
    AssignLocalSeats();
    RefreshControllerPause();
}

bool AArenaGameMode::CanSwitchCouchTeam(int Slot) const
{
    return CouchSlotActive(Slot) && Setup.CanChangeTeam(Slot, ActiveLocalMask());
}

void AArenaGameMode::SwitchCouchTeam(int Slot)
{
    if (GetNetMode() == NM_Standalone && CanSwitchCouchTeam(Slot) && Setup.ChangeTeam(Slot, ActiveLocalMask()))
    {
        SetCouchDirection(Slot, {});
        AssignLocalSeats();
    }
}

bool AArenaGameMode::CanApproachLocker() const
{
    const int Driver = CouchDriver();
    if (Driver < 0) { return false; }
    const int Seat = Setup.LocalSeat(Driver);
    return !Match.Player(Seat).IsDown() && Match.Ball().Carrier != Seat;
}

void AArenaGameMode::ApproachLocker()
{
    if (GetNetMode() == NM_Standalone && CanApproachLocker()) { Match.SetLockerApproach(Setup.LocalSeat(CouchDriver())); }
}

Skirmball::FPoint AArenaGameMode::CouchDirection(int Slot) const
{
    return Slot >= 0 && Slot < 4 ? CouchDirections[Slot] : Skirmball::FPoint{};
}

void AArenaGameMode::SetCouchDirection(int Slot, Skirmball::FPoint Direction)
{
    if (Slot >= 0 && Slot < 4)
    {
        GatherMask &= ~(1u << Slot);
        CouchDirections[Slot] = Direction.Limited();
    }
}

void AArenaGameMode::StopCouchSeats()
{
    CouchDirections = {};
    GatherMask = 0;
}

void AArenaGameMode::GatherCouchSeats()
{
    StopCouchSeats();
    const int Driver = CouchDriver();
    for (int Slot = 0; Slot < 4; ++Slot)
    {
        if (Slot != Driver && CouchSlotSimulated(Slot)) { GatherMask |= 1u << Slot; }
    }
}

void AArenaGameMode::RouteCouchCommands(std::array<Skirmball::FSeatCommand, Skirmball::FSportMatch::MaxPlayers>& Commands)
{
    const int Primary = PrimaryCouchSlot(), Driver = CouchDriver();
    if (Primary < 0 || Driver < 0) { return; }
    auto PilotInput = Commands[Setup.LocalSeat(Primary)];
    if (Primary != 0 && CouchSlotSimulated(Primary))
    {
        if (const auto* Keyboard = LocalSlot(*this, 0))
        {
            if (auto* Controller = Cast<AMatchController>(Keyboard->PlayerController))
            {
                const auto Input = Controller->Consume();
                PilotInput = {{Input.X / 127.f, Input.Y / 127.f}, {Input.AimX / 127.f, Input.AimY / 127.f},
                    Input.Held, Input.Pressed, Input.Released, Input.Receiver, Input.Focus, Input.FocusPressed};
            }
        }
    }
    for (int Slot = 0; Slot < 4; ++Slot)
    {
        if (!CouchSlotSimulated(Slot) || Slot == Driver) { continue; }
        const int Seat = Setup.LocalSeat(Slot);
        if (GatherMask & (1u << Slot)) { CouchDirections[Slot] = Follow(Match, Seat, Setup.LocalSeat(Driver)); }
        Commands[Seat] = {};
        Commands[Seat].Move = CouchDirections[Slot];
    }
    if (Primary != Driver)
    {
        Commands[Setup.LocalSeat(Primary)] = {};
    }
    Commands[Setup.LocalSeat(Driver)] = PilotInput;
}
