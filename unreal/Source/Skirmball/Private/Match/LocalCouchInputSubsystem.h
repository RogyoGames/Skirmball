#pragma once

#include "Subsystems/GameInstanceSubsystem.h"
#include "LocalCouchInputSubsystem.generated.h"

class IInputProcessor;

UCLASS()
class ULocalCouchInputSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

private:
    TSharedPtr<IInputProcessor> Listener;
    FDelegateHandle ConnectionHandle;
};
