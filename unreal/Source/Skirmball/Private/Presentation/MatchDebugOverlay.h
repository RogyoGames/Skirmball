#pragma once
#include "CoreMinimal.h"

class AMatchController;
class SWidget;

class FMatchDebugOverlay
{
public:
    void InitializePerformance(AMatchController& Owner);
    void TogglePerformance();
#if !UE_SERVER && !UE_BUILD_SHIPPING
    float VisiblePerformancePeakMs() const;
#endif
    bool ToggleCouchLab(AMatchController& Owner);
    bool CycleCouchDriver(AMatchController& Owner);
    bool BlocksCouchPointer();
    void CloseCouchLab(AMatchController& Owner);
    void ToggleHelp(AMatchController& Owner);
    void CloseHelp(AMatchController& Owner);
    void Remove(AMatchController& Owner);
private:
#if !UE_SERVER
    TSharedPtr<class IInputProcessor> Shortcut;
    TSharedPtr<class SMatchFrameHistogram> Histogram;
    TSharedPtr<SWidget> Help, CouchLayer, CouchPanel;
    uint8 PreviousCouchButtons = 0;
    uint8 CapturedCouchButtons = 0;
    TSharedPtr<SWidget> PerformanceLayer;
#endif
};
