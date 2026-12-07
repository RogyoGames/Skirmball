#pragma once
#if !UE_SERVER
class ULocalPlayer;
enum class ESportGamepadFamily { Unknown, Xbox, PlayStation };

class FGamepadPrompts
{
public:
    static ESportGamepadFamily Family(const ULocalPlayer* Player);
};
#endif
