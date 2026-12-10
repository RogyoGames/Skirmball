#include "FleetDrawing.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "SpriteSheetLoader.h"
#include "CombatFieldDrawing.h"
#include "../Match/SportMatch.h"
#include "../Network/MatchState.h"
#include "GameFramework/HUD.h"
#include "Engine/Texture2D.h"
#include "ImageUtils.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "UObject/GCObject.h"

namespace
{
struct FFleetFrame { float U, V, UW, VH, Width, Height, OffsetX, OffsetY, Yaw; };
struct FFleetClip { const TCHAR* File; int First, Count; float Duration; bool bLoop; };
#include "FleetFrames.inl"

constexpr EFleetClip RapidGaits[] = {
    EFleetClip::RapideMove, EFleetClip::RapideForwardLeft, EFleetClip::RapideLeft, EFleetClip::RapideReverseLeft,
    EFleetClip::RapideReverse, EFleetClip::RapideReverseRight, EFleetClip::RapideRight, EFleetClip::RapideForwardRight,
    EFleetClip::RapidePivotLeft, EFleetClip::RapidePivotRight, EFleetClip::RapideStart, EFleetClip::RapideAttack, EFleetClip::RapideIdle
};

float TrackCycles(uint16 First, uint16 Next, float Fraction)
{
    return (First + static_cast<int16>(Next - First) * Fraction) / 256.f;
}
}

int FFleetDrawing::FRapidFeet::Sample(FVector2D Position, float Heading, double Seconds, float ActionAge,
                                     TConstArrayView<uint8> Contacts, float& Cycles)
{
    if (Time < 0. || Seconds < Time) { *this = {}; Time = Seconds; Facing = Heading; Ground = Position; }
    const float Dt = float(Seconds - Time);
    const auto Step = Position - Ground;
    const float Distance = Step.Size();
    const float Turn = FMath::DegreesToRadians(FMath::FindDeltaAngleDegrees(Facing,Heading));
    Age += Dt;
    Speed = FMath::Lerp(Speed, Distance / FMath::Max(.001f,Dt), 1.f-FMath::Exp(-20.f*Dt));
    if (Distance > .0001f)
    {
        const float Relative = FMath::FindDeltaAngleDegrees(Heading, FMath::RadiansToDegrees(FMath::Atan2(Step.Y,Step.X)));
        if (FMath::Abs(FMath::FindDeltaAngleDegrees(45.f*Sector,Relative)) > 29.375f) { Sector = (FMath::RoundToInt(Relative/45.f)+8)%8; }
    }
    Time = Seconds; Facing = Heading; Ground = Position;
    if (Age < .7667f) { Cycles = Age/.7667f; Phase = FMath::Min(.999f,Cycles); return int(EFleetClip::RapideStart); }
    if (ActionAge < .2f) { Gait = 11; Phase = FMath::Clamp(ActionAge/.2f,0.f,.999f); Cycles = 0.f; return int(EFleetClip::RapideAttack); }
    const bool Pivot = FMath::Abs(Turn) > Dt && Speed < .405f;
    const int Next = Pivot ? (Turn>0 ? 8 : 9) : Speed>.09f && Distance>.0000045f ? Sector : 12;
    if (Next != Gait && !Contacts.IsEmpty())
    {
        const int Count = Contacts[0], Stride = Contacts[1];
        const int Index = FMath::Min(int(Contacts[2+Gait])-1, int(Phase*Contacts[2+Gait]));
        Phase = float(Contacts[2+Count+(Gait*Count+Next)*Stride+Index]) / Contacts[2+Next];
    }
    Gait = Next;
    Phase = FMath::Frac(Phase + (Pivot ? FMath::Abs(Turn)/1.07f : Next<8 ? Distance/.576f : 0.f));
    Cycles = Phase;
    return int(RapidGaits[Next]);
}

