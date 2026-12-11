#include "MatchState.h"
#include "SnapshotProbe.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "Misc/CommandLine.h"
#include "Misc/App.h"

#include "../Match/SportMatch.h"
#include "../Match/SportCourt.h"
#include "Net/UnrealNetwork.h"

namespace
{
FIntPoint Centimeters(Skirmball::FPoint Position)
{
    return {FMath::RoundToInt(Position.X * 100.f), FMath::RoundToInt(Position.Y * 100.f)};
}
}

AMatchState::AMatchState()
{
    SetNetUpdateFrequency(60.f);
    SetMinNetUpdateFrequency(60.f);
}

void AMatchState::RecordPreviousBall(uint32 NextTick)
{
    if (Frame.Tick + 1 != NextTick || Frame.Players.IsEmpty())
    {
        Frame.BallHistory.Reset();
        Frame.BallPhaseSamples.Reset();
        bKeepNextBallSample = false;
        return;
    }
    while (!Frame.BallPhaseSamples.IsEmpty() && NextTick - Frame.BallPhaseSamples[0].Tick > FMatchFrame::PhaseHistoryTicks)
    {
        Frame.BallPhaseSamples.RemoveAt(0, 1, EAllowShrinking::No);
    }
    if (Frame.BallHistory.Num() == FMatchFrame::PreviousBallTicks)
    {
        const auto& Oldest = Frame.BallHistory[0];
        const bool EndsPhase = !Oldest.SamePhase(Frame.BallHistory[1]);
        // Keep the last sample of the old phase and the first sample of the new one.
        if (bKeepNextBallSample || EndsPhase)
        {
            Frame.BallPhaseSamples.Add({Frame.Tick - FMatchFrame::PreviousBallTicks, Oldest});
        }
        bKeepNextBallSample = EndsPhase;
        Frame.BallHistory.RemoveAt(0, 1, EAllowShrinking::No);
    }
    Frame.BallHistory.Add(Frame.CurrentBall());
}

