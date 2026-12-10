#pragma once

#include "CoreMinimal.h"
#include "UObject/ObjectPtr.h"

class UCanvas;
class UMaterialInstanceDynamic;
class FReferenceCollector;
struct FMatchView;
namespace Skirmball { class FStadiumFleet; }

// A viewport owns two aiming markers per couch controller and one shared pass receiver.
class FAssistMarkers
{
public:
    void Load();
    void Collect(FReferenceCollector& Collector);
    void Update(const FMatchView& View, TConstArrayView<int> LocalSlots, TConstArrayView<FVector2D> Positions,
                const Skirmball::FStadiumFleet* LocalFleet, float Fraction, float Seconds);
    void Draw(UCanvas& Canvas, FVector2D Origin, float Scale, bool Foreground) const;

private:
#if WITH_DEV_AUTOMATION_TESTS
    friend class FSkirmballAssistMarkersTest;
#endif
    struct FArc
    {
        TObjectPtr<UMaterialInstanceDynamic> Material;
        int Target = INDEX_NONE;
        FVector2D At = FVector2D::ZeroVector;
        float Acquired = 0.f, Width = 0.f, Angle = 0.f, Stroke = .117f;
        bool bForeground = false;

        void Update(int Id, FVector2D Point, float Radius, float Seconds, bool Foreground);
    };
    static constexpr int CouchLimit = 4;
    FArc Locks[CouchLimit], Placements[CouchLimit], Receiver;
    int SeatForSlot[CouchLimit] = {INDEX_NONE, INDEX_NONE, INDEX_NONE, INDEX_NONE};
    float PreviousSeconds = -1.f;
};