void FFleetDrawing::Load(FCombatFieldDrawing& Field)
{
    const FString Root = FPaths::ProjectContentDir() / TEXT("StadiumMedia");
    if (!FFileHelper::LoadFileToArray(FootContacts, *(Root / TEXT("RapidFootPhases.bytes"))) ||
        FootContacts.Num() < 15 || FootContacts[0] != UE_ARRAY_COUNT(RapidGaits) ||
        FootContacts.Num() != 15 + 13*13*FootContacts[1]) { FootContacts.Reset(); }
    else
    {
        for (int I=0; I<13; ++I)
        {
            if (!FootContacts[2+I] || FootContacts[2+I] > FootContacts[1]) { FootContacts.Reset(); break; }
        }
    }
    TArray<FString> Paths;
    Paths.Reserve(UE_ARRAY_COUNT(Clips));
    for (const auto& Clip : Clips) { Paths.Add(Root / Clip.File); }
    Skirmball::LoadSpriteSheets(Paths, Sheets);
    for (const auto Clip : {EFleetClip::ArtillerieShell, EFleetClip::ArtillerieBriqueShellShadow, EFleetClip::ArtillerieBriqueImpact0,
                            EFleetClip::ArtillerieBriqueImpact1, EFleetClip::ArtillerieBriqueImpact2})
    {
        Field.Register(Sheets[int(Clip)]);
    }
    Medic = FImageUtils::ImportFileAsTexture2D(Root / TEXT("RescueHull.png"));
}

UTexture2D* FFleetDrawing::Portrait(int Role, FBox2f& UV, FVector2D& Size) const
{
    if (Role == 8)
    {
        UV = FBox2f({0,0},{1,1});
        if (Medic) { Size = FVector2D(Medic->GetSizeX(), Medic->GetSizeY()); }
        return Medic;
    }
    if (Role < 0 || Role >= UE_ARRAY_COUNT(RolePoses)) { return nullptr; }
    const int Clip = RolePoses[Role][0];
    if (!Sheets.IsValidIndex(Clip) || !Sheets[Clip]) { return nullptr; }
    const auto& Cell = Frames[Clips[Clip].First];
    UV = FBox2f({Cell.U,Cell.V},{Cell.U + Cell.UW,Cell.V + Cell.VH});
    Size = FVector2D(Cell.UW * Sheets[Clip]->GetSizeX(), Cell.VH * Sheets[Clip]->GetSizeY());
    return Sheets[Clip];
}

void FFleetDrawing::Collect(FReferenceCollector& Collector)
{
    Collector.AddReferencedObjects(Sheets);
    Collector.AddReferencedObject(Medic);
}

void FFleetDrawing::DrawClip(AHUD& Hud, int Id, float Seconds, FVector2D Center, float Scale, float Angle, float Opacity, const FCombatFieldView* Field) const
{
    if (!Sheets.IsValidIndex(Id) || !Sheets[Id]) { return; }
    const auto& Clip = Clips[Id];
    const float Phase = FMath::Max(0.f,Seconds) / Clip.Duration;
    const int Index = FMath::Min(Clip.Count-1, int((Clip.bLoop ? Phase-FMath::Floor(Phase) : FMath::Min(1.f,Phase))*Clip.Count));
    const auto& Region = Frames[Clip.First + Index];
    const auto Offset = FVector2D(Region.OffsetX,-Region.OffsetY).GetRotated(Angle);
    const auto Corner = Center + (Offset - FVector2D(Region.Width,Region.Height)*.5) * Scale;
    if (Field)
    {
        Field->Sprite(Sheets[Id], Corner, {Region.Width * Scale, Region.Height * Scale}, {Region.U, Region.V},
                      {Region.UW, Region.VH}, Angle - Region.Yaw, {1, 1, 1, Opacity});
        return;
    }
    Hud.DrawTexture(Sheets[Id], Corner.X, Corner.Y, Region.Width*Scale, Region.Height*Scale,
        Region.U,Region.V,Region.UW,Region.VH,FLinearColor(1,1,1,Opacity),BLEND_Translucent,1.f,false,Angle-Region.Yaw,FVector2D(.5,.5));
}

