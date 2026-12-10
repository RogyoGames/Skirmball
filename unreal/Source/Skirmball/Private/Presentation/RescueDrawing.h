#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectPtr.h"

class AHUD;
class FReferenceCollector;
class UCanvas;
class UTexture2D;
struct FMatchView;
struct FChallengerGesture;
namespace Skirmball { class FSportMatch; }

struct FPatientScan
{
    FVector2D Axis = FVector2D::ZeroVector;
    float Front = 0.f;
    float Progress = 0.f;
    bool bDelivery = false;
    bool Active() const { return Progress > 0.f && Progress < 1.f; }
};

// Each rescue is sampled once on the match display clock, then drawn at its stadium depths.
class FRescueDrawing
{
public:
    void Load();
    void Collect(FReferenceCollector& Collector);
    void DrawShadows(AHUD& Hud, const FMatchView& View, const Skirmball::FSportMatch* Match,
                     FVector2D Center, float Scale, float Fraction);
    void DrawVehicles(AHUD& Hud, UCanvas& Canvas, float Scale) const;
    void DrawImpact(AHUD& Hud, const FChallengerGesture& Gesture, float Age, FVector2D Center, float Scale) const;
    void DrawStamp(AHUD& Hud, FVector2D Ground, float Age, float Scale, bool Home) const;
    const FPatientScan& Patient(int Seat) const { return Patients[Seat]; }
private:
    struct FVehicle
    {
        FVector2D Above, ScanTarget;
        float Angle, Progress;
        int Seat;
    };
    TArray<FVehicle, TInlineAllocator<8>> Vehicles;
    FPatientScan Patients[8]{};
    TObjectPtr<UTexture2D> Hull, Shadow, Reader, LitReader, Beam, Impact, AquaStamp, CoralStamp;
};
