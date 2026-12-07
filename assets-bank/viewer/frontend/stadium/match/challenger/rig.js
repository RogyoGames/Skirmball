import {between, heading} from '../athlete.js';
import {TrialEquipment} from './equipment.js';
import {TrialLocomotion} from './locomotion-poses.js';
import {Handling} from '../handling.js';
/* Orthographic skeleton. X and Y are on the floor, Z is height.
   A hinge angle can change while both manufactured link lengths stay fixed. */
const TrialRig = (() => {
  const clamp=(n,lo=0,hi=1)=>Math.max(lo,Math.min(hi,n));
  const add=(a,b)=>a.map((v,i)=>v+b[i]);
  const mix=(a,b,t)=>a.map((v,i)=>v+(b[i]-v)*t);
  const rotate=(a,t)=>[a[0]*Math.cos(t)-a[1]*Math.sin(t),a[0]*Math.sin(t)+a[1]*Math.cos(t)];
  const attach=(base,offset,yaw)=>add(base,rotate(offset,yaw));
  const dot=(a,b)=>a.reduce((total,x,i)=>total+x*b[i],0);
  const norm=a=>Math.hypot(...a);
  const lengths=[20.8,19.8];
  function hinge(top,end,side,lateral,kneeDrive,forwardRun){
    const vector=end.map((x,i)=>x-top[i]),distance=norm(vector);
    const axis=vector.map(x=>x/distance);
    // The knee travels over the boot in a sprint. Banking and side steps
    // use the wider flexion plane of the outside bearing.
    const open=.34-.16*lateral+.47*kneeDrive;
    const kneePlane=open+forwardRun*(.09+.09*kneeDrive-open);
    const pole=[side*kneePlane,-1,.04],along=dot(pole,axis);
    const across=pole.map((x,i)=>x-axis[i]*along),width=norm(across);
    const a=lengths[0],b=lengths[1];
    const x=(a*a-b*b+distance*distance)/(2*distance),y=Math.sqrt(Math.max(0,a*a-x*x));
    return top.map((v,i)=>v+axis[i]*x+across[i]*y/width);
  }
  function arm(side,shoulder,s,g){
    const suffix=side<0?'Left':'Right', aim=side===1?s.ready:0;
    const free=TrialEquipment.windowWeight(s.carryPhase||0,.53,.96);
    const carry=side===1?.49+.51*free:1, radians=TrialLocomotion.degrees;
    const pitch=(-.10+g['arm'+suffix]*radians*carry)*(1-aim)+.03*aim;
    const folded=g['elbow'+suffix]*radians;
    const flex=(.40*(1-s.move)+folded*(side===1?.73+.27*free:1)+.26*g['open'+suffix])*(1-aim)+1.08*aim;
    const open=g['open'+suffix], outside=Math.max(0,-side*g.balanceArm);
    const ax=side*(2.45+(2.9*open+outside*.72)*(1-.82*aim));
    const bx=side*(1.9+1.6*open+.24*outside)*(1-.70*aim);
    const shoulderRun=Math.sqrt(10.4**2-ax**2), foreRun=Math.sqrt(10.0**2-bx**2);
    const elbow=[shoulder[0]+ax,shoulder[1]-shoulderRun*Math.sin(pitch)];
    const wrist=[elbow[0]+bx,elbow[1]-foreRun*Math.sin(pitch+flex)+aim*s.shot*1.2];
    return {shoulder,elbow,wrist,open};
  }
  function core(s){
    const g=s.gesture, load=Math.max(g.loadLeft,g.loadRight);
    const reach=(g.reachRight-g.reachLeft)*.5;
    const pelvisYaw=-reach*(.10+.055*s.run)-g.twist*.075;
    const twoHanded=s.twoHanded??Number(Boolean(TrialEquipment.profiles[s.item||'rifle'].support));
    const carried=1-TrialEquipment.windowWeight(s.carryPhase||0,0,.4);
    // In the overhead projection a forward right arm leads with a negative shoulder yaw.
    // Read the same contact-timed keys as the arms so a cut or reversal cannot lose phase.
    const armSwing=(g.armLeft-g.armRight)*.5*TrialLocomotion.degrees;
    const torsion=armSwing*(.35+.14*s.run)*(1-.9*s.ready)*(1-.52*twoHanded*carried);
    const rifleStance=twoHanded*.24*carried;
    const throwingTurn=(s.sport?.twist||0)*(.62-.25*s.ready);
    const chestYaw=s.twist+torsion+g.twist*.17*(1-s.ready)+rifleStance+throwingTurn;
    const roll=clamp(g.roll+.24*g.cutLean,-.49,.49);
    const across=Math.sin(roll),breadth=Math.cos(roll);
    const hip=[s.support*(2.05-.40*s.run-.75*s.forwardRun)+g.belt*.55+g.shift*1.95,
      3.1+load*.65+g.drop*2.4];
    // Compress on contact, then carry shoulders and helmet forward as
    // the loaded leg extends. Both remain attached to the pelvic frame.
    const drivePitch=s.forwardRun*(1.15+.95*load);
    const kick=(s.shot||0)*(1.5-.65*twoHanded);
    const chest=[hip[0]+across*10.8+(s.lungeX||0),hip[1]+(s.lungeY||0)+kick-2.7-s.move*(.48+1.05*s.run)-drivePitch+1.3*g.drop];
    const head=attach(chest,[across*5.4,-1.9-.48*s.run+.4*g.drop],s.twist+(chestYaw-s.twist)*.72);
    const arms=[-1,1].map(side=>{
      const shoulder=rotate([side*11.7*breadth,-2.15-side*g.shoulder*.50],chestYaw-s.twist);
      const a=arm(side,shoulder,s,g);
      return {...a,shoulder:attach(chest,a.shoulder,s.twist),elbow:attach(chest,a.elbow,s.twist),wrist:attach(chest,a.wrist,s.twist)};
    });
    const grip=arms[1].wrist,weaponAngle=s.twist+(1-s.ready)*(.17+.16*s.run+reach*.08+g.twist*.07);
    const body={hip,chest,head,arms,pelvisYaw,chestYaw,grip,weaponAngle,load,roll,breadth};
    return Object.assign(body,TrialEquipment.place(s,body));
  }
  function solve(s){
    const r=core(s);
    Handling.apply(r,s);
    // Let each glove leave its grip before the two arms open into a marking stance.
    const guard=(s.guard||0)*r.release*(1-(s.sport?.weight||0));
    if(guard>0){
      for(const [i,a] of r.arms.entries()){
        const side=i*2-1;
        // Keep the elbows in front of the shoulder line and turn the forearms
        // back towards the lane. The leading glove opens a little on a sidestep.
        const lead=side*s.drive[0]*s.move;
        const elbow=attach(a.shoulder,[side*(5.9+.5*lead),-4.9-.5*lead],r.chestYaw);
        const wrist=attach(elbow,[side*(-2.6+.7*lead),-7-.6*lead],r.chestYaw);
        a.elbow=mix(a.elbow,elbow,guard);a.wrist=mix(a.wrist,wrist,guard);
      }
    }
    // A sliding shoulder plate follows the solved upper arm, including a hand fixed to a grip.
    // Project on the forward axis instead of taking an angle from a foreshortened bone.
    const forward=[Math.sin(r.chestYaw),-Math.cos(r.chestYaw)];
    for(const [i,a] of r.arms.entries()){
      const side=i*2-1;
      const reach=(a.elbow[0]-a.shoulder[0])*forward[0]+(a.elbow[1]-a.shoulder[1])*forward[1];
      a.plateYaw=r.chestYaw-side*.52*clamp(reach/10.4,-1,1);
      // A foreshortened forearm has little visible direction. Keep the knuckles in the
      // running pose until that direction reads; a planted palm takes its angle from the grip.
      const dx=a.wrist[0]-a.elbow[0],dy=a.wrist[1]-a.elbow[1];
      const length=Math.hypot(dx,dy),across=-forward[1]*dx+forward[0]*dy;
      const ahead=forward[0]*dx+forward[1]*dy;
      const free=r.chestYaw+(.95*across+side*(.72*(length-ahead)+.48))/(length+2);
      // The carry arc already supplies an unwrapped heading from the grip to the harness.
      const gripAngle=r.weaponAngle+(i===0?.85:-.12);
      const held=i===0?r.supportWeight:1-r.release;
      a.handYaw=free+held*(gripAngle-free);
    }
    const across=clamp((Math.abs(s.drive[0])-.35)/.48);
    const lateral=across*across*(3-2*across)*s.move;
    const legs=s.feet.map((foot,i)=>{
      const side=i*2-1;
      const hip=attach(r.hip,[side*9.15,1.1],r.pelvisYaw);
      const ankle=attach(foot.slice(0,2),[side*3.3,1.75],foot[2]);
      return {side,hip,ankle,foot,z:2.1+foot[3]*(4.7+6.8*s.run)*(1-.32*lateral)};
    });
    // Both hips share one height. At extreme reach the pelvis settles a
    // little before a rail can ever stretch to reach a planted boot.
    // Leave enough flexion for the knee to carry the passing pose.
    // A nearly straight link changes projected angle too fast at full reach.
    let height=38.2-1.05*s.run-r.load*(2.55+.90*s.run)-s.gesture.drop*4.4;
    for(const l of legs){
      const xy=Math.hypot(l.hip[0]-l.ankle[0],l.hip[1]-l.ankle[1]);
      const ceiling=l.z+Math.sqrt(Math.max(1,(lengths[0]+lengths[1]-1.3)**2-xy*xy));
      const overlap=Math.max(0,1.8-Math.abs(ceiling-height));
      height=Math.min(height,ceiling)-overlap*overlap/7.2;
    }
    for(const l of legs){
      l.top=[...l.hip,height];l.end=[...l.ankle,l.z];const sideName=l.side<0?'Left':'Right';
      const drive=s.gesture['drive'+sideName]+s.gesture['plant'+sideName]*.55+Math.max(0,-l.side*s.gesture.outsideKnee);
      l.knee=hinge(l.top,l.end,l.side,lateral,drive,s.forwardRun);
      const u=l.top.map((v,i)=>v-l.knee[i]),v=l.end.map((n,i)=>n-l.knee[i]);
      l.angle=Math.acos(clamp(dot(u,v)/(lengths[0]*lengths[1]),-1,1));
      // A single-rod strut bridges the knee on its outer face. The two
      // pins are 14.75 and 4.5 units from the hinge. Their distance stays
      // between 10.25 and 19.25 at every angle, inside the working stroke.
      const normal=[u[1]*v[2]-u[2]*v[1],u[2]*v[0]-u[0]*v[2],u[0]*v[1]-u[1]*v[0]];
      const outward=normal.map(x=>x*Math.sign(normal[0])*l.side*(3.25/norm(normal)));
      const pivot=add(l.knee,outward);
      const base=add(pivot,u.map(x=>x*14.75/lengths[0]));
      const pin=add(pivot,v.map(x=>x*4.5/lengths[1]));
      const axis=pin.map((x,i)=>x-base[i]),distance=norm(axis);
      l.strut={base,pin,length:distance,gland:base.map((x,i)=>x+axis[i]*9.95/distance)};

    }
    return {...r,legs,height};
  }
  return {core,solve,lengths};
})();

export {TrialRig};
