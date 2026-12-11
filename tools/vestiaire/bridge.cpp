#include "SportMatch.h"
#include "SportCourt.h"
#include <memory>

using namespace Skirmball;
#define API(name) extern "C" __attribute__((export_name(#name)))
extern "C" __attribute__((import_module("rig"), import_name("advance"))) void advanceRig(int seat, float* frame);
extern "C" __attribute__((import_module("rig"), import_name("resolve"))) void resolveRig(int seat, float* frame);

namespace {
std::unique_ptr<FSportMatch> match;
std::array<FSeatCommand, FSportMatch::MaxPlayers> commands{};
float drawing[4][32]{};
float state[64]{};
FChallenger& body(int seat) { return const_cast<FChallenger&>(match->Player(seat)); }
struct LabPose : IMatchPoseEvaluator {
    bool pending[4]{};
    void CompleteStep(FSportMatch& game) override {
        for (int i=0; i<4; ++i) {
            game.WriteChallengerDrawing(i,FChallengerPose::Read(game.Player(i)),game.ElapsedSeconds(),drawing[i]);
            advanceRig(i,drawing[i]);
            pending[i]=true;
        }
    }
    void ResolveSockets(FSportMatch& game,int seat) override {
        if (!pending[seat]) return;
        float values[9]{};
        resolveRig(seat,values);
        game.CompleteChallengerPose(seat,{{values[0],values[1]},{values[2],values[3]},{values[4],values[5]},values[7],int(values[8])});
        pending[seat]=false;
    }
} poses;
}
API(reset) void reset() {
    match=std::make_unique<FSportMatch>(2);
    match->EnableFleet(false);
    match->SetEndlessPractice(true);
    match->SeedRules(12345);
    commands={};
    poses=LabPose{};
}
API(equip) void equip(int seat,int slot,int item) {
    auto& kit=body(seat).Kit;
    kit.Select(slot);
    kit.ReplaceStarting(static_cast<ECapacity>(item));
}
API(select_slot) void select_slot(int seat,int slot) { body(seat).Kit.Select(slot); }
API(start_health) void start_health(int seat,int amount) { body(seat).Health=std::clamp(amount,1,FPersonalCapacity::MaximumHealth); }
API(range_seat) void range_seat(int seat,int pilot) {
    auto& p=body(seat);
    const float side=pilot<2?1.f:-1.f;
    FPoint at=seat==pilot?FPoint{-side*7.f,0}:p.Team==body(pilot).Team?FPoint{-side*14.f,7}:FPoint{side*(seat%2?7.f:2.f),seat%2?4.f:-4.f};
    p.Place(at);
    p.Facing=p.Sight={seat/2==pilot/2?side:-side,0};
    p.Health=FPersonalCapacity::MaximumHealth;
    p.Personal.Recover();
}
API(place) int place(int seat,int mode) {
    auto& p=body(seat);
    auto& room=match->Room(p.Team);
    if (mode==0) return match->SetLockerApproach(seat);
    if (p.IsDown() || match->Ball().Carrier==seat) return 0;
    const auto at=room.ToLocal(room.Station(2*(seat%2)));
    p.CrossLockerThreshold(true);
    p.Place(room.ToWorld({at.X+(at.X<0?1.38f:-1.38f),at.Y}));
    p.Facing=UnitDirection(room.Station(2*(seat%2))-p.Position,{1,0});
    return 1;
}
API(input) void input(int seat,float x,float y,float a,float b,int held,int pressed,int released,int focus,int focusEdge,int receiver) {
    const auto& p=body(seat);
    auto& c=commands[seat];
    c={{x,y},{a,b},uint8_t(held),uint8_t(pressed),uint8_t(released),int8_t(receiver),uint8_t(focus),bool(focusEdge)};
    if (p.bInLocker) {
        const auto& room=match->Room(p.Team);
        c.Move=room.ToWorld({x,y})-room.ToWorld({0,0});
        c.Aim={};
        c.Held &= ~Shot; c.Pressed &= ~Shot; c.Released &= ~Shot;
    }
}
API(step) void step(int mask) { match->StepLocal(commands,uint8_t(mask),&poses); }
API(player) float* player(int seat) {
    const auto& p=body(seat);
    const auto& room=match->Room(p.Team);
    match->WriteChallengerDrawing(seat,FChallengerPose::Read(p),match->ElapsedSeconds(),drawing[seat]);
    std::copy_n(drawing[seat],32,state);
    const auto loc=room.ToLocal(p.Position);
    const auto front=room.ToLocal(p.Position+p.Facing)-loc;
    float extra[]={float(p.Health),float(p.bInLocker),loc.X,loc.Y,front.X,front.Y,float(p.Kit.Selection()),
        float(p.Kit.Item(0)),float(p.Kit.Item(1)),float(p.Kit.Item(2)),float(room.OfferInReach(seat%2,p.Position,p.Facing)),
        float(p.bGroundAim),p.GroundPoint.X,p.GroundPoint.Y,float(p.bWeaponCursor),p.WeaponCursor.X,p.WeaponCursor.Y,
        float(p.Lock),float(p.Receiver),float(p.Personal.Shield()),float(p.Personal.Reflector()),float(p.Personal.HealRemaining),p.Personal.Deflection};
    std::copy_n(extra,sizeof(extra)/sizeof(float),state+32);
    return state;
}
API(station) float* station(int team,int index) {
    const auto& room=match->Room(team);
    const auto at=room.ToLocal(room.Station(index));state[0]=at.X;state[1]=at.Y;
    const auto gate=FSportCourt::Gate(4+team);state[2]=gate.X;state[3]=gate.Y;
    return state;
}
API(board) float* board() {
    auto& b=match->Ball();
    float frame[]={match->ElapsedSeconds(),float(match->Score(0)),float(match->Score(1)),b.Position.X,b.Position.Y,b.Height,
        b.OrientationRadians,float(b.Carrier),float(match->NumShots()),float(match->NumEffects()),float(match->NumEmitters()),
        float(match->NumWarnings()),float(match->WaitingForKickoff()),float(match->Result().SecondsLeft())};
    std::copy_n(frame,14,state);return state;
}
API(object) float* object(int kind,int index) {
    if(kind==0){const auto& a=match->Projectile(index);state[0]=a.Position.X;state[1]=a.Position.Y;state[2]=a.Velocity.X;state[3]=a.Velocity.Y;state[4]=a.Style;state[5]=a.Team;}
    if(kind==1){const auto& a=match->Effect(index);state[0]=a.Position.X;state[1]=a.Position.Y;state[2]=a.Radius;state[3]=match->ElapsedSeconds()-a.BornSeconds;state[4]=a.Kind;state[5]=a.Duration();}
    if(kind==2){const auto& a=match->Emitter(index);state[0]=a.Position.X;state[1]=a.Position.Y;state[2]=a.Heading.X;state[3]=a.Heading.Y;state[4]=a.bMobile;state[5]=a.Owner;state[6]=a.DeployAge;state[7]=a.Cooldown;state[8]=a.bOffensive;state[9]=a.bReleased;}
    if(kind==3){const auto& a=match->Warning(index);state[0]=a.Center.X;state[1]=a.Center.Y;state[2]=a.Radius;state[3]=a.Delay;state[4]=a.bArtillery;state[5]=a.Team;}
    return state;
}
