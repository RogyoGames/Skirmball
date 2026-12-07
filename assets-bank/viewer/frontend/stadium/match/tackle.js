import {bounds} from './athlete.js';
const BallTackle=(()=>{
  const contactRadius=26,shoveDistance=33,shoveTime=.19;

  // Both bodies move during the tick. Find when their silhouettes first meet,
  // so crossing the halfway mark later in this tick cannot convert an early hit.
  function contactFraction(runner,carrier){
    const x=carrier.stepX-runner.stepX,y=carrier.stepY-runner.stepY;
    const dx=carrier.x-runner.x-x,dy=carrier.y-runner.y-y;
    const outside=x*x+y*y-contactRadius*contactRadius;
    if(outside<=0)return 0;
    const dot=x*dx+y*dy,length2=dx*dx+dy*dy;
    if(dot>=0||!length2)return null;
    const disc=dot*dot-length2*outside;
    if(disc<0)return null;
    const t=(-dot-Math.sqrt(disc))/length2;
    return t<=1?t:null;
  }

  function availableSpace(carrier,nx,ny,walls){
    for(let distance=4;distance<=shoveDistance;distance+=4){
      const point={x:carrier.x+nx*distance,y:carrier.y+ny*distance};
      if(point.x<bounds.left||point.x>bounds.right||point.y<bounds.top||point.y>bounds.bottom||
        walls.some(w=>w.spine.nearest(point).d<w.radius+12))return distance-4;
    }
    return shoveDistance;
  }

  function firstHit(match,carrier){
    if(!carrier||carrier.down>0)return null;
    let first=null;
    for(const runner of match.players){
      const dash=runner.dash;
      if(runner.inLocker||runner.team===carrier.team||runner.down>0||!dash.active||dash.contacts.has(carrier.id))continue;
      const t=contactFraction(runner,carrier);
      if(t===null||match.walls.some(w=>w.blocks(runner,carrier)))continue;
      dash.contacts.add(carrier.id);
      if(!runner.dashStep||dash.distance+t*runner.dashStep+1e-8<dash.length*.5)continue;
      if(!first||t<first.t)first={runner,t};
    }
    return first;
  }

  function displace(carrier,{runner,t},walls){
    const dash=runner.dash,nx=-dash.y,ny=dash.x;
    const offsetX=(1-t)*(carrier.stepX-runner.stepX)+t*(carrier.x-runner.x);
    const offsetY=(1-t)*(carrier.stepY-runner.stepY)+t*(carrier.y-runner.y);
    const across=offsetX*nx+offsetY*ny;
    const drift=carrier.motor.vx*nx+carrier.motor.vy*ny;
    let side=Math.abs(across)>.5?Math.sign(across):Math.abs(drift)>2?Math.sign(drift):dash.side;
    const room=availableSpace(carrier,nx*side,ny*side,walls);
    if(room<contactRadius&&availableSpace(carrier,-nx*side,-ny*side,walls)>room)side=-side;
    carrier.shove={nx:nx*side,ny:ny*side,age:0,runner:runner.id,burst:dash.total};
    carrier.cache=null;
  }

  function drive(player,dt){
    const shove=player.shove;
    if(!shove)return null;
    const remaining=1-shove.age/shoveTime;
    if(remaining<=0){player.shove=null;return null;}
    shove.age=Math.min(shoveTime,shove.age+dt);
    const next=1-shove.age/shoveTime;
    const speed=shoveDistance*(remaining*remaining-next*next)/dt;
    return {x:shove.nx*speed,y:shove.ny*speed};
  }

  // Give any necessary body clearance to the displaced player. Pushing both
  // bodies apart along their centres would steal part of the winning dash.
  function yieldLane(victim,runner,move){
    const shove=victim.shove,dash=runner.dash;
    if(shove?.runner!==runner.id||shove.burst!==dash.total||!dash.active)return false;
    const dx=victim.x-runner.x,dy=victim.y-runner.y;
    const along=dx*dash.x+dy*dash.y,across=dx*shove.nx+dy*shove.ny;
    const shift=Math.sqrt(Math.max(0,23*23-along*along))-across;
    move(victim,shove.nx*shift,shove.ny*shift);
    return true;
  }

  function react(p,shove){
    if(!shove)return;
    const phase=shove.age/shoveTime,weight=Math.sin(Math.PI*phase);
    const across=shove.nx*Math.cos(p.worldYaw)+shove.ny*Math.sin(p.worldYaw);
    const forward=shove.nx*Math.sin(p.worldYaw)-shove.ny*Math.cos(p.worldYaw);
    p.lungeX+=1.8*across*weight;p.lungeY-=1.8*forward*weight;
    p.gesture.roll+=.15*across*weight;p.gesture.drop+=.22*weight;
  }
  return {contactRadius,firstHit,displace,drive,yieldLane,react};
})();

export {BallTackle};
