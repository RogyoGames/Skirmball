#include "Modules/ModuleManager.h"
#include "Misc/NetworkVersion.h"
#include "Network/MatchProtocol.h"

class FSkirmballModule final : public FDefaultGameModuleImpl
{
public:
    void StartupModule() override
    {
        FDefaultGameModuleImpl::StartupModule();
        const FGuid Protocol(0x51c4e245, 0x7d63490f, 0xbb0fde61, 0xfc0960a8);
        FNetworkVersion::RegisterNetworkCustomVersion(Protocol, Skirmball::MatchProtocolVersion,
            Skirmball::MatchProtocolVersion, TEXT("SkirmballProtocol"));
    }
};

IMPLEMENT_PRIMARY_GAME_MODULE(FSkirmballModule, Skirmball, "Skirmball");