void AMatchState::Capture(const Skirmball::FSportMatch& Match)
{
    Frame.Cues.Reset();
    auto AddCue = [&](uint8 Kind, Skirmball::FPoint At, float Radius, uint32 Born, uint8 Value)
    {
        auto& Cue = Frame.Cues.AddDefaulted_GetRef();
        Cue.At = Centimeters(At);
        Cue.Radius = FMath::RoundToInt(Radius * 100.f);
        Cue.Born = static_cast<uint16>(Born);
        Cue.Value = Value;
        Cue.Kind = Kind;
    };
    for (int I = 0; I < Match.NumEffects(); ++I)
    {
        const auto& E = Match.Effect(I);
        using Effect = Skirmball::FCourtEffect;
        uint8 Kind = FCourtCue::Impact;
        switch (E.Kind)
        {
        case Effect::Blast: Kind = FCourtCue::Blast; break;
        case Effect::CriticalImpact: Kind = FCourtCue::CriticalImpact; break;
        case Effect::ArtilleryLanding: Kind = FCourtCue::ArtilleryLanding; break;
        case Effect::SurfaceContact: Kind = FCourtCue::SurfaceContact; break;
        default: break;
        }
        AddCue(Kind, E.Position, E.Radius, E.Tick, E.Value);
        if (E.Kind == Effect::SurfaceContact) { Frame.Cues.Last().SurfaceTeam = E.Team; }
    }
    for (int I = 0; I < Match.NumPlayers(); ++I)
    {
        const auto& P = Match.Player(I);
        if (Match.ElapsedSeconds() - P.LastRecoveryTime < .32f)
        {
            AddCue(FCourtCue::Recovery, P.LastRecoveryStation, 0.f, P.RecoveryTick, I);
        }
    }
    for (int I = 0; I < Match.NumWarnings(); ++I)
    {
        const auto& W = Match.Warning(I);
        AddCue(W.bArtillery ? FCourtCue::ArtilleryWarning : FCourtCue::Warning, W.Center, W.Radius,
               Match.Tick() - FMath::RoundToInt((W.Duration - W.Delay) * 60.f), W.Port);
        if (W.bArtillery)
        {
            Frame.Cues.Last().Origin = Centimeters(W.Origin);
            Frame.Cues.Last().DurationMs = FMath::Max(1, FMath::RoundToInt(W.Duration * 1000.f));
        }
    }
    for (int I = 0; I < Match.Fleet().DirtCount(); ++I)
    {
        const auto& Mark = Match.Fleet().Dirt(I);
        const float Age = Match.ElapsedSeconds() - Mark.Created;
        AddCue(FCourtCue::Wreck, Mark.Position, 0.f, Match.Tick() - FMath::RoundToInt(Age * 60.f),
               static_cast<uint8>(Mark.Role) | (Age >= 2.f ? 8 : 0));
        auto& Cue = Frame.Cues.Last();
        Cue.WreckId = Mark.RobotId;
        Cue.Radius = static_cast<uint16>(FMath::RoundToInt(Mark.Bearing * (65536.f / (2.f * PI))));
        Cue.Cleaning = FMath::RoundToInt(FMath::Clamp(Mark.Cleaning / Skirmball::FWreckMark::WipeSeconds, 0.f, 1.f) * 255.f);
        if (Cue.HasWreckAnimation()) { Cue.WreckImpact = Centimeters(Mark.Impact); }
    }
    Frame.Emitters.SetNum(Match.NumEmitters());
    for (int I = 0; I < Match.NumEmitters(); ++I)
    {
        const auto& E = Match.Emitter(I);
        auto& View = Frame.Emitters[I];
        View.At = Centimeters(E.Position);
        View.Born = static_cast<uint16>(Match.Tick() - FMath::RoundToInt(E.Age * 60.f));
        View.Owner = E.Owner;
        View.Flags = (E.bMobile ? 1 : 0) | (E.bOffensive ? 2 : 0) | (E.bReleased ? 4 : 0);
        View.Flight = E.IsDeployed() ? 255 : FMath::Min(254, FMath::RoundToInt(E.Flight * 255.f));
        View.Settling = FMath::RoundToInt(FMath::Min(E.DeployAge, 1.f) * 255.f);
        View.Direction = static_cast<uint8>(FMath::RoundToInt(FMath::Atan2(E.Heading.Y, E.Heading.X) * (256.f / (2.f * PI))));
        View.Cooldown = FMath::RoundToInt(FMath::Clamp(E.Cooldown, 0.f, 1.f) * 255.f);
    }
#if !UE_BUILD_SHIPPING
    static const bool Review = FParse::Param(FCommandLine::Get(), TEXT("SkirmballHealingReview"));
    if (Review && (Frame.Tick == 0 || !Frame.Gestures.IsValidIndex(0) ||
        bool(Frame.Gestures[0].Effects & 16) != Match.Player(0).Personal.Healing))
    {
        UE_LOG(LogTemp, Display, TEXT("Skirmball healing tick=%u active=%d"), Match.Tick(), int(Match.Player(0).Personal.Healing));
    }
#endif
    if (GetNetMode() != NM_Standalone && Frame.Tick != Match.Tick())
    {
        RecordPreviousBall(Match.Tick());
#if UE_SERVER && !UE_BUILD_SHIPPING
        // Compare normal actor scheduling with offering each fresh referee step to the net driver.
        // Replication still observes the channel's budget and coalesces multiple steps in one engine frame.
        static const bool bPublishEachStep = FParse::Param(FCommandLine::Get(), TEXT("SkirmballPublishEachStep"));
        if (bPublishEachStep) { ForceNetUpdate(); }
#endif
    }
    Frame.Tick = Match.Tick();
    Frame.HomeSize = Match.TeamCount(0);
    Frame.Home = Match.Score(0);
    Frame.Away = Match.Score(1);
#if !UE_BUILD_SHIPPING
    if (Match.IsFinished() && !Frame.bFinished)
    {
        UE_LOG(LogTemp, Display, TEXT("Skirmball referee full time score=%d-%d tick=%u"),
               Match.Score(0), Match.Score(1), Match.FinishTick());
    }
#endif
    Frame.bFinished = Match.IsFinished();
    Frame.bWonByGoalLimit = Match.Result().WonByGoalLimit();
    Frame.SecondsLeft = Match.Result().SecondsLeft();
    Frame.bGoldenGoal = Match.Result().IsGoldenGoal();
    Frame.bPractice = Match.Result().IsPractice();
    Frame.FinishedAtTick = Match.FinishTick();
    Frame.Carrier = Match.Ball().Carrier;
    Frame.BallHeight = FMath::RoundToInt(Match.Ball().Height*100.f);
    const auto& Ball = Match.Ball();
    Frame.BallFlight = Ball.FlightSeconds > 0 ? Ball.FlightKind : 0;
    Frame.BallLaunchTick = static_cast<uint16>(Ball.LaunchTick);
    Frame.bWaitingForKickoff = Match.WaitingForKickoff();
    Frame.bCentreJumpStripsOpen = Match.CentreJumpStripsOpen();
    Frame.RestartStepsLeft = FMath::Max(0, FMath::RoundToInt(Match.RestartSeconds() * 120.f));
    Frame.RestartTeam = Frame.bWaitingForKickoff ? Match.RestartTeam() : Ball.PickupTeam;
    Frame.PriorityStepsLeft = FMath::Max(0, FMath::RoundToInt(Ball.PrioritySeconds * 120.f));
    const auto& CampExit = Match.LastCampExit();
    Frame.CampExitPhase = CampExit.Time < 0.f ? 0 : Match.ElapsedSeconds() - CampExit.Time < .28f ? 2 : 1;
    if (Frame.CampExitPhase == 2)
    {
        Frame.CampExitAt = Centimeters(CampExit.Position);
        Frame.CampExitTick = static_cast<uint16>(CampExit.Tick);
        Frame.CampExitHeight = FMath::RoundToInt(CampExit.Height * 100.f);
        Frame.CampExitYaw = FMath::RoundToInt(FMath::UnwindRadians(CampExit.Yaw) * 10000.f);
        Frame.CampExitFlight = CampExit.FlightKind;
    }
    Frame.BallBearing = Ball.Velocity.LengthSquared()>.04f ?
        FMath::RoundToInt(FMath::RadiansToDegrees(FMath::Atan2(Ball.Velocity.Y,Ball.Velocity.X))*100.f) : 1700;
    Frame.BallRotation = FMath::RoundToInt(FMath::UnwindDegrees(FMath::RadiansToDegrees(Ball.OrientationRadians)) * 100.f);
    Frame.LastScorer = Match.Scorer();
    Frame.LeadingDefender = Match.LeadingDefender();
    Frame.GoalFinisher = Match.GoalFinisher();
    Frame.GoalAssistant = Match.GoalAssistant();
    Frame.LastGoal = Match.GoalTick();
    Frame.GoalY = FMath::RoundToInt(Match.GoalHeightOnCourt()*100.f);
    Frame.GateMask = 0;
    for (int Gate = 0; Gate < 6; ++Gate)
    {
        if (Match.DoorOpen(Gate)) { Frame.GateMask |= 1u << Gate; }
    }
    Frame.StockCycle = Match.Room(0).StockCycle();
    Frame.StockChangedTick = static_cast<uint16>(Match.StockChangedTick());
    Frame.SoldHome = Match.Room(0).SoldMask(); Frame.SoldAway = Match.Room(1).SoldMask();
    Frame.Ball = Centimeters(Match.Ball().Position);
    Frame.Players.SetNum(Match.NumPlayers());
    Frame.Velocities.SetNum(Match.NumPlayers());
    Frame.Equipment.SetNum(Match.NumPlayers());
    Frame.BallCharge = Match.Ball().Charge;
    Frame.ChargePower = FMath::RoundToInt(FMath::Clamp(Match.Ball().ChargeSeconds / Skirmball::FBall::FullChargeSeconds, 0.f, 1.f)*255.f);
    Frame.Results.SetNum(Frame.bFinished ? Match.NumPlayers() : 0);
    Frame.Gestures.SetNum(Match.NumPlayers());
    Frame.Heading.SetNum(Match.NumPlayers());
    Frame.Pose.SetNum(Match.NumPlayers());
    Frame.Status.SetNum(Match.NumPlayers());
    for (int I = 0; I < Match.NumPlayers(); ++I)
    {
        Frame.Players[I] = Centimeters(Match.Player(I).Position);
        const auto& Player = Match.Player(I);
        auto& Gesture = Frame.Gestures[I];
        Gesture.CentreJumpSteps = Player.CentreJump.StepsLeft;
        Gesture.LockerCredits = Player.bInLocker ? static_cast<uint8>(Player.Kit.Credits()) : 0;
        Gesture.LockerStation = Player.bInLocker ? static_cast<int8>(Match.Room(Player.Team).OfferInReach(
            I - (Player.Team ? Frame.HomeSize : 0), Player.Position, Player.Facing)) : -1;
        Gesture.Loadout = static_cast<uint16>(Player.Kit.Selection() << 12);
        for (int Slot = 0; Slot < 3; ++Slot)
        {
            const int Item = Slot < Player.Kit.Slots() ? static_cast<int>(Player.Kit.Item(Slot)) : 15;
            Gesture.Loadout |= static_cast<uint16>(Item << (4 * Slot));
        }
        if (Frame.bFinished)
        {
            const auto& Stats = Player.Stats;
            Frame.Results[I] = {Stats.Goals, Stats.Assists, Stats.Saves, Stats.Steals, Stats.OpponentsKnockedOut, Stats.TimesKnockedOut};
        }
        Gesture.MoveX = FMath::RoundToInt(FMath::Clamp(Player.LastMove.X, -1.f,1.f)*127.f);
        Gesture.MoveY = FMath::RoundToInt(FMath::Clamp(Player.LastMove.Y, -1.f,1.f)*127.f);
        Gesture.Sight = FMath::RoundToInt(FMath::Atan2(Player.Sight.Y,Player.Sight.X)*10000.f);
        Gesture.DashAge = FMath::RoundToInt(FMath::Clamp(Player.DashTravel/19.f,0.f,1.f)*255.f);
        Gesture.LastThrow = static_cast<uint16>(Player.GestureTick);
        Gesture.LastShot = static_cast<uint16>(Player.WeaponTick);
        Gesture.Kind = Player.GestureAge < 2.f ? Player.Gesture : 0;
        Gesture.AimKind = FChallengerGesture::NoAim;
        Gesture.Target = -1;
        Gesture.AimPoint = FIntPoint::ZeroValue;
        if (!Player.IsDown() && !Player.bInLocker)
        {
            if (Player.bWeaponCursor || Player.bGroundAim)
            {
                Gesture.AimKind = Player.bWeaponCursor ? FChallengerGesture::ManualAim : FChallengerGesture::GroundAim;
                Gesture.AimPoint = Centimeters(Player.bWeaponCursor ? Player.WeaponCursor : Player.GroundPoint);
            }
            else if (Player.Lock >= 0)
            {
                Gesture.AimKind = FChallengerGesture::LockedAim;
                Gesture.Target = Player.Lock;
            }
        }
        Gesture.Receiver = Player.Receiver;
        Gesture.Contact = Centimeters(Player.Contact);
        Gesture.ContactYaw = FMath::RoundToInt(FMath::UnwindRadians(Player.ContactYaw) * 10000.f);
        Gesture.DashHeading = static_cast<uint8>(FMath::RoundToInt(FMath::Atan2(Player.DashDirection.Y, Player.DashDirection.X) * (256.f / (2.f * PI))));
        Gesture.Power = static_cast<uint8>(FMath::RoundToInt(Player.GesturePower * 255.f));
        Gesture.Direction = static_cast<uint8>(FMath::RoundToInt(FMath::Atan2(Player.ThrowDirection.Y, Player.ThrowDirection.X) * (256.f/(2.f*PI))));
        // The socket follows the contact for 12 drawing steps, then the receiving arm settles by 0.19 s.
        const uint8 Contact = Player.Gesture == 0 && Player.GestureAge < .2f
            ? FChallengerGesture::BallContact | (Player.bGather ? 0 : FChallengerGesture::HandReception) : 0;
        Gesture.Effects = Contact | (Player.Focus > 33 ? 1 : 0) | (Player.Personal.Healing ? 16 : 0) | (Player.Personal.BoostSeconds > 0 ? 4 : 0)
            | (Player.WeaponTick && Player.LastDischarge == Player.Kit.Active() && Match.Tick() - Player.WeaponTick < 90 ? 8 : 0)
            | (Player.IsDown() ? 64 : 0) | (Player.bTransported ? 128 : 0);
        Gesture.KnockoutTick = Player.IsDown() ? static_cast<uint16>(Player.KnockoutTick) : 0;
        if (Player.IsDown())
        {
            Gesture.KnockoutAt = Centimeters(Player.KnockoutPosition);
            Gesture.KnockoutHeading = FMath::RoundToInt(FMath::Atan2(Player.KnockoutFacing.Y, Player.KnockoutFacing.X) * (128.f / PI));
        }
        Gesture.HealDose = Player.Personal.HealRemaining;
        Gesture.HealMount = FMath::RoundToInt(Player.Personal.HealMount * 255.f);
        Gesture.FieldReserve = FMath::RoundToInt(Player.Personal.FieldReserve(Player.Kit.Active()) * 255.f);
        const auto& Recoil = Player.Recoil;
        Gesture.Boundary = !Player.IsDown() && !Player.bInLocker &&
            (Match.ElapsedSeconds() - Recoil.StartSeconds < .56f || Recoil.TrailUntil > Match.ElapsedSeconds())
            ? 1 + static_cast<uint8>(Recoil.Boundary) : 0;
        if (Gesture.Boundary)
        {
            Gesture.RecoilTick = static_cast<uint16>(Match.Tick() - FMath::RoundToInt((Match.ElapsedSeconds() - Recoil.StartSeconds) * 60.f));
            Gesture.TrailEndTick = static_cast<uint16>(Match.Tick() + FMath::RoundToInt((Recoil.TrailUntil - Match.ElapsedSeconds()) * 60.f));
            Gesture.RecoilStart = Centimeters(Recoil.Start);
            Gesture.RecoilEnd = Centimeters(Recoil.End);
            Gesture.RecoilContact = Centimeters(Recoil.Contact);
        }
        Gesture.Shield = Player.Personal.Shield();
        Gesture.Reflector = Player.Personal.Reflector();
        Gesture.Deflection = FMath::RoundToInt(Player.Personal.Deflection * 255.f);
        Frame.Status[I] = Player.Health;
        Frame.Equipment[I] = static_cast<uint8>(Player.Kit.Active());
        Frame.Velocities[I] = Centimeters(Player.Velocity);
        Frame.Heading[I] = FMath::RoundToInt(FMath::Atan2(Player.Facing.Y, Player.Facing.X) * 10000.f);
        Frame.Pose[I] = (Player.DashSeconds > 0.f ? 1 : 0) | (Player.Velocity.LengthSquared() > .2f ? 2 : 0) | (Player.bInLocker ? 4 : 0) | (Player.Cover >= 0 && !Player.bPeeking ? 8 : 0) | (Player.bGuard ? 16 : 0) | (Player.Cover >= 0 ? 32 : 0);
    }
    Frame.Robots.SetNum(Match.Fleet().Count());
    Frame.RobotViews.SetNum(Match.Fleet().Count());
    for (int I = 0; I < Match.Fleet().Count(); ++I)
    {
        const auto& Robot = Match.Fleet().Unit(I);
        Frame.Robots[I] = Centimeters(Robot.Position);
        auto& View = Frame.RobotViews[I];
        View.Role = static_cast<uint8>(Robot.Role);
        View.Direction = static_cast<uint8>(FMath::RoundToInt(FMath::Atan2(Robot.Heading.Y, Robot.Heading.X) * (256.f / (2.f * PI))));
        View.Id = Robot.Id;
        if (Robot.RescueSlot >= 0)
        {
            const auto& Mission = Match.Fleet().Rescue(Robot.RescueSlot);
            View.RescuePhase = static_cast<uint8>(Mission.Phase);
            View.Passenger = Robot.Passenger;
            if (View.IsScanning())
            {
                const auto& Patient = Match.Player(Robot.Passenger);
                const auto Axis = Mission.ScanAxis(Patient);
                View.ScanTarget = Centimeters(Mission.ScanTarget(Patient));
                const int Bearing = FMath::RoundToInt(FMath::Atan2(Axis.Y, Axis.X) * (FRobotAppearance::ScanBearingUnits / (2.f * PI)));
                View.ScanBearing = Bearing & (FRobotAppearance::ScanBearingUnits - 1);
                View.ScanStep = FMath::RoundToInt(Mission.ScanProgress() * Skirmball::FAmbulanceMission::ScanRuleSteps);
            }
        }
        View.Pose = (Robot.bReturning ? 1 : 0) | ((Robot.AttackCount & 1) << 1) |
            (Robot.bWaitingForGate ? 4 : 0) | (Robot.Velocity.LengthSquared() < .01f ? 8 : 0);
        View.Aim = FMath::RoundToInt(FMath::Atan2(Robot.Aim.Y, Robot.Aim.X) * (128.f / PI));
        if (Robot.Role == Skirmball::EFleetRole::Heavy)
        {
            View.Travel = static_cast<uint16>(FMath::RoundToInt(Robot.LeftTrack * (256.f / (28.f / 128))));
            View.RightTrack = static_cast<uint16>(FMath::RoundToInt(Robot.RightTrack * (256.f / (28.f / 128))));
        }
        else if (Robot.Role == Skirmball::EFleetRole::Barricade)
        {
            View.Travel = static_cast<uint16>(FMath::RoundToInt(Robot.Travel * (256.f / .172f)));
            View.WeaponPose = FMath::RoundToInt(Robot.Guard * 255.f);
        }
        else if (Robot.Role == Skirmball::EFleetRole::Diffuser) { View.WeaponPose = FMath::RoundToInt(Robot.Warning * 255.f); }
        else if (Robot.Role == Skirmball::EFleetRole::Cleaner) { View.WeaponPose = FMath::RoundToInt(Robot.ServiceBoost * 255.f); }
        else if (Robot.Role == Skirmball::EFleetRole::Artillery)
        {
            View.WeaponPose = Robot.SalvoCount | ((Robot.AttackCount ? (Robot.AttackCount - 1) % 3 : 0) << 3);
        }
        else if (Robot.Role == Skirmball::EFleetRole::Carrier)
        {
            View.FieldTick = static_cast<uint16>(Match.Tick() - FMath::RoundToInt(Robot.FieldAge() * 60.f));
        }
        View.StartTick = static_cast<uint16>(Match.Tick() - FMath::RoundToInt(Robot.Age * 60.f));
        View.ActionTick = static_cast<uint16>(Match.Tick() - FMath::RoundToInt(Robot.ActionAge * 60.f));
    }
    const int DisplayedShots = Match.NumShots() + static_cast<int>(Match.ExpiringShots().size());
    Frame.Shots.SetNum(DisplayedShots);
    Frame.ShotViews.SetNum(DisplayedShots);
    for (int I = 0; I < DisplayedShots; ++I)
    {
        const bool Fading = I >= Match.NumShots();
        const auto& Shot = Fading ? Match.ExpiringShots()[I - Match.NumShots()] : Match.Projectile(I);
        Frame.Shots[I] = Centimeters(Shot.Position);
        auto& View = Frame.ShotViews[I];
        View.Id = Shot.Id;
        View.Born = static_cast<uint16>(Shot.Born);
        View.Team = Shot.Team;
        View.Style = Shot.Style;
        if (Shot.Style == 1) { View.Landing = Centimeters(Shot.Landing); View.LifeMs = FMath::Max(1, FMath::RoundToInt(Shot.Life * 1000.f)); }
        View.Fade = Fading ? FMath::Clamp(FMath::RoundToInt(255.f * (1.f - FMath::SmoothStep(0.f, 1.f, (Shot.Age - Shot.Life) / Match.ProjectileFadeSeconds))), 0, 254) : 255;
        View.Radius = FMath::Clamp(FMath::RoundToInt(Shot.Radius * 100.f), 0, 255);
        View.Direction = static_cast<uint8>(FMath::RoundToInt(FMath::Atan2(Shot.Velocity.Y, Shot.Velocity.X) * (256.f / (2.f * PI))));
    }
#if !UE_BUILD_SHIPPING
    RecordSnapshot(Frame);
#if UE_SERVER
    RecordAuthorityScanStarts(Match);
    RecordAuthorityRobotMotion(Frame);
    RecordAuthorityProjectileMotion(Frame);
    static const bool bTraceView = FParse::Param(FCommandLine::Get(), TEXT("SkirmballViewReference"));
    if (bTraceView)
    {
        FString Points;
        for (int I = 0; I < Match.NumPlayers(); ++I)
        {
            const auto& P = Match.Player(I);
            Points += FString::Printf(TEXT(" %.4f,%.4f,%.4f,%.4f"), P.Position.X, P.Position.Y, P.Facing.X, P.Facing.Y);
        }
        UE_LOG(LogTemp, Display, TEXT("Skirmball view reference %u %.4f,%.4f %d,%u,%u%s"),
               Frame.Tick, Ball.Position.X, Ball.Position.Y, int(Frame.Carrier), Frame.BallFlight, Frame.BallCharge, *Points);
        static const bool bReviewSituations = FParse::Param(FCommandLine::Get(), TEXT("SkirmballSituationReview"));
        if (bReviewSituations)
        {
            FString Players;
            for (int Seat = 0; Seat < Match.NumPlayers(); ++Seat)
            {
                const auto& Player = Match.Player(Seat);
                Players += FString::Printf(TEXT(" %u,%u,%u,%u,%u,%u,%u"),
                    Player.Stats.Steals, Player.Stats.OpponentsKnockedOut, Player.Stats.TimesKnockedOut,
                    unsigned(Player.DashContacts), unsigned(Frame.Pose[Seat]), unsigned(Player.Health), Player.Stats.Saves);
            }
            UE_LOG(LogTemp, Display, TEXT("Skirmball situation %u %u,%u,%u,%d,%d,%u,%d,%d %s"),
                Frame.Tick, Frame.Home, Frame.Away, Frame.LastGoal, int(Frame.GoalFinisher), Ball.Thrower,
                Ball.LaunchTick, Match.NumShots(), Frame.Robots.Num(), *Players);
        }
    }
#endif
#endif
}

