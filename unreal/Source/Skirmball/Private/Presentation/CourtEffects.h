#pragma once

#include "CoreMinimal.h"
#include "UObject/ObjectPtr.h"
#include "ProjectileDrawing.h"

struct FMatchView;
class AHUD;
class UCanvas;
class UTexture2D;
class FReferenceCollector;
namespace Skirmball
{
class FSportMatch;
struct FWreckStyle;
struct FChallengerSockets;
}

class FCourtEffects
{
  public:
    void Load(FCombatFieldDrawing& Field);
    void Collect(FReferenceCollector &Collector);
    void DrawFlightShadow(AHUD& Hud, FVector2D Ground, float Scale) const;
    void DrawThrownDevice(AHUD& Hud, FVector2D Ground, float Scale, bool Mobile, float Flight) const;
    void DrawGround(AHUD &Hud, const FCombatFieldView& Field, const Skirmball::FSportMatch &Match, FVector2D Origin, float Scale, float Fraction) const;
    void DrawMuzzle(AHUD& Hud, int Seat, const FMatchView& View, const Skirmball::FSportMatch* Local,
                    const Skirmball::FChallengerSockets& Sockets, FVector2D Athlete, float Scale, float PoseTime, float Behind) const;
    void DrawProjectiles(const FCombatFieldView& Field, const Skirmball::FSportMatch& Match, FVector2D Origin, float Scale, float Fraction) const;
    void DrawProjectiles(const FCombatFieldView& Field, const FMatchView& View, FVector2D Origin, float Scale) const;
    void DrawContacts(AHUD& Hud, const FCombatFieldView& Field, const FMatchView& View, const Skirmball::FSportMatch* Local,
                      FVector2D Origin, float Scale);
    void DrawGround(AHUD& Hud, const FCombatFieldView& Field, const FMatchView& View, FVector2D Origin, float Scale) const;
    void DrawDamageLabels(AHUD& Hud, float Scale) const;
    static void DrawDash(UCanvas &Canvas, FVector2D At, FVector2D Heading, float Distance, float Scale);
    static void DrawBoundaryWave(AHUD& Hud, FVector2D Start, FVector2D End, float Remaining, FLinearColor Team, float Scale);

  private:
    void DrawWreck(AHUD& Hud, const Skirmball::FWreckStyle& Style, FVector2D At, float Scale, float Age, float Cleaning) const;
    void DrawWarning(const FCombatFieldView& Field, FVector2D At, float Scale, float Radius, float Age) const;
    void DrawSurfaceContact(AHUD& Hud, FVector2D At, float Scale, int Team, int Style, float Radius, float Age) const;
    FProjectileDrawing Projectiles;
    void DrawImpact(AHUD& Hud, const FCombatFieldView& Field, FVector2D At, float Scale, bool Blast, bool Critical, int Value, float Radius, float Age);
    struct FDamageLabel { FVector2D At; int Value; bool bCritical; float Age; };
    TArray<FDamageLabel, TInlineAllocator<16>> Labels;
    FName LabelGlyphs[3][10];
    void DrawFrame(AHUD &Hud, FName Name, float Age, FVector2D At, float Angle, FVector2D Size,
                   FLinearColor Tint, const FCombatFieldView* Field = nullptr) const;
    TArray<TObjectPtr<UTexture2D>> Pages;
    TMap<FName, int32> ClipByName;
    TObjectPtr<UTexture2D> Soot;
    TObjectPtr<UTexture2D> Ring;
};
