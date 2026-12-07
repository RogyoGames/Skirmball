#include "Modules/ModuleManager.h"
#include "Misc/NetworkVersion.h"

class FSkirmballModule final : public FDefaultGameModuleImpl
{
public:
    void StartupModule() override
    {
        FDefaultGameModuleImpl::StartupModule();
        // Bump when the wire layout or shared rule semantics are incompatible with previous clients.
        constexpr int32 ProtocolVersion = 1;
        const FGuid Protocol(0x51c4e245, 0x7d63490f, 0xbb0fde61, 0xfc0960a8);
        FNetworkVersion::RegisterNetworkCustomVersion(Protocol, ProtocolVersion, ProtocolVersion, TEXT("SkirmballProtocol"));
    }
};

IMPLEMENT_PRIMARY_GAME_MODULE(FSkirmballModule, Skirmball, "Skirmball");
