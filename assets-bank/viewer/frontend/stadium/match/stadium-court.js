import {recoveryCollision} from '../recovery.js';
import {Court,bounds,limit,between} from './athlete.js';
import {WingWall} from './wing-cover.js';
import {courtMarkings} from '../zone-markings.js';
import {go} from './court.js';

// One rig unit measures 3.69 cm. The study's motor draws the rig at 82%.
export const metresPerUnit=.0369/.82;
export const floorScale=9*metresPerUnit;
export const toPitch=(x,y)=>({x:420+x/floorScale,y:220+y/floorScale});
export const toStadium=p=>({x:(p.x-420)*floorScale,y:(p.y-220)*floorScale});

// The same polylines drive the LED, the change in floor colour and weapon interception.
function campBoundary(line,side,g){
  let points=line.map(([x,y])=>toPitch(x,y));
  if(points[0].y>points.at(-1).y)points.reverse();
  const far=toPitch(side*(g.w+10),0).x;
  const polygon=[...points,{x:far,y:points.at(-1).y},{x:far,y:points[0].y}];
  return {points,polygon,side,inner:Math.min(...points.map(p=>side*(p.x-420)))};
}
function inside(p,polygon){
  let hit=false;
  for(let i=0,j=polygon.length-1;i<polygon.length;j=i++){
    const a=polygon[i],b=polygon[j];
    if((a.y>p.y)!==(b.y>p.y)&&p.x<(b.x-a.x)*(p.y-a.y)/(b.y-a.y)+a.x)hit=!hit;
  }
  return hit;
}

