#pragma once
#include "Engine/LocalPlayer.h"
#include "SportLocalPlayer.generated.h"

UCLASS()
class USportLocalPlayer : public ULocalPlayer
{
    GENERATED_BODY()
public:
    virtual FString GetGameLoginOptions() const override;
    int PreferredTeam = -1;
    FInputDeviceId MatchPad = INPUTDEVICEID_NONE;
    bool bCouchActive = true;
    bool bSimulatedSeat = false;
    bool bPadMissing = false;
};
