import {AirTrail} from './air-trail.js';
import {Court, bounds, limit, between, heading, teamNames, Athlete} from './athlete.js';
import {BallArt} from './ball-art.js';
import {CapacityPoses} from './challenger/capacity-poses.js';
import {TrialEquipment} from './challenger/equipment.js';
import {TrialMotion} from './challenger/motion.js';
import {BallFlight} from './flight.js';
import {Handling} from './handling.js';
import {BallTackle} from './tackle.js';
class BallMatch {
  constructor(scene,mode='observe'){
    this.scene=scene;this.mode=mode;this.time=0;this.score=[0,0];this.selection={};
    const half=scene.p.length/2;
    this.players=scene.p.map(([x,y],id)=>{const a=new Athlete(id,Number(id>=half),x,y);a.number=id%half+1;return a;});
    this.focus=scene.focus??0;this.team=this.players[this.focus].team;
    if(scene.id==='push')this.players[this.focus].carry=new TrialEquipment.Carry('grenade');
    if(scene.item)this.players[this.focus].carry=new TrialEquipment.Carry(scene.item);
    if(scene.item==='heal')this.players[this.focus].health=2;
    this.history=[];this.events=[];this.effects=[];this.bolts=[];this.trail=[];this.resetIn=0;
    this.ball={kind:'loose',owner:null,x:0,y:0,z:0,vx:0,vy:0,vz:0};this.turrets=[];
    this.walls=scene.walls;
    this.constrain=this.walls.length?body=>{for(const wall of this.walls)wall.constrain(body);}:undefined;
    this.gotAt=0;
    if(scene.loose){[this.ball.x,this.ball.y]=scene.loose;}else this.possess(this.players[0],'start');
  }
  tell(type,label,p,point=p){
    this.events.push({time:this.time,type,label,id:p?.id});if(this.events.length>80)this.events.shift();
    if(point)this.effects.push({type,x:point.x,y:point.y,age:0,team:p?.team??0});
  }
  protectedAt(p){return Boolean(this.scene.protectedAt?.(p));}
  concealedFrom(observer,target){
    const cover=target.cover;
    return Boolean(cover?.face&&cover.exposure===0&&cover.face.wall.blocks(observer,target));
  }
  canTarget(observer,target){
    return !target.inLocker&&target.down<=0&&!this.protectedAt(target)&&!this.concealedFrom(observer,target);
  }
  interceptCamp(from,to){
    const hit=this.scene.campHit?.(from,to);
    if(!hit)return false;
    this.effects.push({...hit,type:'boundary',age:0});
    return true;
  }
  targets(p){
    return this.players.filter(q=>!q.inLocker&&q!==p&&q.team===p.team&&q.down<=0&&between(q,p)<=Court.pass);
  }
  target(p){
    const choices=this.targets(p);
    return choices.find(q=>q.id===this.selection[p.id])||choices[0];
  }
  possess(p,type){
    this.trail.length=0;
    const previous=this.players[this.ball.owner];
    const from=previous?previous.socket(this):BallArt.visible(this.ball);
    if(previous){previous.gather=null;previous.throwMotion=null;previous.charge=null;previous.firstTouch=false;previous.cache=null;}
    this.ball={kind:'carried',owner:p.id,x:from.x,y:from.y,z:0};
    this.gotAt=this.time;
    p.leaveDefence();p.throwMotion=null;p.charge=null;p.firstTouch=false;
    p.gather=type==='start'?null:BallArt.contact(p,from,type==='pickup');
    if(type==='start')return;
    const labels={receive:'Passe reçue',intercept:'Interception',steal:'Ballon arraché en dash',pickup:'Ballon ramassé'};
    this.tell(type,labels[type],p,type==='steal'?p:null);
    p.firstTouch=!!this.contactPass?.[p.id];
    if(this.scene.followReceiver&&p.team===this.team&&this.focus!==p.id){
      this.focus=p.id;
      if(this.mode==='play'&&this.manual){
        // A held face button belongs to the gesture started by the previous runner.
        p.last={...p.last,shot:this.manual.shot,through:this.manual.through,clear:this.manual.clear,pass:this.manual.pass};
        p.firstTouch=!!this.manual.pass&&!this.previousManual?.pass;
      }
    }
  }
  aimPoint(p,kind,charge,dx,dy){
    const n=Math.hypot(dx,dy),direction=n>.14?{x:dx/n,y:dy/n}:{x:p.team?-1:1,y:0};
    const dist=BallFlight.range(kind,charge);
    return {x:p.x+direction.x*dist,y:p.y+direction.y*dist};
  }
  release(p,kind,end,power,target){
    const track=p.track(end),gesture=kind==='through'?'deep':kind;
    const wind=kind==='shot'?p.shotTime():track.key.sweep===undefined?-.25:0;
    // A first-touch command is stored through the short intake. The pass cannot
    // skip from the incoming ball to a different position on the new carrier.
    const waiting=!!p.gather&&p.gather.age<Handling.joinFrames/Handling.hz;
    p.throwMotion={kind,gesture,end,power,target:target?.id,track,time:wind,waiting,released:false};
    // Keep the stick displacement through the wind-up, even if the runner
    // turns or takes another stride before the ball leaves the glove.
    if(kind==='through'||kind==='clear')p.throwMotion.travel={x:end.x-p.x,y:end.y-p.y};
    p.cache=null;
    if(!waiting){
      p.gather=null;
      if(wind===0)this.launch(p);
    }
  }
  advanceThrow(p,dt){
    const a=p.throwMotion;
    if(a.waiting){
      if(p.gather&&p.gather.age<Handling.joinFrames/Handling.hz)return;
      p.gather=null;a.waiting=false;
    }
    a.time=Math.min(0,a.time+dt*(a.kind==='shot'?4:1));
    p.cache=null;
    if(a.time===0)this.launch(p);
  }
  launch(p){
    const a=p.throwMotion,{kind,power,target}=a,start=p.socket(this);
    const end=a.travel?{x:start.x+a.travel.x,y:start.y+a.travel.y}:a.end;
    const dist=between(start,end);
    const speed=BallFlight.speed(kind,power);
    const duration=Math.max(1/120,dist/speed);
    this.ball={kind:'flight',owner:null,thrower:p.id,team:p.team,move:kind,start,end,age:0,duration,
      ...BallFlight.parameters(kind,start,end,duration,power),
      x:start.x,y:start.y,z:0,yaw:start.yaw,lift:start.lift,chest:kind!=='shot'&&a.track.key.sweep!==undefined,
      vx:(end.x-start.x)/duration,vy:(end.y-start.y)/duration,target};
    const previous=this.ball,axis=a.track.target;
    a.strokeSpeed=limit(((start.x-previous.x)*Math.sin(axis)-(start.y-previous.y)*Math.cos(axis))*Handling.hz,96*TrialMotion.scale,230*TrialMotion.scale);
    a.start=start;a.released=true;p.cache=null;
    this.trail=[{x:start.x,y:start.y,z:0,t:this.time}];
    this.tell(kind,{pass:'Passe assistée',through:'Passe en profondeur',clear:'Dégagement',shot:'Frappe au but'}[kind],p,start);
  }
  actions(p,i,dt){
    if(p.down>0||this.ball.owner!==p.id){p.charge=null;return;}
    if(p.throwMotion&&!p.throwMotion.released){this.advanceThrow(p,dt);return;}
    const choices=this.targets(p),next=Math.sign(i.next||0);
    if(next&&next!==p.last.next&&choices.length){
      const index=choices.indexOf(this.target(p));
      this.selection[p.id]=choices[(index+next+choices.length)%choices.length].id;
    }
    const passPressed=p.firstTouch||(i.pass&&!p.last.pass);
    p.firstTouch=false;
    const key=p.charge?.key||(passPressed?'pass':['shot','through','clear'].find(button=>i[button]&&!p.last[button]));
    if(!key)return;
    const c=p.charge??={key,age:0,dx:p.team?-1:1,dy:key==='shot'?(220-p.y)/Math.max(1,Math.abs((p.team?Court.left:Court.right)-p.x)):0};
    if(Math.hypot(i.x||0,i.y||0)>.16){c.dx=i.x;c.dy=i.y;}
    if(i[key]){c.age+=dt;return;}
    const power=BallFlight.charge(c.age);
    if(key==='pass'){
      const receiver=this.target(p);
      if(receiver){
        const flightTime=between(p,receiver)/BallFlight.speed(key,power);
        const end={x:limit(receiver.x+receiver.motor.vx*flightTime*.86,bounds.left,bounds.right),
          y:limit(receiver.y+receiver.motor.vy*flightTime*.86,bounds.top,bounds.bottom)};
        this.release(p,key,end,power,receiver);
      }else this.tell('range','Partenaire hors de portée',p);
    }else this.release(p,key,this.aimPoint(p,key,power,c.dx,c.dy),power);
    p.charge=null;
  }
  fire(p){
    if(p.inLocker||this.protectedAt(p))return false;
    const r=p.pose(this).solvedRig,a=r.weaponAngle+p.motor.yaw,item=p.carry.item;
    const dx=Math.sin(a),dy=-Math.cos(a);
    if(item==='turret'){
      // The disc leaves the throwing glove at the release key on its own board.
      this.turrets=this.turrets.filter(d=>d.owner!==p.id||d.age>=.48);
      this.turrets.push({owner:p.id,team:p.team,x:p.x,y:p.y,age:-.155,yaw:a,cooldown:0});
      this.tell('deploy','Tourelle lancée',p,null);return true;
    }
    const tip=p.world(r.muzzle),impulse=item==='grenade',speed=impulse?375:item==='sniper'?735:item==='pistol'?425:565;
    if(this.walls.some(w=>w.blocks(p,tip))||this.interceptCamp(p,tip))return true;
    this.bolts.push({x:tip.x,y:tip.y,vx:dx*speed,vy:dy*speed,team:p.team,age:0,item,impulse});
    if(!this.events.some(e=>e.type==='fire'&&this.time-e.time<.6))
      this.tell('fire',CapacityPoses.profiles[item].short+' · tir',p,null);
    return true;
  }
  updateTurrets(dt){
    for(const disc of this.turrets){
      const age=disc.age;disc.age+=dt;
      if(disc.retired||disc.age<0)continue;
      if(age<0){
        const owner=this.players[disc.owner],r=owner.pose(this).solvedRig;
        const tip=owner.world(r.grip);if(this.protectedAt(owner)||this.interceptCamp(owner,tip)){disc.retired=true;continue;}
        disc.start=tip;disc.yaw=owner.motor.yaw+r.weaponAngle;disc.launchYaw=disc.yaw;
        disc.end={x:limit(tip.x+Math.sin(disc.yaw)*81,bounds.left,bounds.right),y:limit(tip.y-Math.cos(disc.yaw)*81,bounds.top,bounds.bottom)};
      }
      const t=limit(disc.age/.48);
      const next={x:Handling.mix(disc.start.x,disc.end.x,t),y:Handling.mix(disc.start.y,disc.end.y,t)};
      if(t<1||age<.48){
        if(this.interceptCamp(age<0?disc.start:disc,next)){disc.retired=true;continue;}
      }
      Object.assign(disc,next);
      if(t<1){disc.yaw=disc.launchYaw+t*3.26;continue;}
      if(age<.48)for(const other of this.turrets)if(other!==disc&&other.owner===disc.owner&&other.age>disc.age)other.retired=true;
      disc.cooldown-=dt;
      const enemy=this.players.filter(q=>q.team!==disc.team&&this.canTarget(disc,q)&&between(q,disc)<165)
        .sort((a,b)=>between(a,disc)-between(b,disc))[0];
      if(!enemy||disc.retired)continue;
      disc.yaw=heading(enemy.x-disc.x,enemy.y-disc.y);
      if(disc.cooldown<=0){
        this.bolts.push({x:disc.x,y:disc.y,vx:Math.sin(disc.yaw)*320,vy:-Math.cos(disc.yaw)*320,team:disc.team,age:0,item:'turret'});
        disc.cooldown=.65;
      }
    }
    this.turrets=this.turrets.filter(d=>!d.retired);
  }
  blast(b){
    this.effects.push({type:'blast',x:b.x,y:b.y,age:0,team:b.team});
    for(const a of this.players){const d=between(a,b);if(a.inLocker||this.protectedAt(a)||this.scene.campHit?.(b,a)||a.team===b.team||a.down>0||d>81)continue;
      const ux=d>2?(a.x-b.x)/d:Math.sign(b.vx),uy=d>2?(a.y-b.y)/d:0;
      a.kick={x:ux*(485-d*2),y:uy*(485-d*2)};}
  }
  projectiles(dt){
    this.bolts=this.bolts.filter(b=>{
      b.yaw=(b.yaw??-.85)+Math.min(3,Math.hypot(b.vx,b.vy)*.022)*dt;
      const end={x:b.x+b.vx*dt,y:b.y+b.vy*dt};
      if(this.protectedAt(b)||this.interceptCamp(b,end))return false;
      if(this.walls.some(w=>w.blocks(b,end))){if(b.impulse)this.blast(b);return false;}
      b.x=end.x;b.y=end.y;b.age+=dt;
      const hit=this.players.find(p=>!p.inLocker&&!this.protectedAt(p)&&p.team!==b.team&&p.down<=0&&between(p,b)<(b.impulse?23:16));
      if(b.impulse&&(hit||b.age>.54)){this.blast(b);return false;}
      if(hit){
        this.effects.push({type:'hit',x:b.x,y:b.y,age:0,team:b.team});hit.health-=b.item==='sniper'?2:1;
        if(hit.health<=0){
          hit.down=3;hit.leaveDefence();hit.charge=null;this.tell('ko','KO',hit);
          if(this.ball.owner===hit.id){this.loose(hit.x,hit.y,0,0,0);this.tell('drop','Ballon lâché au KO',hit);}
        }
        return false;
      }
      return b.age<1&&b.x>Court.left&&b.x<Court.right&&b.y>Court.top&&b.y<Court.bottom;
    });
  }
  loose(x,y,vx,vy,vz,z=0){
    this.trail.length=0;
    const owner=this.players[this.ball.owner];
    if(owner){owner.gather=null;owner.charge=null;owner.throwMotion=null;owner.firstTouch=false;owner.cache=null;}
    const last=this.ball;
    this.ball={kind:'loose',owner:null,x,y,z,vx,vy,vz,yaw:last.yaw??-.85,lift:0,
      move:['through','clear'].includes(last.move)?last.move:undefined,profile:last.profile};
  }
  restartAtCentre(team){
    const [x,y]=this.scene.loose;
    this.loose(x,y,0,0,0);
    this.ball.pickupTeam=team;
  }
  goal(team,b){
    this.trail.length=0;
    this.score[team]++;this.scene.goal(team,b);this.ball={kind:'goal',owner:null,x:b.x,y:b.y,z:0,yaw:b.yaw,lift:b.lift};
    this.tell('goal','But '+teamNames[team],this.players.find(p=>p.team===team),b);
  }
  firstContact(ball,from){
    const dx=ball.x-from.x,dy=ball.y-from.y,length2=dx*dx+dy*dy,radius=19;
    // Clip the swept segment to the part of a clearance that a glove can reach.
    // This also catches a descending lob when it lowers inside a player's reach.
    let low=0,high=1;
    if(ball.kind==='flight'&&ball.move==='clear'){
      const reach=BallFlight.catchHeight;
      if(from.z>reach&&ball.z>reach)return null;
      if(from.z>reach)low=(from.z-reach)/(from.z-ball.z);
      if(ball.z>reach)high=(reach-from.z)/(ball.z-from.z);
    }
    let first=null;
    for(const p of this.players){
      if(p.inLocker||p.down>0||p.id===ball.thrower&&ball.age<.19)continue;
      if(ball.pickupTeam!=null&&p.team!==ball.pickupTeam)continue;
      const ox=from.x-p.x,oy=from.y-p.y,c=ox*ox+oy*oy-radius*radius;
      let t=low;
      if(length2){
        const dot=ox*dx+oy*dy,disc=dot*dot-length2*c;
        if(disc<0)continue;
        const half=Math.sqrt(disc);
        t=Math.max(low,(-dot-half)/length2);
        if(t>Math.min(high,(-dot+half)/length2))continue;
      }else if(c>0)continue;
      if(!first||t<first.t)first={p,t};
    }
    return first;
  }
  updateBall(dt){
    const b=this.ball;
    if(b.kind==='carried'){
      const p=this.players[b.owner],s=p.socket(this);b.x=s.x;b.y=s.y;
      b.yaw=s.yaw;b.lift=s.lift;
      return;
    }
    if(b.kind==='goal')return;
    const from={x:b.x,y:b.y,z:b.z},lastX=b.x;
    if(b.kind==='flight'){
      b.age+=dt;const t=limit(b.age/b.duration);
      b.x=b.start.x+(b.end.x-b.start.x)*t;b.y=b.start.y+(b.end.y-b.start.y)*t;
      b.z=BallFlight.height(b);BallArt.orientFlight(b);
    }else{
      b.x+=b.vx*dt;b.y+=b.vy*dt;b.z+=b.vz*dt;b.vz-=300*dt;
      if(b.z<=0){b.z=0;if(b.vz< -26)this.trail.length=0;b.vz=b.vz< -26?-b.vz*.32:0;}
      const friction=Math.exp(-dt*(b.z>1?1.5:5.2));b.vx*=friction;b.vy*=friction;
    }
    if(b.z<17&&this.walls.some(w=>w.blocks(from,b))){
      const wall=this.walls.find(w=>w.blocks(from,b)),near=wall.spine.nearest(from);
      const d=near.d||1,nx=(from.x-near.x)/d,ny=(from.y-near.y)/d,along=b.vx*nx+b.vy*ny;
      this.loose(near.x+nx*(wall.radius+2),near.y+ny*(wall.radius+2),(b.vx-2*along*nx)*.46,(b.vy-2*along*ny)*.46,12);return;
    }
    const crossing=b.x<=Court.left||b.x>=Court.right;
    const hit=this.firstContact(b,from);
    if(hit){
      const x=from.x+(b.x-from.x)*hit.t,y=from.y+(b.y-from.y)*hit.t;
      if(x>Court.left&&x<Court.right&&y>Court.top&&y<Court.bottom){
        b.x=x;b.y=y;b.z=from.z+(b.z-from.z)*hit.t;
        this.possess(hit.p,b.kind==='loose'?'pickup':hit.p.team===b.team?'receive':'intercept');return;
      }
    }
    const opposingLine=b.team===0?lastX<Court.right&&b.x>=Court.right:lastX>Court.left&&b.x<=Court.left;
    if(opposingLine&&b.move==='shot'){
      const plane=b.team?Court.left:Court.right,t=(plane-lastX)/(b.x-lastX);
      const y=from.y+(b.y-from.y)*t;
      if(y>Court.goalTop&&y<Court.goalBottom){b.x=plane;b.y=y;this.goal(b.team,b);return;}
    }
    const side=this.scene.touchline(b);
    if(side){
      this.loose(side.x,side.y,b.vx*.48,-b.vy*.45,12);return;
    }
    if(crossing||b.y<=Court.top||b.y>=Court.bottom){
      const x=limit(b.x,Court.left+.1,Court.right-.1),y=limit(b.y,Court.top+.1,Court.bottom-.1);
      const vx=crossing?-b.vx*.41:b.vx*.49,vy=(y!==b.y?-1:1)*b.vy*.45;
      if(b.kind==='flight')this.tell('wide',b.move==='shot'?'Tir hors cadre':'Contact avec la bande',null,{x,y});
      this.loose(x,y,vx,vy,22,Math.min(5,b.z));return;
    }
    if(b.kind==='flight'&&b.age>=b.duration){
      this.loose(b.x,b.y,b.vx*.26,b.vy*.26,Math.min(38,b.peak/b.arcTime));this.tell('land','Ballon libre',null,b);
    }
  }
  separatePlayers(){
    const move=(p,dx,dy)=>{p.motor.x=limit(p.x+dx,bounds.left,bounds.right);p.motor.y=limit(p.y+dy,bounds.top,bounds.bottom);p.cache=null;};
    const players=this.players;
    for(let i=0;i<players.length;i++){
      const p=players[i];if(p.down>0||p.inLocker)continue;
      for(let j=i+1;j<players.length;j++){
        const q=players[j];if(q.down>0||q.inLocker)continue;const dx=q.x-p.x,dy=q.y-p.y,d=Math.hypot(dx,dy);
        if(d>=23)continue;
        if(BallTackle.yieldLane(p,q,move)||BallTackle.yieldLane(q,p,move))continue;
        const depth=23-d,ux=d?dx/d:1,uy=d?dy/d:0;
        // After an early tackle the runner slides against the carrier instead
        // of pushing them downfield for the rest of the burst.
        const pHolds=this.ball.owner===p.id&&q.dash.active&&q.dash.contacts.has(p.id);
        const qHolds=this.ball.owner===q.id&&p.dash.active&&p.dash.contacts.has(q.id);
        const share=pHolds?0:qHolds?1:.5;
        move(p,-ux*depth*share,-uy*depth*share);move(q,ux*depth*(1-share),uy*depth*(1-share));
      }
      const r=this.scene.robot;
      if(r){const dx=p.x-r.x,dy=p.y-r.y,d=Math.hypot(dx,dy);if(d<32)move(p,(d?dx/d:1)*(32-d),(d?dy/d:0)*(32-d));}
      this.constrain?.(p.motor);
    }
  }
  step(dt,manual={}){
    this.time+=dt;
    const focus=this.focus,inputs=this.players.map(p=>this.mode==='play'&&p.id===focus?manual:this.scene.pilot(this,p));
    this.previousManual=this.manual;this.manual=manual;
    this.contactPass=inputs.map((input,i)=>input.pass&&!this.players[i].last.pass);
    this.players.forEach((p,i)=>!p.inLocker&&p.move(inputs[i],this,dt));
    const carrier=this.players[this.ball.owner],hit=BallTackle.firstHit(this,carrier);
    if(hit)BallTackle.displace(carrier,hit,this.walls);
    this.separatePlayers();
    this.players.forEach((p,i)=>{
      if(p.dashStep)p.dash.distance+=Math.min(p.dashStep,Math.hypot(p.x-p.stepX,p.y-p.stepY));
      if(!hit||p!==carrier)this.actions(p,inputs[i],dt);
      p.last=inputs[i];
    });
    if(hit)this.possess(hit.runner,'steal');
    this.updateTurrets(dt);this.projectiles(dt);this.updateBall(dt);
    this.effects=this.effects.filter(e=>(e.age+=dt)<(e.type==='goal'?1.45:.58));
    AirTrail.record(this);
    this.players.forEach(p=>p.cache=null);
  }
}

export {BallMatch};
