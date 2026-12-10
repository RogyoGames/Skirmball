#pragma once

#include "CoreMinimal.h"

struct FSeatSample;

namespace Skirmball::RefereeInputPlayout
{
    // One referee step still consumes one intent. Only copies of an already-applied neutral intent can be retired.
    int32 Select(TConstArrayView<FSeatSample> Pending, const FSeatSample& Applied);
}
