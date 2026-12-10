import {portalPoint} from '../../level/arena-geometry.js';
import {toPitch} from './stadium-court.js';
import {between} from './athlete.js';
import {go,oval} from './court.js';

// Doors announce one arrival at a time. Neutral robots never participate in a catch.
export class NeutralRobots{
  constructor(g){
    this.g=g;this.units=[];this.next=6;this.ordinal=0;this.gate=null;
    this.sprite=new Image();this.sprite.src=new URL('./graphite.svg',import.meta.url);
  }
  step(m,dt){
    if(m.time>=this.next){
      const door=this.g.robotGates[[1,3,0,2][this.ordinal++%4]],p=portalPoint(door,0,12),to=portalPoint(door,0,68);
      this.gate={number:door.number,until:m.time+2.6};
      this.units.push({p:toPitch(p.x,p.y),goal:toPitch(to.x,to.y),born:m.time,yaw:door.a*Math.PI/180+Math.PI,shot:m.time+2.2,hp:3});
      this.next=m.time+9;
    }
    if(this.gate&&m.time>this.gate.until)this.gate=null;
    this.units=this.units.filter(unit=>unit.hp>0&&m.time-unit.born<27);
    for(const u of this.units){
      const target=m.players.filter(p=>m.canTarget(u.p,p)).sort((a,b)=>between(a,u.p)-between(b,u.p))[0];
      if(target)u.lastSeen={x:target.x,y:target.y};
      const emerging=m.time-u.born<2;
      const goal=emerging?u.goal:target||u.lastSeen;
      if(!goal)continue;
      if(between(u.p,goal)>(target&&!emerging?95:6)){
        const v=m.scene.direction(u.p,goal);
        const body={x:u.p.x+v.x*dt*41,y:u.p.y+v.y*dt*41,vx:0,vy:0};m.constrain(body);u.p={x:body.x,y:body.y};
      }else if(!target)u.lastSeen=null;
      const aim=go(goal.x-u.p.x,goal.y-u.p.y),yaw=Math.atan2(aim.x,-aim.y);
      u.yaw+=Math.atan2(Math.sin(yaw-u.yaw),Math.cos(yaw-u.yaw))*(1-Math.exp(-7*dt));
      if(target&&!emerging&&!m.protectedAt(u.p)&&m.time>u.shot&&between(target,u.p)<325){
        const tip={x:u.p.x+aim.x*15,y:u.p.y+aim.y*15};
        if(!m.interceptCamp(u.p,tip)&&!m.walls.some(w=>w.blocks(u.p,tip)))m.bolts.push({...tip,vx:aim.x*206,vy:aim.y*206,team:-1,item:'neutral',age:0});u.shot=m.time+1.65;
      }
    }
    m.bolts=m.bolts.filter(b=>{
      if(b.team<0)return true;
      const hit=this.units.find(u=>!m.protectedAt(u.p)&&between(u.p,b)<17);if(!hit)return true;
      hit.hp--;m.effects.push({type:'hit',x:b.x,y:b.y,age:0,team:b.team});if(b.impulse)m.blast(b);return false;
    });
  }
  draw(c){
    for(const u of this.units){
      c.save();c.translate(u.p.x,u.p.y);oval(c,2,4,19,15,'#17393e80');c.rotate(u.yaw);
      if(this.sprite.naturalWidth)c.drawImage(this.sprite,-21,-21,42,42);c.restore();
    }
  }
}
