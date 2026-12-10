#pragma once
struct FMatchFrame;

#if !UE_BUILD_SHIPPING
class AMatchState;
void RecordSnapshot(const FMatchFrame& Frame);
void RecordFrameDelivery(const AMatchState& State);
#if UE_SERVER
namespace Skirmball { class FSportMatch; }
void RecordAuthorityScanStarts(const Skirmball::FSportMatch& Match);
void RecordAuthorityRobotMotion(const FMatchFrame& Frame);
void RecordAuthorityProjectileMotion(const FMatchFrame& Frame);
#endif
#endif
