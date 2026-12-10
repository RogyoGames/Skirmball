#pragma once
#if !UE_SERVER
#include "Widgets/SCompoundWidget.h"

class AArenaGameMode;
class AMatchController;

class SCouchLabPanel : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SCouchLabPanel) {}
        SLATE_ARGUMENT(AMatchController*, Owner)
    SLATE_END_ARGS()

    void Construct(const FArguments& Arguments);
private:
    TSharedRef<SWidget> PlayerRow(int Slot);
    TWeakObjectPtr<AArenaGameMode> Mode;
};
#endif