void FFleetDrawing::DrawOrdnance(AHUD& Hud, const FCombatFieldView& Field, const FMatchView& Display, const Skirmball::FSportMatch* Local,
                                 FVector2D Origin, float Scale, float Fraction, EOrdnanceLayer Layer) const
{
    const auto Project = [&](FVector2D At) { return Origin + FVector2D(At.X, -At.Y) * Scale; };
    const auto Warning = [&](FVector2D Start, FVector2D End, float Seconds, float Duration)
    {
        if (Layer == EOrdnanceLayer::Shadow)
        {
            constexpr int Shadow = int(EFleetClip::ArtillerieBriqueShellShadow);
            const float Age = (1.f - (Duration - Seconds) / 1.45f) * Clips[Shadow].Duration;
            DrawClip(Hud, Shadow, Age, Project(End), .5f * Scale, 0.f, 1.f, &Field);
        }
        else if (Layer == EOrdnanceLayer::Projectile)
        {
            const float Phase = FMath::Clamp(Seconds / Duration, 0.f, 1.f);
            const auto Ground = FMath::Lerp(Start, End, double(Phase));
            const auto Axis = End - Start;
            const float Yaw = 90.f - FMath::RadiansToDegrees(FMath::Atan2(Axis.Y, Axis.X));
            DrawClip(Hud, int(EFleetClip::ArtillerieShell), 0.f, Project(Ground + FVector2D(0, 1.125f * FMath::Sin(PI * Phase))),
                     Scale, Yaw, 1.f, &Field);
        }
    };
    const auto Impact = [&](FVector2D At, int Port, float Age)
    {
        constexpr EFleetClip Landings[] = {EFleetClip::ArtillerieBriqueImpact0, EFleetClip::ArtillerieBriqueImpact1, EFleetClip::ArtillerieBriqueImpact2};
        if (Layer == EOrdnanceLayer::Impact && Port >= 0 && Port < UE_ARRAY_COUNT(Landings) && Age < .25f)
        {
            DrawClip(Hud, int(Landings[Port]), Age, Project(At), .52f * Scale, 0.f, 1.f, &Field);
        }
    };
    if (Local)
    {
        const float Behind = (1.f - Fraction) * Skirmball::FSportMatch::RuleSeconds;
        for (int I = 0; I < Local->NumWarnings(); ++I)
        {
            const auto& W = Local->Warning(I);
            if (W.bArtillery) { Warning({W.Origin.X, W.Origin.Y}, {W.Center.X, W.Center.Y}, FMath::Max(0.f, W.Duration - W.Delay - Behind), W.Duration); }
        }
        if (Layer == EOrdnanceLayer::Impact)
        {
            for (int I = 0; I < Local->NumEffects(); ++I)
            {
                const auto& E = Local->Effect(I);
                if (E.Kind == Skirmball::FCourtEffect::ArtilleryLanding) { Impact({E.Position.X, E.Position.Y}, E.Value, Local->ElapsedSeconds() - E.BornSeconds - Behind); }
            }
        }
        return;
    }
    for (const auto& Cue : Display.From.Cues)
    {
        if (Cue.Kind == FCourtCue::ArtilleryWarning)
        {
            Warning(FVector2D(Cue.Origin) * .01, FVector2D(Cue.At) * .01, Display.Age(Cue.Born), Cue.DurationMs * .001f);
        }
        else if (Cue.Kind == FCourtCue::ArtilleryLanding) { Impact(FVector2D(Cue.At) * .01, Cue.Value, Display.Age(Cue.Born)); }
    }
}

