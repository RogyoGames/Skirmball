#pragma once

#include <functional>

namespace Skirmball { class FSportMatch; }

// Rehearse the animation feedback after all rules for this 120 Hz step have completed.
using FRulePoseStep = std::function<void(Skirmball::FSportMatch&, int)>;

int WriteBallTrace(const char* Cases, const char* Output, bool WithSockets = false, const FRulePoseStep& AfterStep = {});
int WriteExhibitionTrace(int Steps, const char* Output, int FirstShotStep = -1, const FRulePoseStep& AfterStep = {});
#ifdef SKIRMBALL_RIG_REHEARSAL
int RunRigRehearsal(bool Exhibition, const char* Program, const char* Scenario, const char* Output);
#endif