export class StadiumCourt{
  constructor(g,plan,goal){
    this.g=g;this.goal=goal;this.goalHalf=plan.goal*4.5;this.walls=g.covers.map(wall=>
      new WingWall(wall.points.map(p=>toPitch(...p)),(wall.width+2.6)/2/floorScale));
    const markings=courtMarkings(g,plan);
    this.camps=markings.campLines.map((line,i)=>campBoundary(line,i?1:-1,g));
    this.restartRadius=markings.radius/floorScale+11.5;
    const top=toPitch(0,-g.outerHeight),bottom=toPitch(0,g.outerHeight);
    Object.assign(Court,{left:toPitch(-g.goalLine,0).x,right:toPitch(g.goalLine,0).x,
      top:top.y,bottom:bottom.y,goalTop:toPitch(0,-plan.goal*4.5+3).y,goalBottom:toPitch(0,plan.goal*4.5-3).y});
    Object.assign(bounds,{left:toPitch(-g.w+7,0).x,right:toPitch(g.w-7,0).x,top:top.y+12,bottom:bottom.y-12});
    this.loose=[420,220];this.focus=0;
    this.p=[-1,1].flatMap(sign=>Array.from({length:plan.players},(_,i)=>{
      const x=sign*g.goalLine*[.43,.22,.68,.78][i],y=sign*g.h*[.32,-.32,-.51,.1][i],p=toPitch(x,y);
      return [p.x,p.y];
    }));
    this.profile=Array.from({length:Math.ceil(2*g.w)+1},(_,i)=>g.rangeAt(Math.min(g.w,-g.w+i))[1]);
  }
  protectedAt(p){
    return this.camps.some(c=>c.side*(p.x-420)>=c.inner&&inside(p,c.polygon));
  }
  campHit(from,to){
    const dx=to.x-from.x,dy=to.y-from.y;
    let first=null;
    for(const [team,c] of this.camps.entries()){
      if(Math.max(c.side*(from.x-420),c.side*(to.x-420))<c.inner)continue;
      for(let i=1;i<c.points.length;i++){
        const a=c.points[i-1],b=c.points[i],sx=b.x-a.x,sy=b.y-a.y,det=dx*sy-dy*sx;
        if(Math.abs(det)<1e-8)continue;
        const ax=a.x-from.x,ay=a.y-from.y,t=(ax*sy-ay*sx)/det,u=(ax*dy-ay*dx)/det;
        if(t<0||t>1||u<0||u>1||first&&t>=first.t)continue;
        first={x:from.x+t*dx,y:from.y+t*dy,t,team,angle:Math.atan2(sy,sx)};
      }
    }
    return first;
  }
  height(x){const i=limit(x+this.g.w,0,this.profile.length-1),k=Math.floor(i);
    return this.profile[k]+(this.profile[Math.min(k+1,this.profile.length-1)]-this.profile[k])*(i-k);}
  constrain(body){
    for(const wall of this.walls)wall.constrain(body);
    const p=toStadium(body),edge=this.height(p.x)-9;
    const sign=Math.sign(p.x),localX=Math.abs(p.x)-this.g.goalLine;
    if(localX>-4 && localX<26 && Math.abs(p.y)<this.goalHalf+3){
      const front=localX+4,rear=26-localX,flank=this.goalHalf+3-Math.abs(p.y);
      if(flank<Math.min(front,rear))body.y=toPitch(0,(Math.sign(p.y)||1)*(this.goalHalf+3)).y;
      else body.x=toPitch(sign*(this.g.goalLine+(front<rear?-4:26)),0).x;
    }
    for(const s of this.g.recovery){
      const correction=recoveryCollision(toStadium(body),s);
      if(correction)Object.assign(body,toPitch(correction.x,correction.y));
    }
    if(Math.abs(p.y)>edge){body.y=toPitch(0,Math.sign(p.y)*edge).y;if(body.vy*p.y>0)body.vy=0;}
  }
  touchline(ball){
    const p=toStadium(ball),edge=this.height(p.x)-8;
    if(Math.abs(p.y)<=edge)return null;
    return toPitch(p.x,Math.sign(p.y)*(edge-.3));
  }
  repelFromCentre(p,dt){
    if(p.inLocker)return;
    const [cx,cy]=this.loose,dx=p.x-cx,dy=p.y-cy,d=Math.hypot(dx,dy);
    if(d>=this.restartRadius)return;
    // A runner already inside moves to the nearest edge in at most a quarter
    // second. A runner entering from outside meets the full edge immediately.
    const before=Math.hypot(p.stepX-cx,p.stepY-cy);
    const target=Math.min(this.restartRadius,before+this.restartRadius*dt/.25);
    if(d>=target)return;
    const nx=d?dx/d:(p.team?1:-1),ny=d?dy/d:0;
    p.motor.x=cx+nx*target;p.motor.y=cy+ny*target;
    const inward=Math.min(0,p.motor.vx*nx+p.motor.vy*ny);
    p.motor.vx-=nx*inward;p.motor.vy-=ny*inward;p.cache=null;
  }
  pilot(m,p){
    if(p.down>0||p.inLocker)return {};
    const b=m.ball,owner=m.players[b.owner],sign=p.team?-1:1,goalX=p.team?Court.left:Court.right;
    const friends=m.players.filter(q=>q.team===p.team&&!q.inLocker&&q.down<=0);
    const closest=friends.reduce((a,q)=>between(q,b)<between(a,b)?q:a,p);
    let x,y,action={};
    if(owner===p){
      const inRange=Math.abs(goalX-p.x)<350;
      x=goalX;y=220+Math.sin(p.id+Math.floor(m.time/3))*18;
      const receiver=m.target(p);
      if(inRange){action.shot=(m.time%1.14)<.84;}
      else if(receiver&&sign*(receiver.x-p.x)>65&&m.time%2.1<.68){action.pass=true;}
    }else if(closest===p&&(owner?owner.team!==p.team:b.kind!=='goal'&&(b.pickupTeam==null||b.pickupTeam===p.team))){
      x=b.x;y=b.y;
      if(owner&&between(p,b)<125&&between(p,b)>60)action.dash=m.time%1.3<.15;
    }else{
      const attack=owner?.team===p.team;
      const lane=(p.number%2?1:-1)*this.g.h*(p.number>2?.62:.35)/floorScale;
      x=limit(b.x+sign*(attack?135:-170)-(p.number-1)*sign*42,Court.left+70,Court.right-70);
      y=limit(220+lane+(b.y-220)*.19,Court.top+90,Court.bottom-90);
    }
    return {...this.direction(p,{x,y}),...action};
  }
  direction(p,target){
    const {x,y}=target;
    const v=go(x-p.x,y-p.y,Math.hypot(x-p.x,y-p.y)>13?1:0);
    // Steer around a wing cover when the direct lane intersects its face.
    for(const wall of this.walls){
      if(!wall.blocks(p,{x:p.x+v.x*40,y:p.y+v.y*40}))continue;
      const ends=[wall.spine.points[0],wall.spine.points.at(-1)];
      const end=ends.sort((a,b)=>between(p,a)+between(a,{x,y})-between(p,b)-between(b,{x,y}))[0];
      const other=end===wall.spine.points[0]?wall.spine.points[1]:wall.spine.points.at(-2);
      const out=go(end.x-other.x,end.y-other.y,wall.radius+26);
      Object.assign(v,go(end.x+out.x-p.x,end.y+out.y-p.y));break;
    }
    return v;
  }
}
