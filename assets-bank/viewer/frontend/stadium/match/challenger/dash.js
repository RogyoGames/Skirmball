import {heading} from '../athlete.js';
const CombatDash = (() => {
  const smooth=x=>{x=Math.max(0,Math.min(1,x));return x*x*(3-2*x);};
  const trailHold=.09,trailFade=.42;
  const landing=.215,recovery=.60,maxBursts=3;
  const riseStart=.028,riseEnd=.081,fallStart=.165,fallEnd=.285,peakSpeed=540;
  // Both smoothstep ramps have mean height 1/2. Their areas plus the plateau
  // give the full open-court travel of one burst, independent of sample rate.
  const burstDistance=peakSpeed*((riseEnd-riseStart)/2+fallStart-riseEnd+(fallEnd-fallStart)/2);
  function weightsAt(t){
    return {load:smooth(t/.033)*(1-smooth((t-.038)/.057)),
      fly:smooth((t-.035)/.058)*(1-smooth((t-.17)/.09)),
      land:smooth((t-.167)/.066)*(1-smooth((t-.25)/.105))};
  }
  class Dash {
    constructor(){
      this.age=1;this.count=0;this.side=1;this.x=0;this.y=-1;this.total=0;this.chains=0;
      this.time=0;this.trails=[];this.previous=null;
      this.queued=[];
      this.distance=0;this.contacts=new Set();
    }
    get active(){return this.age<.33;}
    get powered(){return this.age>riseStart&&this.age<fallEnd;}
    get multiplier(){return this.count>1?1.06:1;}
    get length(){return burstDistance*this.multiplier;}
    get window(){return this.count>0&&this.count<maxBursts&&this.age>=landing&&this.age<recovery;}
    press(input,heading){
      const chained=this.age<recovery;
      if((chained?this.count:0)+this.queued.length>=maxBursts)return;
      const strength=Math.hypot(input.x,input.y);
      // Capture the direction with each tap, even if the stick returns to neutral before landing.
      const fallback=this.queued.at(-1)||(chained?this:null);
      const x=strength>.17?input.x/strength:fallback?.x??Math.sin(heading);
      const y=strength>.17?input.y/strength:fallback?.y??-Math.cos(heading);
      this.queued.push({x,y});
    }
    launch(direction,body,aiming){
      const chained=this.age<recovery;
      this.previous=chained?{age:this.age,x:this.x,y:this.y,side:this.side}:null;
      this.x=direction.x;this.y=direction.y;
      this.side=chained?-this.side:body.feet.transfer>=0?1:-1;
      // With the hips facing forward, let the outside foot lead a sideways push.
      const across=this.x*Math.cos(body.yaw)+this.y*Math.sin(body.yaw);
      if(aiming&&Math.abs(across)>.20)this.side=Math.sign(across);
      this.age=0;this.count=chained?this.count+1:1;this.total++;if(chained)this.chains++;
      this.distance=0;this.contacts.clear();
      this.trails.push({points:[{x:body.x,y:body.y}],nx:-this.y,ny:this.x,lastMove:this.time});
    }
    update(dt,body,aiming){
      const launch=this.queued.length>0&&(this.age>=recovery||this.window);
      if(launch)this.launch(this.queued.shift(),body,aiming);
      this.age+=dt;this.time+=dt;
      if(this.age>=.06)this.previous=null;
      while(this.trails.length&&this.time-this.trails[0].lastMove>=trailHold+trailFade)this.trails.shift();
      return launch;
    }
    recordPosition(body){
      const trail=this.trails.at(-1),points=trail.points,end=points.at(-1);
      const dx=body.x-end.x,dy=body.y-end.y;
      if(dx===0&&dy===0)return;
      // Extend the straight stroke in place. A slide at a wall adds a real corner.
      const before=points.at(-2);
      if(before&&Math.abs((end.x-before.x)*dy-(end.y-before.y)*dx)<1e-6&&
        (end.x-before.x)*dx+(end.y-before.y)*dy>0){
        end.x=body.x;end.y=body.y;
      }else points.push({x:body.x,y:body.y});
      trail.lastMove=this.time;
    }
    opacity(trail){return 1-smooth((this.time-trail.lastMove-trailHold)/trailFade);}
    get drive(){
      const t=this.age;
      const burst=peakSpeed*smooth((t-riseStart)/(riseEnd-riseStart))*(1-smooth((t-fallStart)/(fallEnd-fallStart)));
      const speed=this.multiplier*burst;
      return {x:this.x*speed,y:this.y*speed};
    }
    weights(){return weightsAt(this.age);}
  }
  // Body compression, shoulder drive and opposing feet are sampled in the
  // same pose as the running skeleton, including the first recovery stride.
  function actionPose(p,dash,brace,exposure,side){
    const bank=brace*(1-exposure),g=p.gesture;
    g.drop+=.40*bank;g.shift+=side*.32*bank;g.shoulder+=side*1.1*bank;
    g.twist+=side*.78*bank;g.roll+=side*.13*bank;
    p.lungeX=0;p.lungeY=0;p.tuck=0;
    if(dash.age>=.355)return p;
    // Let the previous landing settle across a redirected launch.
    if(dash.previous)applyBurst(p,dash.previous,weightsAt(dash.previous.age+dash.age),1-smooth(dash.age/.06));
    applyBurst(p,dash,dash.weights(),1);
    // Keep the drawn weapon on its sightline as the legs take the impulse.
    p.tuck*=1-p.ready;
    return p;
  }
  function applyBurst(p,direction,weights,blend){
    const load=weights.load*blend,fly=weights.fly*blend,land=weights.land*blend;
    const g=p.gesture,pin=direction.side;
    g.drop+=1.02*load+.80*land;
    g.shift+=pin*(.65*load-.44*fly+.38*land);
    g.shoulder+=pin*(3.6*fly-2.2*land);
    g.twist+=pin*(1.04*fly-.64*land);
    g.roll+=pin*(.22*fly-.075*land);
    const twist=Math.atan2(direction.x,-direction.y)-p.worldYaw;
    const dx=Math.sin(twist),dy=-Math.cos(twist);
    // The shoulders travel ahead of the belt during extension and settle
    // behind it on reception, even when the dash crosses the facing direction.
    const pitch=9.4*fly-3.6*load-3.4*land;
    p.lungeX+=dx*pitch;p.lungeY+=dy*pitch;p.tuck=Math.min(1,p.tuck+load*.78+fly*.91+land*.52);
    for(let i=0;i<2;i++){
      const sign=i===0?-1:1,lead=sign===pin?1:-1,f=p.feet[i],h=i?'Right':'Left';
      const extension=lead>0?14:-25;
      f[0]+=fly*(sign*6+dx*extension-f[0]);
      f[1]+=fly*(dy*extension-f[1]);
      f[3]+=fly*((lead>0?.50:.90)-f[3]);
      g['arm'+h]+=-lead*56*fly+lead*21*land;
      g['elbow'+h]+=16*load+13*fly;
    }
  }
  return {Dash,actionPose};
})();

export {CombatDash};
