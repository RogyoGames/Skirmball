#pragma once
#include "ArenaGeometry.h"

namespace Skirmball
{
struct FChallenger;
class FSportMatch;

class IMatchPoseEvaluator
{
public:
    virtual ~IMatchPoseEvaluator() = default;
    virtual void CompleteStep(FSportMatch& Match) = 0;
    virtual void ResolveSockets(FSportMatch& Match, int Seat) = 0;
};

// Body-relative sockets from the same completed pose as the referee geometry or the viewport sprite.
struct FChallengerSockets
{
    FPoint Carry, Outlet, Direction;
    float Seconds = -100.f;
    int Equipment = -1;
    bool Matches(int Item, float Now) const { return Equipment == Item && Now - Seconds <= .10f; }
};

struct FChallengerActionPose
{
    int Equipment, Team, Gesture;
    bool Carrying, Gathering, Boosted;
    float HealMount, Dose, KnockoutAge;
    float GestureAge, GesturePower, WeaponAge, Defence, ShotCharge;
    FPoint ThrowDirection, Contact;
    float ContactYaw;
    void Write(float (&Channels)[32]) const;
};

// The fixed-step body supplies these channels to the project's authored Challenger ink program.
struct FChallengerPose
{
    FPoint Position, Facing {1,0}, Sight {1,0}, Move;
    float DashTravel = 0;
    bool Dashing = false, Aiming = false, Guard = false, Braced = false;
    FPoint DashDirection {};
    float JumpHeight = 0.f;
    static FChallengerPose Read(const FChallenger& Body);
    static FChallengerPose Sample(const FChallengerPose& Start, const FChallengerPose& End, float Fraction);
    void Write(float (&Channels)[32]) const;
};
}
