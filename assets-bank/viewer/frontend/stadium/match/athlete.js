import {BallArt} from './ball-art.js';
import {CapacityPoses} from './challenger/capacity-poses.js';
import {CombatDash} from './challenger/dash.js';
import {TrialEquipment} from './challenger/equipment.js';
import {TrialMotion} from './challenger/motion.js';
import {TrialRig} from './challenger/rig.js';
import {BallFlight} from './flight.js';
import {Handling} from './handling.js';
import {PassMotion} from './pass-motion.js';
import {BallTackle} from './tackle.js';
import {WingCover} from './wing-cover.js';
const Court = {w:840,h:440,left:26,right:814,top:29,bottom:411,goalTop:175,goalBottom:265,pass:259};
const bounds={left:Court.left+12,right:Court.right-12,top:Court.top+12,bottom:Court.bottom-12};
const limit=(v,min=0,max=1)=>Math.max(min,Math.min(max,v));
const between=(a,b)=>Math.hypot(a.x-b.x,a.y-b.y);
const heading=(x,y)=>Math.atan2(x,-y);
const angleDelta=(a,b)=>Math.atan2(Math.sin(a-b),Math.cos(a-b));
const teamNames=['Jade','Corail'];
class Athlete {
  static items=['rifle','pistol','sniper','grenade','turret','boost','heal'];
  static guns=['rifle','pistol','sniper','grenade'];
  constructor(id,team,x,y) {
    this.id=id;this.team=team;this.number=0;
    this.motor=new TrialMotion.Motor(x,y,team?-Math.PI/2:Math.PI/2,bounds);
    this.dash=new CombatDash.Dash();this.carry=new TrialEquipment.Carry('rifle');
    this.aimYaw=this.motor.yaw;this.items=['rifle','grenade','heal'];this.credits=12;this.health=3;this.down=0;this.shot=9;this.lock=null;this.pendingKit=0;
    this.gather=null;this.throwMotion=null;this.charge=null;this.last={};this.kick={x:0,y:0};
    this.healing=false;this.healMount=0;this.nextHeal=0;this.boost=0;this.boostTime=0;this.boostReady=0;
    this.cover=new WingCover();this.guarding=false;this.guardYaw=this.motor.yaw;
    this.guardTarget=null;this.guardWeight=0;this.brace=0;this.firstTouch=false;
    this.shove=null;
    this.cache=null;
  }
  get x(){return this.motor.x} get y(){return this.motor.y}
  world(point){
    const c=Math.cos(this.motor.yaw)*TrialMotion.scale,s=Math.sin(this.motor.yaw)*TrialMotion.scale;
    return {x:this.x+c*point[0]-s*point[1],y:this.y+s*point[0]+c*point[1]};
  }
  track(end){
    const v=this.motor,course=Math.hypot(v.vx,v.vy)>3?heading(v.vx,v.vy):v.yaw;
    return PassMotion.track(course,heading(end.x-this.x,end.y-this.y));
  }
  shotTime(){
    return Handling.mix(-.76,-.13,Handling.ramp(this.charge.age,0,.48))*(.52+.48*BallFlight.charge(this.charge.age));
  }
  pose(match){
    if(this.cache)return this.cache;
    const owner=match.ball.owner===this.id;
    const shot=this.shot,item=this.carry.item,gun=Athlete.guns.includes(item);
    const p=this.motor.pose(gun?Math.exp(-shot*29)*.7:0);
    Object.assign(p,{worldYaw:this.motor.yaw,item,twoHanded:this.carry.twoHanded,carryPhase:this.carry.phase,
      flash:gun?Math.max(0,1-shot/.075):0,actionAge:shot,action:CapacityPoses.sample(item,shot),
      healMount:this.healMount,healPulse:this.healing?.5+.5*Math.sin(match.time*8):0,dose:1,thrust:this.boost,
      braced:this.brace*(1-this.cover.exposure),guard:this.guardWeight});
    CombatDash.actionPose(p,this.dash,this.brace,this.cover.exposure,this.cover.end||1);
    if(this.shove)BallTackle.react(p,this.shove);
    const action=this.throwMotion;
    if(owner&&this.gather&&this.gather.age<.19&&(!action||action.waiting)){
      p.sport=Handling.state(this.gather.pickup?'pickup':'catch',this.gather.age,true);
    }else if(action&&!action.waiting){
      const direction=PassMotion.relative(action.track,p.worldYaw);
      p.sport=Handling.state(action.gesture,action.time,true,action.power,direction);
      p.sport.held&&=owner;p.sport.possessed&&=owner;
    }else if(owner&&this.charge?.key==='shot'){
      p.sport=Handling.state('shot',this.shotTime(),true,BallFlight.charge(this.charge.age));
    }else{
      p.sport=Handling.state('carry',0,owner);
    }
    if(!p.sport.pass)p.gesture.shoulder+=1.75*p.sport.twist;
    if(p.run>.1)p.gesture.armLeft*=1-.28*p.sport.weight*p.run;
    if(p.sport.pass&&!p.sport.fromChest)this.alignStroke(p,action);
    p.solvedRig=TrialRig.solve(p);
    return this.cache=p;
  }
  alignStroke(p,action){
    const time=action.time,blend=Handling.ramp(time,-8/120,-2/120)*(1-Handling.ramp(time,1/120,8/120));
    if(!blend||time===0)return;
    const raw=TrialRig.core(p);Handling.apply(raw,p);
    const target=action.track.target,ray=[Math.sin(target),-Math.cos(target)];
    let release=action.start;
    if(!release){
      // A live runner can turn during the wind-up. Estimate the release on
      // this stride, then use the measured socket for the follow-through.
      const atRelease={...p,sport:Handling.state(action.gesture,0,true,action.power,p.sport.pass)};
      const future=TrialRig.core(atRelease);Handling.apply(future,atRelease);
      release=BallArt.world(this,future.ball);
      release.x-=this.motor.vx*time;release.y-=this.motor.vy*time;
    }
    const here=BallArt.world(this,raw.ball),scale=TrialMotion.scale;
    const speed=action.strokeSpeed??120;
    p.sport.pass.stroke=Handling.rotate((release.x+ray[0]*time*speed-here.x)*blend/scale,
      (release.y+ray[1]*time*speed-here.y)*blend/scale,-p.worldYaw);
  }
  socket(match){
    const rig=this.pose(match).solvedRig;
    if(this.gather&&this.gather.age<Handling.joinFrames/Handling.hz)
      return BallArt.intake(this,this.gather,rig);
    return BallArt.world(this,rig.ball);
  }
  changeKit(step){
    const items=this.items,index=items.indexOf(this.carry.item);
    this.carry.item=items[(index+step+items.length)%items.length];
    this.shot=9;this.cache=null;
  }
  leaveDefence(){
    this.cover.leave();this.guarding=false;this.guardTarget=null;this.cache=null;
  }
  move(input,m,dt){
    this.stepX=this.x;this.stepY=this.y;this.dashStep=0;
    this.shot+=dt;this.cache=null;
    if(this.gather){this.gather.age+=dt;if(this.gather.age>=.19)this.gather=null;}
    if(this.throwMotion?.released){
      this.throwMotion.time+=dt;
      if(this.throwMotion.time>.50)this.throwMotion=null;
    }
    if(this.down>0){this.down-=dt;if(this.down<=0){const x=this.team?Court.right-72:Court.left+72;
      this.motor=new TrialMotion.Motor(x,220+(this.number-1.5)*34,this.team?-Math.PI/2:Math.PI/2,bounds);
      this.shove=null;this.dash=new CombatDash.Dash();this.health=3;}
      this.last=input;return;}
    const cycling=Math.sign(input.kit||0);
    if(cycling&&cycling!==this.last.kit&&!input.fire)this.pendingKit=cycling;
    if(this.pendingKit&&!input.fire&&!m.turrets.some(d=>d.owner===this.id&&d.age<0)){
      this.changeKit(this.pendingKit);this.pendingKit=0;
    }
    if(!input.fire)this.firedThisPress=false;
    const item=this.carry.item,self=item==='heal'||item==='boost';
    const owner=m.ball.owner===this.id;
    if(!owner&&input.through&&!this.last.through){
      this.cover.leave();this.guarding=true;this.guardYaw=this.motor.yaw;
    }
    if(!input.through||owner){this.guarding=false;this.guardTarget=null;}
    if(!owner&&!this.guarding&&input.shot&&!this.last.shot)this.cover.toggle(this,m.walls,input);
    if(input.dash&&!this.last.dash||Math.hypot(this.kick.x,this.kick.y)>8)this.cover.leave();
    const protectedCamp=m.protectedAt(this);
    const cover=this.cover.face?this.cover.step(this,input,!protectedCamp&&!self&&(input.fire||input.pressure>.16),m,dt):null;
    this.brace=limit(this.brace+(this.cover.face?1:-1)*dt*9);
    this.guardWeight=limit(this.guardWeight+(this.guarding?1:-1)*dt*8);
    const activate=(input.pressure||0)>.16&&!((this.last.pressure||0)>.16);
    if(self&&activate&&!this.guarding){
      if(item==='heal'){this.healing=!this.healing;this.nextHeal=m.time+1;this.shot=0;}
      if(item==='boost'&&m.time>=this.boostReady){this.boostTime=5;this.boostReady=m.time+15;this.shot=0;}
    }
    this.boostTime=Math.max(0,this.boostTime-dt);
    this.boost+=(Number(this.boostTime>0)-this.boost)*(1-Math.exp(-dt*20));
    this.healMount=limit(this.healMount+(this.healing?1:-1)*dt/.23);
    if(this.healing&&m.time>=this.nextHeal){this.health=Math.min(3,this.health+1);this.nextHeal=m.time+1;}
    const aim=!protectedCamp&&!self&&!this.guarding&&((input.pressure||0)>.16||Boolean(input.fire)||cover?.fire);
    const stick=Math.hypot(input.rx||0,input.ry||0);
    if(aim&&!this.wasAiming)this.aimYaw=this.motor.yaw;
    let desired=stick>.2?heading(input.rx||0,input.ry||0):this.aimYaw;
    if(aim&&(input.pressure||0)>.9&&(!cover||cover.exposed)){
      const enemies=m.players.filter(p=>p.team!==this.team&&m.canTarget(this,p)&&between(p,this)<335);
      const old=m.players[this.lock];
      const ref=stick>.2?desired:this.aimYaw;
      const inCone=enemies.filter(p=>Math.abs(angleDelta(heading(p.x-this.x,p.y-this.y),ref))<.56);
      inCone.sort((a,b)=>Math.abs(angleDelta(heading(a.x-this.x,a.y-this.y),ref))-Math.abs(angleDelta(heading(b.x-this.x,b.y-this.y),ref)));
      const target=inCone[0]||(stick<.2&&enemies.includes(old)?old:null);
      this.lock=target?.id??null;if(target)desired=heading(target.x-this.x,target.y-this.y);
    }else this.lock=null;
    if(cover){
      const offset=stick>.2||this.lock!==null?angleDelta(desired,cover.yaw):0;
      desired=cover.yaw+(cover.exposed?limit(offset,-Math.PI/4,Math.PI/4):0);
    }
    if(this.guarding){
      const carrier=m.players[m.ball.owner];
      if(carrier&&carrier.team!==this.team){
        this.guardTarget=carrier.id;this.guardYaw=heading(carrier.x-this.x,carrier.y-this.y);
      }else if(this.guardTarget!==null){
        this.guardTarget=null;this.guardYaw=this.motor.yaw;
      }
      desired=this.guardYaw;
    }
    if(aim)this.aimYaw=desired;this.wasAiming=aim;
    let x=input.x||0,y=input.y||0;
    if(this.charge&&this.charge.key!=='pass'){x*=.29;y*=.29;}
    const mag=Math.hypot(x,y);
    if(mag>1){x/=mag;y/=mag;}
    if(input.dash&&!this.last.dash)this.dash.press({x,y},this.motor.yaw);
    const strafe=Boolean(aim||this.guarding||cover);
    this.dash.update(dt,this.motor,strafe);
    this.carry.update(this.guarding||protectedCamp&&!self?1:strafe?0:Math.hypot(x,y),dt);
    if(strafe&&mag>.78){x*=.75/mag;y*=.75/mag;}
    const forced=Math.hypot(this.kick.x,this.kick.y)>8;
    const shove=BallTackle.drive(this,dt);
    const firing=!protectedCamp&&!self&&!this.guarding&&(input.fire||cover?.fire)&&(!cover||cover.exposed);
    this.motor.update({x,y,aim:strafe,aimHeading:desired,fire:!!firing,boost:this.boost,
      constrain:m.constrain,drive:forced?this.kick:shove||(this.dash.active?this.dash.drive:cover?.drive)},dt,bounds);
    if(!shove&&!forced&&this.dash.powered)this.dashStep=Math.hypot(this.x-this.stepX,this.y-this.stepY);
    this.kick.x*=Math.exp(-dt*5);this.kick.y*=Math.exp(-dt*5);
    if(this.dash.active&&this.dash.trails.length)this.dash.recordPosition(this.motor);
    if(firing&&(item==='rifle'||!this.firedThisPress) && this.shot>CapacityPoses.profiles[item].cooldown && this.carry.phase<.18){
      if(!m.fire(this))return;
      this.cover.pendingShot=false;this.firedThisPress=true;this.shot=0;this.cache=null;
    }
  }
}

export {Court, bounds, limit, between, heading, angleDelta, teamNames, Athlete};
