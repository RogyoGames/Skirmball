#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectPtr.h"

namespace Skirmball { class FSportMatch; }
class AHUD;
class FReferenceCollector;
class UTexture2D;
struct FMatchView;

class FBallDrawing
{
public:
    void Load();
    void Collect(FReferenceCollector& Collector);
    void Sample(const FMatchView& View, const Skirmball::FSportMatch* Local, FVector2D Origin, float Scale, float Fraction);
    void DrawShadow(AHUD& Hud) const;
    void DrawSlipstream(AHUD& Hud) const;
    void DrawShell(AHUD& Hud) const;
private:
    void Blit(AHUD& Hud, UTexture2D* Art, FVector2D Position, FVector2D Size, float Degrees, FLinearColor Color) const;
    void DrawCampBreak(AHUD& Hud) const;

    FVector2D Origin{};
    float Scale = 0.f;
    bool bVisible = false;
    bool bFlying = false;
    FVector2D Ground{};
    FVector2D Center{};
    float Height = 0.f;
    float Bearing = 0.f;
    float ShellDegrees = 0.f;
    float ExitProgress = 1.f;
    FVector2D ExitCenter{};
    float ExitHeight = 0.f;
    float ExitYaw = 0.f;
    TObjectPtr<UTexture2D> Shell;
    TObjectPtr<UTexture2D> Disc;
};
