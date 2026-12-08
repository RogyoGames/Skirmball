#pragma once
#include "ArenaGeometry.h"

namespace Skirmball
{
struct FChallenger;

struct FChallengerActionPose
{
    int Equipment, Team, Gesture;
    bool Carrying, Gathering, Healing, Boosted, Down;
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
    static FChallengerPose Read(const FChallenger& Body);
    static FChallengerPose Sample(const FChallengerPose& Start, const FChallengerPose& End, float Fraction);
    void Write(float (&Channels)[32]) const;
};
}
