#include "SportLocalPlayer.h"
#include "Misc/CommandLine.h"

FString USportLocalPlayer::GetGameLoginOptions() const
{
    int Team = PreferredTeam;
#if !UE_BUILD_SHIPPING
    FString Ordering;
    if (FParse::Value(FCommandLine::Get(), TEXT("SkirmballSeatProbe="), Ordering))
    {
        const int Index = GetIndexInGameInstance();
        if (Ordering.IsValidIndex(Index) && (Ordering[Index] == '0' || Ordering[Index] == '1'))
        {
            Team = Ordering[Index] - '0';
        }
    }
#endif
    FString Options = Super::GetGameLoginOptions();
    if (Team == 0 || Team == 1)
    {
        if (!Options.IsEmpty()) { Options += TEXT("?"); }
        Options += FString::Printf(TEXT("SkirmTeam=%d"), Team);
    }
    return Options;
}
