import {limit} from './athlete.js';
import {oval} from './court.js';
import {Handling} from './handling.js';
const PassMotion = (() => {
  // Forward bearings use a shoulder sweep in radians. Side and rear bearings
  // use wrist and guide offsets from the left shoulder in the runner's frame.
  const directions = {
    front:      {angle:0,   sweep:-.32, releaseFlex:.72, twist:.20},
    frontRight: {angle:45,  sweep:-.52, releaseFlex:.80, twist:.74},
    right:      {angle:90,  wrist:[10,-13], guide:[-10,-17], ball:[.55,-1],   twist:.86},
    backRight:  {angle:135, wrist:[1,15],   guide:[-20,-1],  ball:[-.35,1],   twist:-.82},
    back:       {angle:180, wrist:[-7,16],  guide:[-19,-2],  ball:[-.32,1],   twist:-.56},
    backLeft:   {angle:225, wrist:[-13,12], guide:[-15,-7],  ball:[-.95,.5],  twist:-.40},
    left:       {angle:270, wrist:[-18,-1], guide:[-9,-9],   ball:[-1,-.15],  twist:-.28},
    frontLeft:  {angle:315, sweep:-.72, releaseFlex:.74, twist:.04}
  };
  const opening=-.25;
  const wrap=a=>Math.atan2(Math.sin(a),Math.cos(a));
  const compass=Object.values(directions);
  function track(course,target){
    const eighth=Math.round(wrap(target-course)/(Math.PI/4));
    return {key:compass[(eighth+8)%8],course,target};
  }
  function relative(track,yaw){
    return {key:track.key,course:wrap(track.course-yaw),bearing:wrap(track.target-yaw)};
  }
  function state(time,withBall,direction){
    const {ramp,clamp}=Handling;
    const weight=(withBall?1:ramp(time,opening-.08,opening))*(1-ramp(time,.105,.28));
    const turn=ramp(time,opening,-.015)*(1-ramp(time,.035,.23));
    const state={pass:direction,time,weight,tucked:1-ramp(time,opening,0),
      twist:direction.key.twist*turn*weight,held:withBall&&time<=0,possessed:withBall&&time<=0};
    if(direction.key.sweep!==undefined){
      // The glove loosens just before the ball leaves the pectoral. Most
      // of the arm opening and the shoulder turn happen after separation.
      const apex=12/Handling.hz;
      state.fromChest=true;
      state.tucked=1-ramp(time,0,apex);
      state.open=ramp(time,-.04,apex)*(1-ramp(time,apex,.25));
      state.palmCup=weight*(1-ramp(time,-.035,.055));
      state.twist=direction.key.twist*weight*ramp(time,0,apex)*(1-ramp(time,apex,.25));
    }else{
      const progress=clamp((time-opening)/-opening);
      state.open=progress*progress*(2-progress);
    }
    return state;
  }
  // Recover the visible bend from the wrist and an outside elbow guide.
  // Both links can foreshorten in the overhead view, within their suit lengths.
  function solveElbow(shoulder,wrist,guide){
    const dx=wrist[0]-shoulder[0],dy=wrist[1]-shoulder[1],reach=Math.hypot(dx,dy);
    if(reach<.001)return guide;
    const x=dx/reach,y=dy/reach,gx=guide[0]-shoulder[0],gy=guide[1]-shoulder[1];
    const upper=10.3999,lower=9.9999;
    const along=Handling.clamp(gx*x+gy*y,Math.max(0,reach-lower),Math.min(upper,reach));
    const limit=Math.sqrt(Math.max(0,Math.min(upper**2-along**2,lower**2-(reach-along)**2)));
    const across=Handling.clamp(-gx*y+gy*x,-limit,limit);
    return [shoulder[0]+x*along-y*across,shoulder[1]+y*along+x*across];
  }
  // Rotate both links from the actual carry on this stride. The wrist follows
  // the turning forearm, so opening the glove never extends the hand separately.
  function openForwardArm(shoulder,carryElbow,carryHand,open,key){
    const upperX=carryElbow[0]-shoulder[0],upperY=carryElbow[1]-shoulder[1];
    const lowerX=carryHand[0]-carryElbow[0],lowerY=carryHand[1]-carryElbow[1];
    const carryFlex=Math.atan2(upperX*lowerY-upperY*lowerX,upperX*lowerX+upperY*lowerY);
    const turn=key.sweep*open;
    const elbow=Handling.offset(shoulder,[upperX,upperY],turn);
    const wrist=Handling.offset(elbow,[lowerX,lowerY],turn+(key.releaseFlex-carryFlex)*open);
    return {elbow,wrist};
  }
  function guideSideOrBackArm(s,shoulder,elbow,wrist){
    const {key,course,bearing}=s.pass,{offset,mix}=Handling;
    const recovery=Handling.ramp(s.time,.055,.23);
    const u=s.open*(1-recovery),v=1-u;
    const dir=[Math.sin(bearing),-Math.cos(bearing)];
    const end=offset(shoulder,key.wrist,course),guide=offset(shoulder,key.guide,course);
    const follow=1.5*Math.sin(Math.min(1,Math.max(0,s.time)/.06)*Math.PI*.5)*(1-recovery);
    const hand=end.map((n,i)=>v**3*wrist[i]+3*v*v*u*guide[i]+3*v*u*u*(n-6*dir[i])+u**3*n+follow*dir[i]+(s.pass.stroke?.[i]||0));
    const reach=Math.hypot(hand[0]-shoulder[0],hand[1]-shoulder[1]);
    if(reach>20.30){
      for(let i=0;i<2;i++)hand[i]=mix(shoulder[i],hand[i],20.30/reach);
    }
    const pole=offset(shoulder,[-9.4,key.wrist[1]*.42],course);
    return {wrist:hand,elbow:solveElbow(shoulder,hand,elbow.map((n,i)=>mix(n,pole[i],u)))};
  }
  function extend(s,shoulder,elbow,wrist,carryYaw,carryPalm){
    const {key,course,bearing}=s.pass;
    if(s.fromChest)return {...openForwardArm(shoulder,elbow,wrist,s.open,key),yaw:carryYaw,palm:carryPalm};
    const arm=guideSideOrBackArm(s,shoulder,elbow,wrist);
    const axis=bearing-Math.PI/2,travel=1-s.tucked;
    // An oval has two equivalent tips. Use the nearest one to avoid a spin.
    const rest=course-1.21,finish=rest+.5*wrap(2*(axis-rest));
    const yaw=carryYaw+wrap(finish-carryYaw)*travel;
    const local=Handling.rotate(-key.ball[0],-key.ball[1],course-finish);
    const palm=Math.atan2(5.22*local[1],8.75*local[0]);
    return {...arm,yaw,palm:carryPalm+wrap(palm-carryPalm)*travel};
  }
  const front={key:directions.front,course:0,bearing:0};
  return {track,relative,state,extend,front};
})();

export {PassMotion};
