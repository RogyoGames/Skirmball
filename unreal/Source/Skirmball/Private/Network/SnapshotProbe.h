#pragma once
struct FMatchFrame;

#if !UE_BUILD_SHIPPING
void RecordSnapshot(const FMatchFrame& Frame);
#endif
