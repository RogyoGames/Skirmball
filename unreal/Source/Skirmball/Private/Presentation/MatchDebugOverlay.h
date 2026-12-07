#pragma once
#include "CoreMinimal.h"

class AMatchController;
class SWidget;

class FMatchDebugOverlay
{
public:
    void Toggle(AMatchController& Owner, bool bPerformance);
    void CloseHelp(AMatchController& Owner);
    void Remove(AMatchController& Owner);
private:
    TSharedPtr<SWidget> Help;
    TSharedPtr<SWidget> Performance;
};