void AMatchState::SetReceipt(int Seat, uint32 Sequence)
{
    if (Frame.Receipts.Num() <= Seat) { Frame.Receipts.SetNumZeroed(Seat + 1); }
    Frame.Receipts[Seat] = Sequence;
}

void AMatchState::OnRep_Frame()
{
#if !UE_BUILD_SHIPPING
    if (Frame.bFinished && !bLoggedFinish)
    {
        UE_LOG(LogTemp, Display, TEXT("Skirmball remote full time score=%u-%u tick=%u"), Frame.Home, Frame.Away, Frame.FinishedAtTick);
        bLoggedFinish = true;
    }
    if (!Frame.bFinished) { bLoggedFinish = false; }
    RecordFrameDelivery(*this);
    RecordSnapshot(Frame);
#endif
    // A windowless input client consumes the received frame directly and never samples a display clock.
    if (FApp::CanEverRender())
    {
        TRACE_CPUPROFILER_EVENT_SCOPE(Skirmball_StoreMatchFrame);
        RemoteHistory.Receive(Frame, FPlatformTime::Seconds());
    }
}

FMatchView AMatchState::SampleView(double Now)
{
    const auto View = RemoteHistory.Sample(Frame, Now);
    ViewportTick = View.Tick;
    return View;
}

void AMatchState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AMatchState, Frame);
}
