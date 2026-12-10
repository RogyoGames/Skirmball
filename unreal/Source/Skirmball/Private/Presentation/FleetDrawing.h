#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectPtr.h"

namespace Skirmball { class FStadiumFleet; class FSportMatch; }
class AHUD;
class FReferenceCollector;
class UTexture2D;
struct FMatchView;
class FCombatFieldDrawing;
struct FCombatFieldView;
enum class EOrdnanceLayer { Shadow, Projectile, Impact };

class FFleetDrawing
{
public:
    UTexture2D* Portrait(int Role, FBox2f& UV, FVector2D& Size) const;
    void Load(FCombatFieldDrawing& Field);
    void DrawOrdnance(AHUD& Hud, const FCombatFieldView& Field, const FMatchView& Display, const Skirmball::FSportMatch* Local,
                      FVector2D Origin, float Scale, float Fraction, EOrdnanceLayer Layer) const;
    void Collect(FReferenceCollector& Collector);
    void Draw(AHUD& Hud, const FMatchView& MatchView, const Skirmball::FStadiumFleet* LocalFleet, FVector2D Center, float Scale, float Fraction);
private:
    struct FRapidFeet
    {
        FVector2D Ground = FVector2D::ZeroVector;
        double Time = -1.;
        float Facing = 0.f, Age = 0.f, Speed = 0.f, Phase = 0.f;
        int Gait = 10, Sector = 0;
        uint32 Seen = 0;
        int Sample(FVector2D Position, float Heading, double Seconds, float ActionAge, TConstArrayView<uint8> Contacts, float& Cycles);
    };
    void DrawClip(AHUD& Hud, int Clip, float Seconds, FVector2D Center, float Scale, float Angle, float Opacity = 1.f,
                  const FCombatFieldView* Field = nullptr) const;
    TMap<uint32, FRapidFeet> Feet;
    TArray<uint8> FootContacts;
    uint32 DrawNumber = 0;
    TArray<TObjectPtr<UTexture2D>> Sheets;
    TObjectPtr<UTexture2D> Medic;
};
