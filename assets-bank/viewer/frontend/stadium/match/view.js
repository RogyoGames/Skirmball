import {AirTrail} from './air-trail.js';
import {limit, between, Athlete} from './athlete.js';
import {BallArt} from './ball-art.js';
import {BallModels} from './ball-models.js';
import {CapacityArt} from './challenger/capacity-art.js';
import {TrialMotion} from './challenger/motion.js';
import {TrialSoldier} from './challenger/soldier.js';
import {pathLine, oval, rounded, palette} from './court.js';
import {BallFlight} from './flight.js';
import {Handling} from './handling.js';
import {ChallengerUniforms} from './uniforms.js';
class CourtView {
  constructor(canvas){
    this.canvas=canvas;this.c=canvas.getContext('2d');this.uniforms=new ChallengerUniforms();
    this.scale=1;this.cx=420;this.cy=220;
  }
  world(clientX,clientY){
    const r=this.canvas.getBoundingClientRect();
    return {x:(clientX-r.left-r.width/2)/this.scale+this.cx,y:(clientY-r.top-r.height/2)/this.scale+this.cy};
  }
  mark(p,color,time,enemy=false){
    const c=this.c,rad=enemy?27:30+1.6*Math.sin(time*4);
    c.save();c.translate(p.x,p.y);c.rotate(enemy?time*.8:-.30+.13*Math.sin(time*2.7));
    for(let i=0;i<4;i++){c.rotate(Math.PI/2);c.beginPath();
      if(enemy){c.arc(0,0,rad,-.26,.26);}else{c.moveTo(rad-3,-7);c.quadraticCurveTo(rad+1,-4,rad+1,0);c.quadraticCurveTo(rad+1,4,rad-3,7);}
      c.lineWidth=4.8;c.strokeStyle='#1f4849';c.stroke();c.lineWidth=2.2;c.strokeStyle=color;c.stroke();}
    c.restore();
  }
  draw(m,frame){
    const c=this.c,canvas=this.canvas,rect=canvas.getBoundingClientRect();
    const dpr=Math.min(devicePixelRatio||1,2),w=rect.width,h=rect.height;
    if(!w||!h)return;
    const px=Math.round(w*dpr),py=Math.round(h*dpr);
    if(canvas.width!==px||canvas.height!==py){canvas.width=px;canvas.height=py;}
    c.setTransform(1,0,0,1,0,0);c.clearRect(0,0,px,py);
    this.scale=frame.scale;this.cx=frame.x;this.cy=frame.y;
    c.translate(px/2,py/2);c.scale(dpr*this.scale,dpr*this.scale);c.translate(-this.cx,-this.cy);
    c.lineJoin=c.lineCap='round';
    const focus=m.players[m.focus],b=m.ball;
    if(frame.room){frame.room(c);this.player(focus,m,null);return;}
    const visible=m.players.filter(p=>!p.inLocker&&(p.team===focus.team||!m.concealedFrom(focus,p)));
    for(const p of visible){
      if(!p.cover.face)continue;
      const {rail,side}=p.cover.face,at=rail.at(p.cover.anchor);
      const x=at.x+at.ty*side*12,y=at.y-at.tx*side*12;
      pathLine(c,[[x-at.tx*9,y-at.ty*9],[x+at.tx*9,y+at.ty*9]],palette[p.team],3);
    }
    const owner=m.players[b.owner];
    if(owner&&(!owner.charge||owner.charge.key==='pass')&&(!owner.throwMotion||owner.throwMotion.kind==='pass')){
      const q=m.target(owner);if(q&&visible.includes(q))this.mark(q,'#a4ffe1',m.time);
    }
    if(b.kind==='flight'&&b.move==='pass'&&visible.includes(m.players[b.target]))this.mark(m.players[b.target],'#a4ffe1',m.time);
    const locked=m.players[focus.lock];if(locked&&visible.includes(locked))this.mark(locked,'#ffb19b',m.time,true);
    for(const p of visible){
      for(const trail of p.dash.trails){if(trail.points.length<2)continue;
        c.save();c.globalAlpha=p.dash.opacity(trail)*.7;
        for(const n of [-7,6])pathLine(c,trail.points.map(q=>[q.x+trail.nx*n,q.y+trail.ny*n]),palette[p.team],n<0?2:1.1);c.restore();}
      oval(c,p.x+2,p.y+5,p.down>0?13:18,10,'#0c353b65');
    }
    frame.robots?.(c);
    this.flightGuide(b);
    const point=b.kind==='carried'||b.kind==='goal'?null:BallArt.visible(b);
    const thrower=m.players[b.thrower];
    const flightLayer=b.chest&&thrower&&between(point,thrower)<40*TrialMotion.scale?thrower:null;
    const gathering=owner?.gather&&owner.gather.age<Handling.joinFrames/Handling.hz;
    const ground=b.kind==='loose'&&b.z<=0;
    if(point){
      this.shadow(b);
      AirTrail.draw(c,m,b,BallModels.selected);
      this.ballGlow(point);
      if(ground)BallArt.draw(c,point);
    }
    for(const disc of m.turrets)if(disc.age>=0)this.turret(disc);
    for(const p of [...visible].sort((a,b)=>a.y-b.y)){
      this.player(p,m,p===flightLayer?point:gathering&&p===owner?owner.socket(m):null);
    }
    for(const bolt of m.bolts){const a=Math.atan2(bolt.vy,bolt.vx);c.save();c.translate(bolt.x,bolt.y);c.rotate(a);
      const shade=bolt.team===-1?'#cc97ff':bolt.item==='turret'?'#86edbd':bolt.impulse?'#ffd18d':'#83f3ff';oval(c,0,0,bolt.impulse?8:bolt.item==='sniper'?12:bolt.item==='pistol'?4:6,bolt.impulse?5:bolt.item==='sniper'?2:3.4,shade);oval(c,1,-.4,2.4,1.3,'#f1ffff');c.restore();}
    for(const e of m.effects)this.effect(e);
    if(point&&!flightLayer&&!ground)BallArt.draw(c,point);
  }
  turret(disc){
    const c=this.c,t=limit(disc.age/.48),h=19*Math.sin(Math.PI*t)*TrialMotion.scale;
    oval(c,disc.x+1,disc.y+2,6,3,'#102e3659');c.save();c.translate(disc.x,disc.y-h);
    c.scale(TrialMotion.scale,TrialMotion.scale);c.rotate(disc.yaw);
    CapacityArt.draw('turret',t,(shape,fill,edge,width,x,y,yaw)=>{
      c.save();c.translate(x,y);c.rotate(yaw);const path=new Path2D(shape);
      if(fill!=='none'){c.fillStyle=fill;c.fill(path);}
      if(width){c.strokeStyle=edge;c.lineWidth=width;c.stroke(path);}c.restore();
    });c.restore();
  }
  player(p,m,bodyBall){
    const c=this.c,focus=m.focus===p.id;
    c.save();c.translate(p.x,p.y);if(p.down>0)c.globalAlpha=.32;
    const bodyYaw=p.motor.yaw+(p.down>0?.48:0);
    c.rotate(bodyYaw);c.scale(TrialMotion.scale,TrialMotion.scale);const pose=p.pose(m);
    const drawing={...pose,bodyYaw,teamCloth:this.uniforms.get(p.team).colors};
    if(bodyBall){
      const [x,y]=BallArt.local(p,bodyBall);
      drawing.bodyLayerBall={x,y,yaw:bodyBall.yaw-p.motor.yaw,lift:bodyBall.lift};
    }
    TrialSoldier.paint(c,drawing);c.restore();
    // Compact team pennants remain legible on a shared couch camera.
    const tag=p.y+27;rounded(c,p.x-8,tag-4.5,16,9,3,'#163238dc',focus?'#ebdfb8':null,.7);
    c.fillStyle=palette[p.team];c.font='bold 7.6px Barlow, sans-serif';c.textAlign='center';c.fillText((p.team?'B':'A')+p.number,p.x,tag+2.7);
    if(p.health<3&&p.down<=0){rounded(c,p.x-8,tag+6,16,1.7,.8,'#243736');rounded(c,p.x-8,tag+6,16*p.health/3,1.7,.8,palette[p.team]);}
    if(p.shot<.075&&Athlete.guns.includes(p.carry.item)){
      const r=pose.solvedRig,tip=p.world(r.muzzle),a=r.weaponAngle+p.motor.yaw;
      c.save();c.translate(tip.x,tip.y);c.rotate(a);c.globalAlpha=1-p.shot/.075;
      const glow=c.createRadialGradient(0,-3,1,0,-3,18);glow.addColorStop(0,'#a6f5ffaf');glow.addColorStop(1,'#52dff900');c.fillStyle=glow;c.fillRect(-18,-21,36,36);
      c.fillStyle='#dbffff';c.beginPath();c.moveTo(-3,0);c.quadraticCurveTo(-5,-6,0,-14);c.quadraticCurveTo(4,-6,3,0);c.fill();c.restore();}
  }
  shadow(b){
    const c=this.c;
    c.save();
    c.globalAlpha=limit(.58-b.z*.004,.32,.58);
    const at=BallFlight.shadow(b);
    oval(c,at.x,at.y,8.5+b.z*.05,3.8+b.z*.035,'#082930');
    c.restore();
  }
  ballGlow(point){
    const c=this.c,{x,y}=point;
    const glow=c.createRadialGradient(x,y,2,x,y,17);
    const color=BallModels.selected.glow;
    glow.addColorStop(0,color+'30');glow.addColorStop(1,color+'00');
    c.fillStyle=glow;c.fillRect(x-17,y-17,34,34);
  }
  flightGuide(b){
    if(!this.showAxis||b.kind!=='flight')return;
    const c=this.c;
    const t=Math.max(0,Math.min(1,b.arcTime/b.duration));
    const end={x:b.start.x+(b.end.x-b.start.x)*t,y:b.start.y+(b.end.y-b.start.y)*t};
    c.save();c.lineWidth=1;c.strokeStyle='#c7ecda9c';c.setLineDash([2,4]);
    c.beginPath();c.moveTo(b.start.x,b.start.y);c.lineTo(end.x,end.y);c.stroke();
    c.setLineDash([]);c.beginPath();c.arc(b.x,b.y,3.8,0,Math.PI*2);c.stroke();c.restore();
  }
  effect(e){
    const c=this.c,t=e.age;if(e.type==='goal'){c.save();c.globalAlpha=limit(1-t/1.3)*.65;c.strokeStyle=palette[e.team];c.lineWidth=2;
      for(let i=0;i<3;i++){c.beginPath();c.arc(e.x,e.y,8+t*175+i*9,0,Math.PI*2);c.stroke();}c.restore();return;}
    if(e.type==='boundary'){
      if(t>=.18)return;
      c.save();c.translate(e.x,e.y);c.rotate(e.angle);c.globalAlpha=1-t/.18;
      const span=3+t*68;
      pathLine(c,[[-span,0],[span,0]],palette[e.team],3);
      pathLine(c,[[-span*.55,0],[span*.55,0]],'#fff4dc',1.25);c.restore();return;
    }
    if(!['steal','blast','hit','drop','land','wide'].includes(e.type))return;
    c.save();c.globalAlpha=limit(1-t/.46);c.translate(e.x,e.y);
    const impact=e.type==='blast',color=impact?'#ffa361':e.type==='hit'?'#ff968b':'#ffe19b';
    if(impact){const g=c.createRadialGradient(0,0,1,0,0,19+t*80);g.addColorStop(0,'#ffe9aeaa');g.addColorStop(.52,'#ffa88680');g.addColorStop(1,'#e66e5200');c.fillStyle=g;c.fillRect(-70,-70,140,140);}
    for(let i=0;i<(impact?12:5);i++){c.rotate(2*Math.PI/(impact?12:5));const r=(impact?12:8)+t*(impact?100:38);pathLine(c,[[r,0],[r+(impact?9:4)*(1-t),0]],color,impact?2.6:1.45);}c.restore();
  }
}

export {CourtView};