void FFleetDrawing::Draw(AHUD& Hud, const FMatchView& Display, const Skirmball::FStadiumFleet* LocalFleet, FVector2D Center, float Scale, float Fraction)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Skirmball_DrawFleet);
    using Skirmball::EFleetRole;
    ++DrawNumber;
    const auto& Frame = Display.From;
    const auto Duration = [](EFleetClip Clip) { return Clips[int(Clip)].Duration; };
    for (int I=0; I<Frame.RobotViews.Num(); ++I)
    {
        const auto& View = Frame.RobotViews[I];
        if (View.Role >= UE_ARRAY_COUNT(RolePoses) || (View.Pose & 4)) { continue; }
        const auto Role = static_cast<EFleetRole>(View.Role);
        const auto& Next = Display.NextRobot(I);
        const auto* Unit = LocalFleet && I < LocalFleet->Count() ? &LocalFleet->Unit(I) : nullptr;
        FVector2D Ground = Display.RobotPosition(I);
        float Heading = Display.RobotDegrees(I);
        const float Behind = (1.f-Fraction)*Skirmball::FSportMatch::RuleSeconds;
        float Aim = (View.Aim + static_cast<int8>(Next.Aim - View.Aim)*Display.Fraction)*(360.f/256);
        float Age = Display.Age(View.StartTick), Action = Display.Age(View.ActionTick);
        if (Unit && Unit->Id != View.Id) { Unit = nullptr; }
        if (Unit)
        {
            const auto P = Unit->PreviousPosition.InterpolateTo(Unit->Position,Fraction);
            const auto H = Unit->PreviousHeading.InterpolateTo(Unit->Heading,Fraction);
            const auto A = Unit->PreviousAim.InterpolateTo(Unit->Aim,Fraction);
            Ground = {P.X,P.Y};
            Heading = FMath::RadiansToDegrees(FMath::Atan2(H.Y,H.X));
            Aim = FMath::RadiansToDegrees(FMath::Atan2(A.Y,A.X));
            Age = Unit->Age-Behind;
            Action = FMath::Max(0.f,Unit->ActionAge-Behind);
        }
        const FVector2D At = Center + FVector2D(Ground.X,-Ground.Y)*Scale;
        float Angle = 90.f-Heading;
        const bool Left = (View.Pose & 2)!=0;
        if (Role == EFleetRole::Heavy)
        {
            const float Pitch = 28.f/128;
            const float L = Unit ? FMath::Lerp(Unit->PreviousLeftTrack,Unit->LeftTrack,Fraction)/Pitch : TrackCycles(View.Travel,Next.Travel,Display.Fraction);
            const float R = Unit ? FMath::Lerp(Unit->PreviousRightTrack,Unit->RightTrack,Fraction)/Pitch : TrackCycles(View.RightTrack,Next.RightTrack,Display.Fraction);
            DrawClip(Hud,int(EFleetClip::LourdAxle),0.f,At,Scale,Angle);
            DrawClip(Hud,int(EFleetClip::LourdLeft),(L-FMath::Floor(L))*Duration(EFleetClip::LourdLeft),At,Scale,Angle);
            DrawClip(Hud,int(EFleetClip::LourdRight),(R-FMath::Floor(R))*Duration(EFleetClip::LourdRight),At,Scale,Angle);
            DrawClip(Hud,int(EFleetClip::LourdHull),0.f,At,Scale,Angle);
            const float Turret = 90.f-Aim;
            const FVector2D Bearing(0,-13.f/128);
            const auto Origin = At + (Bearing.GetRotated(Angle)-Bearing.GetRotated(Turret))*Scale;
            const auto Shot = Left ? EFleetClip::LourdFireLeft : EFleetClip::LourdFireRight;
            DrawClip(Hud,int(Action<Duration(Shot) ? Shot : EFleetClip::LourdTurret),Action,Origin,Scale,Turret);
            continue;
        }
        int Clip = RolePoses[View.Role][0];
        float Seconds = Age;
        if (Role == EFleetRole::Rapid)
        {
            auto& Stride = Feet.FindOrAdd(View.Id);
            float Cycles = 0.f;
            Clip = Stride.Sample(Ground,Aim,Age,Action,FootContacts,Cycles);
            Stride.Seen = DrawNumber;
            Seconds = Cycles * Clips[Clip].Duration;
            Angle = 90.f-Aim;
        }
        else if (Role == EFleetRole::Carrier)
        {
            const float FieldAge = Unit ? Unit->FieldAge()-Behind : Display.Age(View.FieldTick);
            if (View.Pose & 1) { Clip=int(EFleetClip::PorteurEmpty); Seconds=FieldAge-3.93f; }
            else if (FieldAge>=3.58f) { Clip=int(EFleetClip::PorteurSalvo); Seconds=FieldAge-3.58f; }
            else if (FieldAge>=3.f) { Clip=int(EFleetClip::PorteurDeploy); Seconds=FieldAge-3.f; }
            else if (FieldAge>=2.3f) { Clip=int(EFleetClip::PorteurLand); Seconds=FieldAge-2.3f; }
            else { Clip=int(FieldAge<.6f ? EFleetClip::PorteurLift : EFleetClip::PorteurMove); Seconds=FieldAge; }
        }
        else if (Role == EFleetRole::Barricade)
        {
            const float Guard = Unit ? Unit->Guard : FMath::Lerp(float(View.WeaponPose),float(Next.WeaponPose),float(Display.Fraction))/255.f;
            const float Cycles = Unit ? FMath::Lerp(Unit->PreviousTravel,Unit->Travel,Fraction)/.172f : TrackCycles(View.Travel,Next.Travel,Display.Fraction);
            if (Guard>0.f && Guard<1.f) { Clip=int(EFleetClip::BarricadeDeploy); Seconds=Guard*Clips[Clip].Duration; }
            else
            {
                if (Guard>=1.f) { Clip=int((View.Pose&8) ? EFleetClip::BarricadeHold : EFleetClip::BarricadeGuard); }
                Seconds=Cycles*Clips[Clip].Duration;
            }
        }
        else if (Role == EFleetRole::Artillery)
        {
            Angle = 90.f-Aim;
            const int Count=View.WeaponPose&7, Port=View.WeaponPose>>3;
            constexpr EFleetClip Ports[] = {EFleetClip::ArtillerieLeft,EFleetClip::ArtillerieCentre,EFleetClip::ArtillerieRight};
            const auto Volley=Count==1 ? Ports[FMath::Clamp(Port,0,2)] : Count==3 ? EFleetClip::ArtillerieVolley : EFleetClip::ArtillerieAttack;
            if (Count && Action<Duration(Volley)) { Clip=int(Volley); Seconds=Action; }
        }
        else if (Role == EFleetRole::Diffuser)
        {
            const float Warning = Unit ? Unit->Warning : FMath::Lerp(float(View.WeaponPose),float(Next.WeaponPose),float(Display.Fraction))/255.f;
            if (Warning>0.f || Action<.55f)
            {
                Clip=int(EFleetClip::DiffuseurAttack);
                Seconds=(Warning>0.f ? Warning*51.f : 51.f+FMath::Min(33.f,Action*60.f))/84.f*Clips[Clip].Duration;
            }
        }
        else if (Role == EFleetRole::Cleaner)
        {
            const float Boost = Unit ? Unit->ServiceBoost :
                FMath::Lerp(float(View.WeaponPose), float(Next.WeaponPose), float(Display.Fraction)) / 255.f;
            const auto Boosted = EFleetClip::NettoyeurBoost;
            if (Boost < 1.f) { DrawClip(Hud, Clip, FMath::Fmod(Age, Clips[Clip].Duration), At, Scale, Angle); }
            if (Boost > 0.f) { DrawClip(Hud, int(Boosted), FMath::Fmod(Age, Duration(Boosted)), At, Scale, Angle, Boost); }
            continue;
        }
        else if (Action < Clips[RolePoses[View.Role][1]].Duration)
        {
            Clip = RolePoses[View.Role][1]; Seconds = Action;
        }
        DrawClip(Hud,Clip,Seconds,At,Scale,Angle);
    }
    constexpr EFleetClip Wrecks[] = {EFleetClip::LourdDeath, EFleetClip::RapideDeath, EFleetClip::ArtillerieDeath,
        EFleetClip::DiffuseurDeath, EFleetClip::EpicentreDeath, EFleetClip::BarricadeDeath, EFleetClip::PorteurDeath};
    for (const auto& Cue : Frame.Cues)
    {
        if (!Cue.HasWreckAnimation() || Cue.WreckModel() >= UE_ARRAY_COUNT(Wrecks)) { continue; }
        const auto Clip = Wrecks[Cue.WreckModel()];
        const float Age = Display.Age(Cue.Born);
        if (Age >= Duration(Clip)) { continue; }
        const auto At = Center + FVector2D(Cue.WreckImpact.X, -Cue.WreckImpact.Y) * (.01 * Scale);
        DrawClip(Hud, int(Clip), Age, At, Scale, -FMath::RadiansToDegrees(Cue.WreckBearing()));
    }
    for (auto It=Feet.CreateIterator(); It; ++It) { if (It.Value().Seen != DrawNumber) { It.RemoveCurrent(); } }
}
