#pragma once
#include "CoreMinimal.h"

class AMatchController;
class SWidget;

class FMatchMenu
{
public:
    static TSharedPtr<SWidget> Open(AMatchController& Owner);
    static TSharedPtr<SWidget> OpenLocal(AMatchController& Owner);
    static void Close(AMatchController& Owner, TSharedPtr<SWidget>& Menu);
};
