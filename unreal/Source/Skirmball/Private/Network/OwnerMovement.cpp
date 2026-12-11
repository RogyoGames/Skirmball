#include "OwnerMovement.h"
#include "../Match/SportMatch.h"
#include "../Match/SportCourt.h"

namespace
{
int16 Bearing(Skirmball::FPoint V)
{
    return FMath::RoundToInt(FMath::Atan2(V.Y, V.X) * 10000.f);
}
Skirmball::FPoint Direction(int16 Angle)
{
    return {FMath::Cos(Angle * .0001f), FMath::Sin(Angle * .0001f)};
}
uint16 Milliseconds(float Seconds)
{
    return FMath::Clamp(FMath::RoundToInt(Seconds * 1000.f), 0, 65535);
}
}

bool FOwnerMovement::NetSerialize(FArchive &Archive, UPackageMap *, bool &Success)
{
    Archive.SerializeIntPacked(Tick);
    Archive.SerializeIntPacked(Receipt);
    Archive << Position << Velocity << Facing << Sight << MoveX << MoveY << Focus << Flags;
    Archive << Boost;
    bool HasDash = DashRemaining || DashCooldown || DashWindow || DashChain || DashTravel;
    Archive.SerializeBits(&HasDash, 1);
    if (HasDash)
    {
        Archive << DashDirection << DashRemaining << DashCooldown << DashWindow << DashChain << DashTravel;
    }
    else if (Archive.IsLoading())
    {
        DashDirection = 0;
        DashRemaining = 0;
        DashCooldown = 0;
        DashWindow = 0;
        DashChain = 0;
        DashTravel = 0;
    }
    if (Flags & 64) { Archive << DashSpeed; }
    else if (Archive.IsLoading()) { DashSpeed = 1780; }
    if (Flags & 16) { Archive << RecoilDirection << RecoilRemaining << RecoilScale; }
    else if (Archive.IsLoading()) { RecoilDirection = 0; RecoilRemaining = RecoilScale = 0; }
    if (Flags & 128)
    {
        Archive << CentreJumpExit << CentreJumpSteps;
        const int32 Exit = FMath::Abs(int32(CentreJumpExit));
        const int32 Clearance = FMath::RoundToInt(Skirmball::FSportCourt::ReturnPropulsorExitClearance * 100.f);
        const int32 MaxExit = FMath::RoundToInt(Skirmball::FSportCourt::RestartRadius() * 100.f) + Clearance;
        if (CentreJumpSteps == 0 || CentreJumpSteps > Skirmball::FCentreJump::Duration || Exit <= Clearance ||
            Exit > MaxExit)
        {
            Archive.SetError();
        }
    }
    else if (Archive.IsLoading())
    {
        CentreJumpExit = 0;
        CentreJumpSteps = 0;
    }
    Archive << Cover;
    if (Cover >= 0)
    {
        Archive << CoverSide << CoverExit << CoverStation << Exposure;
    }
    else if (Archive.IsLoading())
    {
        CoverSide = 0;
        CoverExit = 0;
        CoverStation = 0;
        Exposure = 0;
    }
    Success = !Archive.IsError();
    return Success;
}

void FOwnerMovement::Capture(uint32 At, uint32 Sequence, const Skirmball::FChallenger &Body, bool HasBall,
                             bool Finished)
{
    Tick = At;
    Receipt = Sequence;
    Position = {FMath::RoundToInt(Body.Position.X * 1000.f), FMath::RoundToInt(Body.Position.Y * 1000.f)};
    Velocity = {FMath::RoundToInt(Body.Velocity.X * 100.f), FMath::RoundToInt(Body.Velocity.Y * 100.f)};
    Facing = Bearing(Body.Facing);
    Sight = Bearing(Body.Sight);
    DashDirection = Bearing(Body.DashDirection);
    Cover = Body.Cover;
    CoverSide = Body.CoverSide;
    CoverExit = Body.CoverExit;
    CoverStation = FMath::RoundToInt(Body.CoverStation * 100.f);
    Exposure = FMath::RoundToInt(Body.Exposure * 255.f);
    DashChain = Body.DashChain;
    DashRemaining = Milliseconds(Body.DashSeconds);
    DashSpeed = FMath::RoundToInt(Body.DashSpeed * 100.f);
    DashCooldown = Milliseconds(Body.DashCooldown);
    DashWindow = Milliseconds(Body.DashWindow);
    DashTravel = FMath::RoundToInt(Body.DashTravel * 1000.f);
    Boost = Milliseconds(Body.Personal.BoostSeconds);
    RecoilRemaining = Milliseconds(Body.Recoil.Remaining);
    RecoilDirection = Bearing(Body.Recoil.Axis);
    RecoilScale = FMath::Clamp(FMath::RoundToInt(Body.Recoil.Scale * 256.f), 0, 65535);
    CentreJumpExit = Body.CentreJump.ExitCentimetres;
    CentreJumpSteps = Body.CentreJump.StepsLeft;
    Focus = Body.Focus;
    MoveX = FMath::RoundToInt(Body.LastMove.X * 127.f);
    MoveY = FMath::RoundToInt(Body.LastMove.Y * 127.f);
    Flags = (HasBall ? 1 : 0) | (Body.Health && !Body.bInLocker && !Finished ? 2 : 0) | (Body.bPeeking ? 4 : 0) |
            (Body.bGuard ? 8 : 0) | (RecoilRemaining ? 16 : 0) | (Body.Team ? 32 : 0) |
            (DashRemaining && DashSpeed != 1780 ? 64 : 0) | (CentreJumpSteps ? 128 : 0);
}

void FOwnerMovement::Restore(Skirmball::FChallenger &Body) const
{
    Body.Position = {Position.X * .001f, Position.Y * .001f};
    Body.Velocity = {Velocity.X * .01f, Velocity.Y * .01f};
    Body.Facing = Direction(Facing);
    Body.Sight = Direction(Sight);
    Body.DashDirection = Direction(DashDirection);
    Body.Cover = Cover;
    Body.CoverSide = CoverSide;
    Body.CoverExit = CoverExit;
    Body.CoverStation = CoverStation * .01f;
    Body.Exposure = Exposure / 255.f;
    Body.DashChain = DashChain;
    Body.Team = (Flags & 32) ? 1 : 0;
    Body.DashSeconds = DashRemaining * .001f;
    Body.DashSpeed = DashSpeed * .01f;
    Body.DashCooldown = DashCooldown * .001f;
    Body.DashWindow = DashWindow * .001f;
    Body.DashTravel = DashTravel * .001f;
    Body.Personal.BoostSeconds = Boost * .001f;
    Body.Recoil.Remaining = RecoilRemaining * .001f;
    Body.Recoil.Scale = RecoilScale / 256.f;
    Body.Recoil.Axis = Direction(RecoilDirection);
    Body.CentreJump = {CentreJumpExit, CentreJumpSteps};
    Body.Focus = Focus;
    Body.LastMove = {MoveX / 127.f, MoveY / 127.f};
    Body.bPeeking = (Flags & 4) != 0;
    Body.bGuard = (Flags & 8) != 0;
}
