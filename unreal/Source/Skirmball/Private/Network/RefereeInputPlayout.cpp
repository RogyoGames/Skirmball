#include "RefereeInputPlayout.h"
#include "MatchController.h"

int32 Skirmball::RefereeInputPlayout::Select(TConstArrayView<FSeatSample> Pending, const FSeatSample& Applied)
{
    constexpr int32 BufferedCommands = 2;
    if (Pending.Num() <= BufferedCommands || Applied.Held || Applied.Focus || Applied.Receiver) { return 0; }

    int32 Selected = 0;
    uint32 Expected = Applied.Sequence + 1u;
    while (Pending.Num() - Selected > BufferedCommands)
    {
        const auto& Input = Pending[Selected];
        if (Input.Sequence != Expected || Pending[Selected + 1].Sequence != Expected + 1u ||
            Input.Held || Input.Pressed || Input.Released || Input.Focus || Input.FocusPressed || Input.Receiver ||
            Input.X != Applied.X || Input.Y != Applied.Y || Input.AimX != Applied.AimX || Input.AimY != Applied.AimY)
        {
            break;
        }
        ++Selected;
        ++Expected;
    }
    return Selected;
}
