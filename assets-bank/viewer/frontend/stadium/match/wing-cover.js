import {limit, between, heading} from './athlete.js';
// Both faces of a wing share one rounded spine. Each face has its own travel
// distance so a step keeps its speed on the inside as well as the outside bend.
class WingPath {
  constructor(points){
    this.points=points;
    this.segments=[];
    this.length=0;
    for(let i=1;i<points.length;i++){
      const start=points[i-1],end=points[i],dx=end.x-start.x,dy=end.y-start.y;
      const length=Math.hypot(dx,dy);
      this.segments.push({start,tx:dx/length,ty:dy/length,length,at:this.length});
      this.length+=length;
    }
  }
  at(distance){
    const segment=this.segments.find(s=>distance<s.at+s.length)||this.segments.at(-1);
    const {start,tx,ty,at}=segment;
    return {x:start.x+tx*(distance-at),y:start.y+ty*(distance-at),tx,ty};
  }
  nearest(point){
    let best=null;
    for(const s of this.segments){
      const u=limit((point.x-s.start.x)*s.tx+(point.y-s.start.y)*s.ty,0,s.length);
      const x=s.start.x+s.tx*u,y=s.start.y+s.ty*u,d=Math.hypot(x-point.x,y-point.y);
      if(!best||d<best.d)best={x,y,d,at:s.at+u,tx:s.tx,ty:s.ty};
    }
    return best;
  }
}

class WingWall {
  constructor(points,radius){
    this.spine=new WingPath(points);
    this.minX=Math.min(...points.map(p=>p.x));this.maxX=Math.max(...points.map(p=>p.x));
    this.minY=Math.min(...points.map(p=>p.y));this.maxY=Math.max(...points.map(p=>p.y));
    this.radius=radius;
    this.faces=[-1,1].map(side=>{
      const offset=this.radius+12;
      const rail=new WingPath(points.map((p,i)=>{
        const prev=this.spine.segments[Math.max(0,i-1)],next=this.spine.segments[Math.min(i,points.length-2)];
        const tx=prev.tx+next.tx,ty=prev.ty+next.ty,n=Math.hypot(tx,ty);
        return {x:p.x-side*offset*ty/n,y:p.y+side*offset*tx/n};
      }));
      return {rail,side,wall:this};
    });
  }
  constrain(body){
    const clearance=this.radius+12;
    if(body.x<this.minX-clearance||body.x>this.maxX+clearance||
      body.y<this.minY-clearance||body.y>this.maxY+clearance)return;
    const h=this.spine.nearest(body);
    if(h.d>=clearance)return;
    const nx=h.d?(body.x-h.x)/h.d:-h.ty,ny=h.d?(body.y-h.y)/h.d:h.tx;
    body.x=h.x+clearance*nx;body.y=h.y+clearance*ny;
    const inward=Math.min(0,body.vx*nx+body.vy*ny);
    body.vx-=nx*inward;body.vy-=ny*inward;
  }
  // A sight ray or a moving bolt hits the swept radius of the sampled back.
  // Cost depends on the number of wall segments, even for long sight lines.
  blocks(a,b){
    if(Math.max(a.x,b.x)<this.minX-this.radius||Math.min(a.x,b.x)>this.maxX+this.radius||
      Math.max(a.y,b.y)<this.minY-this.radius||Math.min(a.y,b.y)>this.maxY+this.radius)return false;
    const dx=b.x-a.x,dy=b.y-a.y,len2=dx*dx+dy*dy,r2=this.radius*this.radius;
    const distanceToRay=p=>{
      const t=len2?limit(((p.x-a.x)*dx+(p.y-a.y)*dy)/len2,0,1):0;
      return (p.x-a.x-t*dx)**2+(p.y-a.y-t*dy)**2;
    };
    if(this.spine.nearest(a).d<=this.radius||this.spine.nearest(b).d<=this.radius)return true;
    for(const segment of this.spine.segments){
      const {start,tx,ty,length}=segment;
      if(distanceToRay(start)<=r2)return true;
      const det=dx*ty-dy*tx;
      if(Math.abs(det)<1e-8)continue;
      const sx=start.x-a.x,sy=start.y-a.y;
      const t=(sx*ty-sy*tx)/det,u=(sx*dy-sy*dx)/det;
      if(t>=0&&t<=1&&u>=0&&u<=length)return true;
    }
    return distanceToRay(this.spine.points.at(-1))<=r2;
  }
}

class WingCover {
  constructor(){this.leave();}
  leave(){
    this.face=null;this.anchor=0;this.position=0;this.end=0;this.exposure=0;
    this.waitRelease=false;this.pendingShot=false;this.used=false;
  }
  toggle(player,walls,input){
    if(this.face){this.leave();return;}
    let best=14;
    for(const wall of walls){
      for(const face of wall.faces){
        const near=face.rail.nearest(player);
        if(near.d>=best||wall.blocks(player,near))continue;
        best=near.d;this.face=face;this.anchor=this.position=near.at;
      }
    }
    this.waitRelease=Boolean(input.fire||input.pressure>.16);
  }
  step(player,input,wantsAim,match,dt){
    const {rail,side}=this.face,here=rail.at(this.position);
    const outward=heading(-here.ty*side,here.tx*side);
    if(!wantsAim)this.waitRelease=false;
    if(wantsAim&&input.fire&&!player.last.fire&&!this.waitRelease)this.pendingShot=true;
    const use=(wantsAim||this.pendingShot)&&!this.waitRelease;
    const along=(input.x||0)*here.tx+(input.y||0)*here.ty;
    if(use&&!this.used&&!this.end){
      const remaining=rail.length-this.position;
      if(Math.min(this.position,remaining)>26){
        const fire=this.pendingShot;
        this.leave();
        return {yaw:outward,drive:{x:-here.ty*side*62,y:here.tx*side*62},fire,exposed:true,depart:true};
      }
      this.end=this.position<remaining?-1:1;
    }
    this.used=use;
    if(!this.end)this.anchor=limit(this.anchor+along*70*dt,0,rail.length);
    let goal=this.anchor;
    if(use&&this.end){
      const outside=this.end<0?-22:rail.length+22,destination=rail.at(outside);
      if(match.players.some(p=>p!==player&&p.down<=0&&between(p,destination)<24))this.pendingShot=false;
      else goal=outside;
    }
    this.position+=limit(goal-this.position,-140*dt,140*dt);
    if(!use&&this.position===this.anchor)this.end=0;
    const dest=rail.at(this.position),dx=dest.x-player.x,dy=dest.y-player.y;
    const speed=Math.min(1,150*dt/(Math.hypot(dx,dy)||1))/dt;
    this.exposure=limit(Math.max(-this.position,this.position-rail.length)/22);
    const facing=heading(-dest.ty*side,dest.tx*side)+this.end*side*Math.PI*this.exposure;
    return {yaw:facing,drive:{x:dx*speed,y:dy*speed},fire:this.pendingShot,exposed:this.exposure>.8&&goal!==this.anchor};
  }
}

export {WingPath, WingWall, WingCover};
