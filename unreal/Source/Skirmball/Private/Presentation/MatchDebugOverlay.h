#pragma once
#include "CoreMinimal.h"

class AMatchController;
class SWidget;

class FMatchDebugOverlay
{
public:
    void InitializePerformance(AMatchController& Owner);
    void TogglePerformance();
    void ToggleHelp(AMatchController& Owner);
    void CloseHelp(AMatchController& Owner);
    void Remove(AMatchController& Owner);
private:
#if !UE_SERVER
    TSharedPtr<class IInputProcessor> Shortcut;
    TSharedPtr<class SMatchFrameHistogram> Histogram;
    TSharedPtr<SWidget> Help;
    TSharedPtr<SWidget> PerformanceLayer;
#endif
};
