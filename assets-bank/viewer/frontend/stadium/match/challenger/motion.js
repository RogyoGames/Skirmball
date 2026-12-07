import {bounds, limit, heading} from '../athlete.js';
import {TrialLocomotion} from './locomotion-poses.js';
/* All foot contacts are stored on the court; drawing space faces up. */
const TrialMotion = (() => {
  const scale=.82;
  const clamp=(n,lo=0,hi=1)=>Math.max(lo,Math.min(hi,n));
  const smooth=n=>(n=clamp(n),n*n*(3-2*n));
  const mix=(a,b,t)=>a+(b-a)*t;
  const delta=(a,b)=>Math.atan2(Math.sin(a-b),Math.cos(a-b));
  const rotate=(x,y,a)=>[x*Math.cos(a)-y*Math.sin(a),x*Math.sin(a)+y*Math.cos(a)];
  const approach=(v,t,dt,seconds)=>mix(v,t,1-Math.exp(-dt/seconds));
  const angle=(x,y)=>Math.atan2(x,-y);

  // The foot moving towards the sideline leads a compact lateral step.
  // Oblique forward running blends continuously into this timing.
  function sideTravel(b){
    if(!b.aiming)return 0;
    const across=rotate(b.vx,b.vy,-b.yaw)[0]/Math.max(1,b.speed);
    return Math.sign(across)*smooth((Math.abs(across)-.35)/.48)*smooth(b.speed/28);
  }
  function halfStance(b){
    return 6.3+1.55*smooth(b.speed/41)+1.2*Math.abs(sideTravel(b))-1.10*b.forwardRun;
  }

  // The ground contact is the ball of the foot. A planted boot may
  // swivel around that point while the heel follows a short arc.
  const forefootOffset=2.8*scale;
  function groundContact(f){
    return {x:f.x+forefootOffset*Math.sin(f.yaw),y:f.y-forefootOffset*Math.cos(f.yaw)};
  }
  function steerSole(b,f,side,dt){
    // Use the pelvis' actual turn. The free shoe can look slightly
    // further along the bend; both filters retain state across footfalls.
    const lead=clamp(b.spin,-9,9)*(.009+.010*f.lift);
    const target=b.yaw+side*.018*(1-b.forwardRun)+lead;
    f.guide+=delta(target,f.guide)*(-Math.expm1(-dt/.020));
    f.yaw+=delta(f.guide,f.yaw)*(-Math.expm1(-dt/(.026-.009*f.lift)));
    if(f.anchor){
      f.x=f.anchor.x-forefootOffset*Math.sin(f.yaw);
      f.y=f.anchor.y+forefootOffset*Math.cos(f.yaw);
    }
  }

  class GroundStride {
    constructor(b){
      this.walkSwing=[];this.runSwing=[];
      this.lastStepped=-1;this.next=0;this.phase=0;this.steps=0;this.wake=true;
      this.feet=[-1,1].map(side=>{
        const home=this.home(b,side);
        return {...home,guide:home.yaw,anchor:groundContact(home),vx:0,vy:0,air:null,lift:0,contact:1,weight:.5};
      });
      this.transfer=0;this.balanceTarget=0;this.impact=[0,0];this.locked=-1;
    }
    home(b,side,lead=0){
      const sweep=clamp(b.pathTurn*lead,-1.15,1.15);
      const look=b.yaw+clamp(delta(b.wantedYaw,b.yaw),-lead*6,lead*6)+sweep;
      const travel=smooth(b.speed/41);
      const mixedPose=b.animation.pose;
      const width=halfStance(b)+Math.max(0,-side*mixedPose.roll)*1.6;
      const [x,y]=rotate(side*width*scale,(7.7-5.3*travel-1.6*b.run+2.4*b.forwardRun+side*.40)*scale,look);
      const lag=.067*(1-Math.exp(-lead/.067));
      // Forecast the landing along the curved path. A straight tangent
      // would put the next step outside a tight bend and force a late correction.
      const half=sweep*.5,chord=Math.abs(half)>.0001?Math.sin(half)/half:1;
      const gather=1-.22*Math.max(0,mixedPose.drop);
      const travelX=(b.wantX*lead+(b.vx-b.wantX)*lag)*gather;
      const travelY=(b.wantY*lead+(b.vy-b.wantY)*lag)*gather;
      const offset=rotate(travelX*chord,travelY*chord,half);
      const bx=clamp(b.x+offset[0],b.bounds.left,b.bounds.right);
      const by=clamp(b.y+offset[1],b.bounds.top,b.bounds.bottom);
      return {x:bx+x,y:by+y,yaw:b.yaw+side*.018*(1-b.forwardRun)};
    }
    finishLanding(b,index){
      const f=this.feet[index],air=f.air;
      if(!air||air.closing||air.bracing)return;
      // A late change of direction can leave too little leg reach to
      // wait for the full swing. Lower the nearer boot into a short
      // catch step from its actual position, without a second lift.
      const poseStart=mix(air.poseStart||0,1,clamp(air.age/air.duration));
      const target=this.home(b,index*2-1,.045);
      // Set down the advancing foot along its incoming tangent. Reaching
      // backwards for a new target halfway down produces a visible double take.
      const duration=.090, coast=duration*.43;
      const vx=f.vx,vy=f.vy,speed=Math.hypot(vx,vy);
      const blend=smooth(speed/115);
      const dx=mix(target.x-f.x,vx*coast,blend),dy=mix(target.y-f.y,vy*coast,blend);
      const reach=Math.min(1,15*scale/(Math.hypot(dx,dy)||1));
      const to={x:f.x+dx*reach,y:f.y+dy*reach};
      f.air={x:f.x,y:f.y,vx:f.vx,vy:f.vy,to,age:0,duration,poseStart,startLift:f.lift,closing:true};
    }
    place(b,index,period,settle=false){
      const foot=this.feet[index],side=index*2-1;
      const turn=smooth((Math.abs(b.spin)-.85)/3.5);
      const otherFoot=this.feet[1-index],other=otherFoot.air;
      if(turn>.03&&!settle&&!other&&this.lastStepped===index&&this.locked<0&&
          otherFoot.contact>foot.contact+.025)return false;
      // The next turning step waits for the recovering shoe to reach
      // its landing. Two simultaneous emergency steps look like one hop.
      if(other && !settle && (turn>.03 || b.pivot || other.turn>.15)){
        const [lx,ly]=rotate((foot.x-b.x)/scale,(foot.y-b.y)/scale,-b.yaw);
        const reach=Math.hypot(lx-side*6.2,ly-6.5);
        // Long support reaches release earlier, as the opposite boot is
        // descending. It completes that descent before the new foot peaks.
        const release=mix(.78,.68,b.curveStride)*(1-smooth((reach-13)/8));
        if(b.curveStride<.55)other.landingPriority=true;
        if(other.age<other.duration*release)return false;
        if(!other.closing&&other.age<other.duration*mix(.63,.39,b.curveStride))this.finishLanding(b,1-index);
      }
      const travel=sideTravel(b),shuffle=Math.abs(travel);
      const leading=side*travel>0;
      // The leading shoe opens the step gradually. The following shoe
      // has a shorter recovery, so it catches up before the split grows.
      const lateralDuration=leading?1.29+.12*b.run:.86+.12*b.run;
      const regular=period*mix(mix(.89,1.23,b.run),lateralDuration,shuffle);
      // A held curve has a regular alternating stride. Only an abrupt
      // direction change needs the short catch used for a cut.
      const duration=settle?.15:mix(regular,Math.min(regular,.20),turn*(1-b.curveStride));
      const afterTouch=mix((2*period-duration)*.48,leading?mix(.112,.070,b.run):mix(.095,.076,b.run),shuffle);
      const lead=settle?0:duration+afterTouch;
      const target=this.home(b,side,lead);
      // A turning recovery describes a small arc around the supporting
      // shoe. Its endpoints and endpoint velocities stay on the original step.
      const bend=settle?0:smooth((Math.abs(b.spin)-1.15)/5.5);
      // In overhead projection the recovering knee and shoe pass just
      // outside the jacket. The support width is unchanged at both ends.
      const passing=settle?0:(mix(1.05,3.8,b.run)-2.0*b.forwardRun*b.run)*(1-shuffle)*(1-.68*b.curveStride);
      // Flex the free leg behind the belt through the passing pose.
      // Moving the ankle and its frame together keeps the clamp attached.
      const heelRecovery=settle?0:5.1*b.forwardRun;
      const arc=rotate(side*scale*(passing+2.7*bend),scale*(heelRecovery-1.7*bend),b.yaw);
      foot.air={x:foot.x,y:foot.y,vx:foot.vx,vy:foot.vy,to:target,age:0,duration,
        startLift:foot.lift,settle,arc,turn};
      if(!settle){this.steps++;this.lastStepped=index;}
      return true;
    }
    brace(b){
      // Catch the body on a real support. A foot on the floor is never
      // teleported; a runner in flight finishes the nearest landing first.
      const along=(f)=>((f.x-b.x)*b.vx+(f.y-b.y)*b.vy)/Math.max(1,b.speed);
      const scores=this.feet.map(f=>(f.air?-30*(1-f.air.age/f.air.duration):45)+along(f));
      const i=scores[1]>scores[0]?1:0,f=this.feet[i],side=i*2-1;
      if(f.air){
        const at=rotate(side*9*scale,-8*scale,b.yaw);
        const dx=b.x+at[0]-f.x,dy=b.y+at[1]-f.y;
        const reach=Math.min(1,6.8*scale/(Math.hypot(dx,dy)||1));
        const poseStart=mix(f.air.poseStart||0,1,clamp(f.air.age/f.air.duration));
        f.air={x:f.x,y:f.y,vx:f.vx,vy:f.vy,poseStart,to:{x:f.x+dx*reach,y:f.y+dy*reach},
          age:0,duration:.056,startLift:f.lift,bracing:true};
      }
      this.next=1-i;this.phase=.62;this.locked=i;
      return i;
    }
    load(b,dt,period){
      let weights=[0,0],impulses=[0,0];
      this.feet.forEach((f,i)=>{
        if(f.air){f.contact=0;return;}
        f.contact+=dt;
        const u=f.contact/Math.max(.15,period);
        weights[i]=(.2+.8*smooth(u/.28))*(1-.79*smooth((u-.56)/.67));
        impulses[i]=smooth(u/.24)*(1-smooth((u-.36)/.65));
        if(this.locked===i){weights[i]=1;impulses[i]=Math.max(impulses[i],b.braking);}
      });
      const sum=weights[0]+weights[1],moving=smooth(b.speed/27);
      const intensity=Math.max(moving,b.braking);
      // Mid-swing is the broad part of single support. Begin handing
      // weight back before the next shoe lands, even at running cadence.
      const support=sum>.01?(weights[1]-weights[0])/sum:0;
      const swing=this.feet[0].lift-this.feet[1].lift;
      const desired=this.locked>=0?support:.84*swing+.16*support;
      this.balanceTarget=approach(this.balanceTarget,desired*intensity,dt,.028);
      this.transfer=approach(this.transfer,this.balanceTarget,dt,.036);
      for(let i=0;i<2;i++){
        this.feet[i].weight=sum?weights[i]/sum:0;
        this.impact[i]=approach(this.impact[i],impulses[i]*intensity,dt,.041);
      }
    }
    update(b,dt){
      this.feet.forEach((f,i)=>{
        f.previousX=f.x;f.previousY=f.y;
        steerSole(b,f,i*2-1,dt);
      });
      if(!b.pivot||b.pivot.age>.135)this.locked=-1;
      if(this.locked>=0){
        const f=this.feet[this.locked],side=this.locked*2-1;
        const [x,y]=rotate((f.x-b.x)/scale,(f.y-b.y)/scale,-b.yaw);
        // A collision or an oblique cut can carry the hip past the planted
        // forefoot early. Release the support while the knee can still flex.
        if(side*x < -1.6 || Math.hypot(x-side*8,y-4)>26.2)this.locked=-1;
      }
      const lateral=Math.abs(rotate(b.vx,b.vy,-b.yaw)[0]);
      const outerTravel=b.curveStride*Math.abs(b.pathTurn)*scale*halfStance(b);
      const strideLength=(mix(20.8,32.1,b.run)+6.0*b.forwardRun)*(1+.40*(b.boostDrive||0));
      const rate=(b.speed+.48*outerTravel)/(strideLength*(1-.18*clamp(lateral/90)));
      // A reversal gets a foot exchange even when forward speed passes zero.
      const pivot=Math.abs(b.spin)/2.3;
      const frequency=Math.max(rate,1.36*smooth((b.speed-1.6)/5),Math.min(3.55,pivot));
      const moving=frequency>.22;
      const period=1/clamp(frequency,1.38,4.0);
      if(moving){
        if(this.wake){
          const sideMotion=rotate(b.wantX,b.wantY,-b.yaw)[0];
          this.next=Math.abs(sideMotion)>18?(sideMotion>0?1:0):this.next;
          const commanded=Math.hypot(b.wantX,b.wantY);
          const startingRate=clamp(commanded/mix(20.8,32.1,smooth((commanded-48)/52)),1.42,3.8);
          if(this.place(b,this.next,.61/startingRate))this.next=1-this.next;
          this.phase=.43;this.wake=false;
        }else this.phase+=dt*frequency;
        const across=sideTravel(b),leading=across>0?1:0;
        const interval=1+(this.next===leading?.45:-.45)*Math.abs(across);
        if(this.phase>=interval){
          // An early recovery can already occupy the scheduled shoe.
          // Grant the beat to the other shoe or retain it until touchdown.
          let i=this.feet[this.next].air?1-this.next:this.next;
          if(Math.abs(b.spin)>1.3&&this.locked<0&&this.feet.every(f=>!f.air)){
            if(this.feet[1-i].contact>this.feet[i].contact+.025)i=1-i;
          }
          if(i!==this.locked&&!this.feet[i].air&&this.place(b,i,period)){
            this.next=1-i;this.phase-=interval;
          }else this.phase=interval;
        }
      }else{
        this.wake=true;this.phase=0;
        if(!this.feet.some(f=>f.air)){
          let i=this.next;
          const error=j=>{const h=this.home(b,j*2-1),f=this.feet[j];return Math.hypot(f.x-h.x,f.y-h.y)+3*Math.abs(delta(h.yaw,f.yaw));};
          if(error(1-i)>error(i))i=1-i;
          if(error(i)>.78){this.place(b,i,period,true);this.next=1-i;}
        }
      }
      // End double support before the pelvis has turned through either
      // sole. At an explicit reversal the planted forefoot carries the pivot.
      if(moving&&this.feet.every(f=>!f.air)){
        const [left,right]=this.feet,ahead=b.yaw+b.spin*.044;
        const clearance=(right.x-left.x)*Math.cos(ahead)+(right.y-left.y)*Math.sin(ahead);
        const turnLoad=Math.abs(b.spin)*Math.min(left.contact,right.contact);
        if((this.locked>=0&&clearance<8.5*scale)||(b.curveStride<.7&&Math.abs(b.spin)>1.7&&turnLoad>.13)){
          const i=this.locked>=0?1-this.locked:left.contact>=right.contact?0:1;
          if(this.place(b,i,Math.min(period,.21))){this.next=1-i;this.phase=.12;}
        }
      }
      if(moving){
        // Replant before a large pivot winds a leg across the body's centre.
        // On a normal straight stride the regular distance clock owns both feet.
        for(let i=0;i<2;i++){
          const foot=this.feet[i];if(foot.air||i===this.locked)continue;
          const side=i*2-1,[lx,ly]=rotate(foot.x-b.x,foot.y-b.y,-b.yaw);
          const extension=Math.hypot(lx/scale-side*6.2,ly/scale-6.5);
          const turn=smooth((Math.abs(b.spin)-1.4)/3.2);
          const urgent=side*lx<mix(2.8+1.6*turn,-6.5,b.curveStride)*scale ||
            extension>mix(25.5-5.0*turn,33.0,b.curveStride);
          if(urgent){
            const recovery=Math.min(period,.20);
            if(this.place(b,i,recovery)){this.next=1-i;this.phase=.35;}
          }
        }
      }
      const [swingL,swingR]=this.feet.map(f=>f.air);
      if(b.curveStride<.65&&Math.abs(b.spin)>2&&swingL&&swingR&&!swingL.closing&&!swingR.closing){
        const leftPhase=swingL.age/swingL.duration,rightPhase=swingR.age/swingR.duration;
        if(Math.abs(leftPhase-rightPhase)<.27)
          this.finishLanding(b,leftPhase===rightPhase?1-this.lastStepped:leftPhase>rightPhase?0:1);
      }
      const swings=this.feet.map(f=>f.air);
      const flying=swings.map(Boolean);
      this.feet.forEach((f,i)=>{
        const a=f.air;if(!a)return;
        a.rate=approach(a.rate||1,a.landingPriority&&!a.closing&&!a.bracing?1.28:1,dt,.033);
        a.age=Math.min(a.age+dt*a.rate,a.duration);const t=a.age/a.duration;
        // Ease the landing target into place before the forefoot takes weight.
        if(t<.90&&!a.bracing&&!a.closing){
          const remaining=a.duration-a.age;
          const travel=sideTravel(b),leading=(i*2-1)*travel>0;
          const afterTouch=mix(period*mix(.53,.34,b.run),leading?mix(.112,.070,b.run):mix(.095,.076,b.run),Math.abs(travel));
          const lead=(!moving||a.settle)?0:remaining+afterTouch;
          const target=this.home(b,i*2-1,lead);
          const k=1-Math.exp(-dt*(1-smooth((t-.54)/.36))/.03);
          a.to.x=mix(a.to.x,target.x,k);a.to.y=mix(a.to.y,target.y,k);
        }
        // Authored timing separates the lifted recovery from the reaching foot.
        const [advance,height]=TrialLocomotion.flight(t,b.run,this.walkSwing,this.runSwing);
        const u=a.closing||a.bracing||a.settle ? smooth(t) : advance;
        // Match the heel's incoming velocity at lift-off and when an
        // airborne recovery shortens. The tangent fades out at touchdown.
        const tangent=a.duration*t*(1-t)*(1-t);
        f.x=mix(a.x,a.to.x,u)+a.vx*tangent;
        f.y=mix(a.y,a.to.y,u)+a.vy*tangent;
        if(a.arc){
          const bow=Math.sin(Math.PI*t)**2;
          f.x+=a.arc[0]*bow;f.y+=a.arc[1]*bow;
        }
        f.lift=(1-u)*a.startLift+((a.closing||a.bracing)?0:height*(a.settle?.23:1));
        if(t>=1){f.air=null;f.lift=0;}
      });
      this.feet.forEach((f,i)=>{
        if(!flying[i])return;
        const side=i*2-1,[lx,ly]=rotate(f.x-b.x,f.y-b.y,-b.yaw);
        // A newly released heel may already be outside its ordinary
        // swing lane. Wind in that initial excursion over the first part
        // of the step instead of snapping the ankle inside on frame one.
        const a=swings[i],release=1-smooth(a.age/(a.duration*.47));
        const start=rotate((a.x-b.x)/scale,(a.y-b.y)/scale,-b.yaw);
        const inside=3.9-release*Math.max(0,3.9-side*start[0]);
        const x=side*Math.max(inside,side*lx/scale),y=ly/scale;
        const tx=x-side*6.2,ty=y-6.5;
        const initialReach=Math.hypot(start[0]-side*6.2,start[1]-6.5);
        const radius=25.3+release*Math.max(0,initialReach-25.3);
        // Enter the reach limit with a continuous tangent rather than
        // freezing the extended toe until the torso catches up with it.
        const distance=Math.hypot(tx,ty), band=3.0;
        const edge=clamp((distance-radius+band)/(2*band));
        const limited=distance>=radius+band ? radius : distance-band*edge*edge;
        const reach=distance>0 ? limited/distance : 1;
        let localX=side*6.2+tx*reach,localY=6.5+ty*reach;
        // A release inherited from an extended lateral support may
        // briefly lead far behind the belt. Flex into the outer reach
        // envelope before the following contact.
        const span=Math.hypot(localX,localY);
        if(span>32.2){
          const u=clamp((span-32.2)/5.2);
          const allowed=span>=37.4 ? 34.8 : span-2.6*u*u;
          localX*=allowed/span;localY*=allowed/span;
        }
        const [wx,wy]=rotate(localX*scale,localY*scale,b.yaw);
        f.x=b.x+wx;f.y=b.y+wy;
      });
      // During a pivot the airborne foot travels around the support side.
      // Keep their tracks distinct while preserving every planted contact.
      // Carry clearance from the previous sample on the same swing. A
      // change of supporting foot must not reassign an existing correction
      // to the other ankle in a single frame.
      this.feet.forEach((f,i)=>{
        const a=swings[i];if(!a)return;
        const keep=Math.exp(-dt/.105);
        a.rawX=f.x;a.rawY=f.y;
        f.x+=(a.clearX||0)*keep;f.y+=(a.clearY||0)*keep;
      });
      const [left,right]=this.feet,ax=Math.cos(b.yaw),ay=Math.sin(b.yaw);
      const gap=(right.x-left.x)*ax+(right.y-left.y)*ay,count=flying[0]+flying[1];
      if(count){
        // Share corrections by swing height, transferring them smoothly
        // as the other foot lifts or lands.
        const mobility=this.feet.map((f,i)=>flying[i] ? .001 + f.lift : 0);
        const total=mobility[0]+mobility[1],share=mobility.map(m=>m/total);
        if(gap<7.7*scale){
          this.feet.forEach((f,i)=>{
            const k=(i*2-1)*(7.7*scale-gap)*share[i];f.x+=ax*k;f.y+=ay*k;
          });
        }
        this.clearSoles(b,share);
      }
      this.feet.forEach((f,i)=>{
        if(flying[i]){
          const a=swings[i];a.clearX=f.x-a.rawX;a.clearY=f.y-a.rawY;
          f.anchor=f.air?null:groundContact(f);
        }
        f.vx=(f.x-f.previousX)/dt;f.vy=(f.y-f.previousY)/dt;
      });
      this.load(b,dt,period);
      b.animation.advance(b,period,dt);
    }
    clearSoles(b,share){
      const [left,right]=this.feet;
      const dx=right.x-left.x,dy=right.y-left.y;
      if(dx*dx+dy*dy>(52*scale)**2)return;
      // The visible sole fits around a heel-to-toe segment. Its centre
      // is .8 units in front of the ankle and its half-length is 4.1.
      // Use the body's lateral axis for the whole pass: a nearest-point
      // normal flips when an airborne boot travels past the other heel.
      const ax=Math.cos(b.yaw),ay=Math.sin(b.yaw);
      const l=left.yaw-b.yaw,r=right.yaw-b.yaw;
      const ls=Math.sin(l),rs=Math.sin(r),lc=Math.cos(l),rc=Math.cos(r);
      const fore=dx*ay-dy*ax+.8*scale*(rc-lc);
      const foreGap=Math.abs(fore)-4.1*scale*(Math.abs(rc)+Math.abs(lc));
      const clearance=12.4*scale;
      const nearby=1-smooth((foreGap-clearance)/(17*scale));
      const sideGap=dx*ax+dy*ay+.8*scale*(rs-ls)-4.1*scale*(Math.abs(rs)+Math.abs(ls));
      const shift=nearby*Math.max(0,clearance-sideGap);
      left.x-=ax*shift*share[0];left.y-=ay*shift*share[0];
      right.x+=ax*shift*share[1];right.y+=ay*shift*share[1];
    }
    local(b){
      return this.feet.map(f=>{
        const [x,y]=rotate(f.x-b.x,f.y-b.y,-b.yaw);
        return [x/scale,y/scale,delta(f.yaw,b.yaw),f.lift];
      });
    }
  }

  class Motor{
    constructor(x,y,yaw=0,bounds={left:0,right:480,top:0,bottom:308}){
      this.x=x;this.y=y;this.yaw=this.wantedYaw=yaw;this.bounds=bounds;
      this.vx=this.vy=this.wantX=this.wantY=this.speed=this.spin=0;
      this.forwardRun=0;this.run=this.bank=this.stride=this.upper=this.ready=0;this.aiming=false;
      this.cutGather=0;this.leanDemand=0;this.lastTravel=null;this.stickTurn=0;this.pathTurn=0;this.curveStride=0;this.pivot=null;this.braking=0;this.braceSide=0;this.rebound=0;
      this.animation=new TrialLocomotion.PosePlayer();
      this.feet=new GroundStride(this);this.turnSign=1;
    }
    update(input,dt,bounds,target=null){
      this.bounds=bounds;
      const length=Math.hypot(input.x,input.y),strength=clamp(length);
      const moving=strength>.075,ix=moving?input.x/length:0,iy=moving?input.y/length:0;
      const requestedRun=smooth((strength-.62)/.28);
      const sprintDrive=smooth((strength-.84)/.16);
      const gaitSpeed=moving?mix(48*clamp(strength/.57,.22,1),96,requestedRun)+12*sprintDrive:0;
      if(input.aim&&!this.aiming)this.aimHeading=this.yaw;
      this.aiming=Boolean(input.aim);
      if(this.aiming&&input.aimHeading!=null)this.aimHeading=input.aimHeading;
      const gaze=target&&input.aimHeading==null?angle(target.x-this.x,target.y-this.y):this.aimHeading??this.yaw;
      const travel=moving?angle(ix,iy):this.wantedYaw;
      this.animation.readStick(this,travel,moving,dt);
      // A real stick need not deliver a new sample every simulation tick.
      // Accumulate small heading increments; classify flicks by their angle,
      // not by a rate that would double on every other tick at 60 Hz.
      const turnAngle=moving&&this.lastTravel!==null?delta(travel,this.lastTravel):0;
      const hasCut=Boolean(this.animation.cut);
      const tracking=moving&&!this.aiming&&!hasCut&&Math.abs(turnAngle)<.49;
      this.stickTurn=approach(this.stickTurn,tracking?turnAngle/dt:0,dt,.074);
      this.pathTurn=approach(this.pathTurn,this.stickTurn*smooth(this.speed/40),dt,.043);
      const bend=tracking?smooth((Math.abs(this.pathTurn)-.80)/1.80):0;
      this.curveStride=approach(this.curveStride,bend,dt,bend>this.curveStride?.075:.042);
      this.lastTravel=moving?travel:null;
      if(this.aiming){
        this.wantedYaw=input.facingHeading??(input.holdFacing?this.yaw:gaze);
      }else if(moving)this.wantedYaw=travel;
      let error=delta(this.wantedYaw,this.yaw);
      const against=(ix*this.vx+iy*this.vy)/Math.max(this.speed,1);
      if(!this.pivot&&!this.aiming&&moving&&this.speed>31&&against<-.62&&Math.abs(error)>1.94){
        const foot=this.feet.brace(this),side=foot*2-1;
        if(Math.abs(error)>2.98){
          const local=this.feet.local(this)[foot];
          // At a true reversal either turn is possible. Turn around the
          // expected heel, including the small remaining braking distance.
          const contactY=this.feet.feet[foot].air?-8:local[1];
          this.turnSign=contactY+this.speed*.038/scale<0?-side:side;
        }else this.turnSign=Math.sign(error);
        if(this.animation.cut){
          this.animation.cut.direction=this.turnSign;
          this.animation.cut.support=foot;
        }
        this.pivot={age:0,fromX:this.vx/this.speed,fromY:this.vy/this.speed,side,run:this.run};
      }
      if(this.pivot){
        const p=this.pivot;p.age+=dt;
        const changedBack=ix*p.fromX+iy*p.fromY>.55;
        if(this.aiming||!moving||changedBack||p.age>.38)this.pivot=null;
      }
      if(Math.abs(error)>Math.PI-.09)error=Math.abs(error)*this.turnSign;
      else if(Math.abs(error)>.15)this.turnSign=Math.sign(error);
      const reversing=Boolean(this.pivot);
      const turnRate=reversing?13.5:8.7;
      const desiredSpin=clamp(error*(reversing?16:12),-turnRate,turnRate);
      const cut=this.animation.cut;
      // The command bends the velocity immediately. Hips gather over
      // the supporting shoe, then unwind through an oblique cut.
      const cutting=cut&&!reversing&&!this.aiming;
      const omega=cutting?approach(this.spin,desiredSpin,dt,.033):desiredSpin;
      const oldYaw=this.yaw;this.yaw+=omega*dt;this.spin=delta(this.yaw,oldYaw)/dt;
      // The first input sample brakes the old velocity. Speed builds in
      // the new direction as the planted leg turns the hips through it.
      const alignment=Math.cos(delta(this.wantedYaw,this.yaw));
      const facing=this.aiming?1:reversing?smooth((alignment-.03)/.80):mix(.32,1,smooth((alignment+.45)/1.25));
      // A forward drive lengthens the stride while there is room to follow
      // through. Fade it on a bend, a cut or a sideways aiming step.
      const curvature=Math.max(Math.abs(this.pathTurn),Math.abs(this.spin),Math.abs(this.stickTurn));
      const aligned=1-smooth((Math.abs(delta(travel,this.yaw))-.12)/.5);
      const forwardDemand=moving&&!hasCut&&!reversing
        ? requestedRun*aligned*(1-smooth((curvature-.28)/1.07)) : 0;
      this.forwardRun=approach(this.forwardRun,forwardDemand,dt,forwardDemand>this.forwardRun?.080:.045);
      const response=!moving?.040:reversing&&alignment<.12?.038:mix(.067,.050,this.forwardRun);
      const p=this.pivot;
      if(p)this.braceSide=p.side;
      this.braking=approach(this.braking,p?smooth(p.age/.038)*(1-smooth((p.age-.096)/.085)):0,dt,.020);
      this.rebound=approach(this.rebound,p?smooth((p.age-.109)/.078)*(1-smooth((p.age-.204)/.13)):0,dt,.028);
      const compression=cutting?cut.strength*(1-smooth((cut.age/cut.duration-.30)/.45)):0;
      this.cutGather=approach(this.cutGather,compression,dt,compression>this.cutGather?.023:.048);
      this.boostDrive=(input.boost||0)*smooth((Math.hypot(input.x,input.y)-.23)/.65);
      const stepSpeed=(1+1.18*this.boostDrive)*(gaitSpeed+24*this.forwardRun*sprintDrive)*facing*(1-.26*this.cutGather);
      this.wantX=ix*stepSpeed;this.wantY=iy*stepSpeed;
      const previousVx=this.vx,previousVy=this.vy;
      this.vx=approach(this.vx,this.wantX,dt,response);this.vy=approach(this.vy,this.wantY,dt,response);
      if(!moving&&Math.hypot(this.vx,this.vy)<.7)this.vx=this.vy=0;
      const oldX=this.x,oldY=this.y;
      if(input.drive){this.vx=input.drive.x;this.vy=input.drive.y;}
      this.x=clamp(this.x+this.vx*dt,bounds.left,bounds.right);
      this.y=clamp(this.y+this.vy*dt,bounds.top,bounds.bottom);
      if(input.constrain)input.constrain(this,oldX,oldY);
      if(target){
        const dx=this.x-target.x,dy=this.y-target.y,d=Math.hypot(dx,dy);
        if(d<34){const nx=d?dx/d:0,ny=d?dy/d:1;this.x=target.x+nx*34;this.y=target.y+ny*34;
          const inward=Math.min(0,this.vx*nx+this.vy*ny);this.vx-=nx*inward;this.vy-=ny*inward;}
      }
      if((this.x===bounds.left&&this.vx<0)||(this.x===bounds.right&&this.vx>0))this.vx=0;
      if((this.y===bounds.top&&this.vy<0)||(this.y===bounds.bottom&&this.vy>0))this.vy=0;
      this.speed=Math.hypot(this.vx,this.vy);
      this.run=approach(this.run,requestedRun*smooth((this.speed-48)/36),dt,.105);
      // Project actual acceleration onto the athlete's right. A shallow
      // weave therefore loads the inside edge even with little yaw error.
      const lateralAcceleration=((this.vx-previousVx)*Math.cos(this.yaw)+(this.vy-previousVy)*Math.sin(this.yaw))/dt;
      const rolling=Math.tanh(lateralAcceleration/150)*smooth((this.speed-10)/74)*(1-.83*this.braking);
      this.leanDemand=approach(this.leanDemand,rolling,dt,.025);
      this.bank=approach(this.bank,this.leanDemand,dt,.058);
      this.ready=approach(this.ready,((this.aiming&&!input.lowered)||input.fire)?1:0,dt,.078);
      // The weapon follows the shortest arc while the player's strafe heading stays planted.
      const upperGoal=this.aiming?delta(gaze,this.yaw):0;
      this.upper=delta(this.upper+delta(upperGoal,this.upper)*(1-Math.exp(-dt/.037)),0);
      this.animation.prepareSupport(this);
      this.feet.update(this,dt);
      const feet=this.feet.local(this),drive=rotate(this.vx,this.vy,-this.yaw);
      const stance=2*halfStance(this);
      const swing=this.speed>1?((feet[1][0]-feet[0][0]-stance)*drive[0]+(feet[1][1]-feet[0][1]-.8)*drive[1])/this.speed:0;
      this.stride=approach(this.stride,Math.tanh(swing/mix(17.2,28,this.run)),dt,.052);
    }
    pose(shot=0){
      const feet=this.feet.local(this),v=rotate(this.vx,this.vy,-this.yaw);
      return {feet,forwardRun:this.forwardRun,gesture:{...this.animation.pose},drive:this.speed>1?v.map(n=>n/this.speed):[0,-1],stride:this.stride,
        run:Math.max(this.run,(this.pivot?.run||0)*this.braking),move:clamp(this.speed/48),
        support:this.feet.transfer,impact:this.feet.impact.slice(),brake:this.braking,rebound:this.rebound,braceSide:this.braceSide,
        bank:this.bank,twist:this.upper,ready:this.ready,shot};
    }
  }
  return {Motor,rotate,scale,forefootOffset,clamp,smooth,mix};
})();

export {TrialMotion};
