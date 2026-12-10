import {recoveryContact} from '../recovery.js';
import {CombatDash} from './challenger/dash.js';
import {portalPoint,roomPoint} from '../../level/arena-geometry.js';
import {BallMatch} from './match.js';
import {CourtView} from './view.js';
import {StudyControls} from './controls.js';
import {StadiumCourt,toStadium,toPitch,floorScale} from './stadium-court.js';
import {Locker} from './locker.js';
import {NeutralRobots} from './neutral-robots.js';
import {CapacityPoses} from './challenger/capacity-poses.js';
import {limit} from './athlete.js';

export class StadiumSession{
  constructor(workspace,atlas){
    this.ws=workspace;this.atlas=atlas;this.canvas=workspace.el('matchView');
    this.view=new CourtView(this.canvas);this.input=new StudyControls(this.canvas,this.view);
    this.onVisible=()=>this.resume();document.addEventListener('visibilitychange',this.onVisible);
    this.team=0;
  }
  async start(){
    this.stop();const token=this.sequence;
    const w=this.ws,g=w.g,plan=w.plan;
    const rooms=[0,1].map(t=>new Locker(t,plan.players));
    await Promise.all(rooms.map(r=>r.prepare(this.atlas)));
    if(token!==this.sequence)return;
    this.entryUntil=0;this.doorNear=false;this.lastDoors=0;this.previousUse=false;
    this.rooms=rooms;this.court=new StadiumCourt(g,plan,(team,b)=>this.goal(team,b));
    this.match=new BallMatch(this.court,'play');this.match.constrain=b=>this.court.constrain(b);
    this.robots=new NeutralRobots(g);this.pick(this.team,1);
    this.savedView={zoom:w.zoom,center:{...w.center}};w.zoom=1;w.center={x:0,y:0};w.setView();
    this.setCamera(1.9);
    this.scores();w.art.livePlayers=[];w.art.testPlayers.clear();w.art.drawTestPlayers();
    w.art.openRobotGates.clear();w.art.goalReplay.stop();w.art.clearDelivery();w.art.animateBallDelivery();
    this.canvas.hidden=false;this.running=true;this.canvas.focus({preventScroll:true});this.resume();
  }
  scores(){this.match.score.forEach((v,i)=>this.ws.el(i?'scoreB':'scoreA').textContent=v);}
  pick(team,number){
    this.team=team;
    if(!this.match)return;
    const p=this.match.players.find(p=>p.team===team&&p.number===number);
    if(!p)return;
    const old=this.match.players[this.match.focus];
    if(old?.inLocker&&old!==p)this.leave(old);
    this.match.focus=p.id;this.match.team=team;
    this.input.clear();this.previousUse=false;this.hudStamp=null;
    this.ws.el('pilot').value=String(p.id);
  }
  approach(){
    const m=this.match;if(!m)return;
    const p=m.players[m.focus];if(p.inLocker)return;
    const gate=this.ws.g.annexes[p.team],spot=portalPoint(gate,0,26),at=toPitch(spot.x,spot.y);
    if(m.ball.owner===p.id)m.loose(p.x,p.y,0,0,0);
    this.place(p,at);this.canvas.focus({preventScroll:true});
  }
  place(p,point){
    p.leaveDefence();p.motor.x=point.x;p.motor.y=point.y;p.motor.vx=p.motor.vy=0;
    p.cache=null;p.dash=new CombatDash.Dash();
  }
  enter(p){
    const room=this.rooms[p.team];p.inLocker=true;p.charge=null;p.throwMotion=null;p.lock=null;
    this.place(p,{x:room.w/2,y:room.h-36});p.motor.yaw=p.motor.wantedYaw=0;
    this.entryUntil=this.match.time+.48;
  }
  leave(p){
    const gate=this.ws.g.annexes[p.team],point=portalPoint(gate,0,29);
    p.inLocker=false;this.place(p,toPitch(point.x,point.y));p.motor.yaw=p.motor.wantedYaw=gate.a*Math.PI/180+Math.PI;
    this.entryUntil=this.match.time+.6;
  }
  goal(team,b){
    const w=this.ws,side=team?'a':'b',away=team?-1:1;
    this.scores();w.show.goal(team?'b':'a');w.el('rigAnchor').value=w.show.selected;
    this.pendingRestartTeam=1-team;w.art.clearDelivery();
    const half=w.plan.goal*4.5;
    w.art.goalReplay.playArrival(side,{target:limit(toStadium(b).y,-half+4,half-4),
      slope:limit(b.vy/Math.max(1,Math.abs(b.vx)),-.8,.8),speed:Math.abs(b.vx)*floorScale,yaw:away*b.yaw});
    w.art.animateBallDelivery();
  }
  step(dt,i){
    const m=this.match,p=m.players[m.focus],room=this.rooms[p.team],gate=this.ws.g.annexes[p.team];
    if(p.inLocker){
      room.step(p,i,m.time,dt);
      if(i.use&&!this.previousUse)room.buy(p);
      if(m.time>this.entryUntil&&Math.abs(p.x-room.w/2)<25&&p.y>=room.h-17&&i.y>.15)this.leave(p);
      m.step(dt,{});
    }else{
      m.step(dt,i);
      const local=roomPoint(gate,toStadium(p));
      this.doorNear=Math.abs(local.x)<gate.clear/2-2&&local.y<24&&local.y>=0;
      if(p.down<=0&&m.ball.owner!==p.id&&this.doorNear&&m.time>(this.entryUntil||0)){
        const rad=gate.a*Math.PI/180,press=(i.x||0)*Math.sin(rad)-(i.y||0)*Math.cos(rad);
        if((local.y<=12.5&&press>.25)||(i.use&&!this.previousUse))this.enter(p);
      }
    }
    this.previousUse=i.use;
    for(const athlete of m.players){
      const position=toStadium(athlete);
      athlete.atRecovery=!athlete.inLocker&&athlete.down<=0&&this.court.g.recovery.some(s=>s.team===athlete.team&&recoveryContact(position,s));
      if(!athlete.atRecovery){athlete.healElapsed=0;continue;}
      athlete.healElapsed=(athlete.healElapsed||0)+dt;
      if(athlete.healElapsed>=1){athlete.health=Math.min(3,athlete.health+1);athlete.healElapsed-=1;}
    }
    this.robots.step(m,dt);
    const art=this.ws.art;
    if(this.pendingRestartTeam!=null&&art.restartPhase==='rising'){
      for(const player of m.players)this.court.repelFromCentre(player,dt);
      if(art.advanceLift(dt)){
        m.restartAtCentre(this.pendingRestartTeam);this.pendingRestartTeam=null;
        this.ws.show.kickoff(false);
      }
    }else if(art.restartPhase==='ready'&&m.ball.pickupTeam==null){
      art.clearDelivery();
    }
  }
  updateDoors(){
    const m=this.match,art=this.ws.art;
    art.livePlayers=m.players.filter(p=>!p.inLocker&&p.down<=0).map(p=>({...toStadium(p),team:p.team?'b':'a'}));
    for(const p of m.players)if(p.inLocker&&m.time<this.entryUntil){
      const g=this.ws.g.annexes[p.team];art.livePlayers.push({...portalPoint(g,0,8),team:g.team});
    }
    art.openRobotGates.clear();if(this.robots.gate)art.openRobotGates.add(this.robots.gate.number);
    art.updateGates();
  }
  refreshOffers(){for(const room of this.rooms||[])room.refresh();}
  setCamera(value){
    this.magnification=limit(value,1,3.2);
    const world=this.ws.el('fieldWorld'),size=100*this.magnification+'%';
    world.style.width=world.style.height=size;
    this.ws.el('minus').disabled=this.magnification<=1;
    this.ws.el('plus').disabled=this.magnification>=3.2;
    this.ws.show.resize();this.ws.art.goalReplay.resize();
  }
  follow(p){
    const w=this.ws,world=w.el('fieldWorld'),viewport=this.canvas.getBoundingClientRect();
    const box=w.svg.getBoundingClientRect(),k=w.svg.getScreenCTM();
    const b=this.match.ball,focus=toStadium(p),ball=toStadium(b);
    const weight=b.kind==='flight'?.3:.12;
    const x=focus.x+limit(ball.x-focus.x,-90,90)*weight,y=focus.y+limit(ball.y-focus.y,-65,65)*weight;
    const tx=limit(viewport.width/2-(k.a*x+k.e-box.left),viewport.width-box.width,0);
    const ty=limit(viewport.height/2-(k.d*y+k.f-box.top),viewport.height-box.height,0);
    const now=performance.now(),smooth=this.camTime?1-Math.exp(-Math.min(.1,(now-this.camTime)/1000)*10):1;
    this.cameraX=(this.cameraX??tx)+(tx-(this.cameraX??tx))*smooth;
    this.cameraY=(this.cameraY??ty)+(ty-(this.cameraY??ty))*smooth;this.camTime=now;
    world.style.transform='translate('+this.cameraX.toFixed(2)+'px,'+this.cameraY.toFixed(2)+'px)';
  }
  render(){
    const m=this.match,w=this.ws,p=m.players[m.focus],r=this.canvas.getBoundingClientRect(),room=this.rooms[p.team];
    let frame;
    if(p.inLocker){
      const scale=Math.min(r.width/(room.w+36),r.height/(room.h+36));
      frame={x:room.w/2,y:room.h/2,scale,room:c=>room.draw(c,p,m.time)};
    }else{
      this.follow(p);const k=w.svg.getScreenCTM();if(!k?.a)return;
      const centre=toPitch((r.left+r.width/2-k.e)/k.a,(r.top+r.height/2-k.f)/k.d);
      frame={...centre,scale:k.a*floorScale,robots:c=>this.robots.draw(c)};
    }
    this.view.draw(m,frame);
    const restart=m.ball.pickupTeam==null?'':'Engagement · première touche à l’équipe '+(m.ball.pickupTeam?'B':'A');
    const text=p.inLocker?room.prompt(p):p.atRecovery?(p.health===3?'Santé maximale':'Soin en cours'):this.doorNear?(m.ball.owner===p.id?'Passe le ballon pour entrer au vestiaire.':'Avance vers le seuil · Croix / Entrée pour entrer.'):p.down>0?'Challenger KO':m.protectedAt(p)?'Camp protégé · arme au repos':p.cover.face&&p.cover.exposure===0?'Adossé au couvert':m.ball.kind==='goal'?'But · remise en jeu au centre':restart||(m.ball.owner===p.id?'Tu portes le ballon':m.ball.kind==='loose'?'Ballon libre':'');
    const name=CapacityPoses.profiles[p.carry.item].label;
    const line=(p.team?'B':'A')+p.number+' · '+(p.inLocker?'Vestiaire':'Terrain')+' · '+name+' · '+Math.max(0,p.health)+'/3 PV · '+p.credits+' crédits';
    const carrying=m.ball.owner===p.id;
    if(this.touchCarrier!==carrying){
      w.root.querySelector('[data-pad=shot]').textContent=carrying?'Frappe':'Couvert';
      w.root.querySelector('[data-pad=through]').textContent=carrying?'Profondeur':'Défense';
      this.touchCarrier=carrying;
    }
    if(this.hudStamp!==line+text){
      w.el('playerStatus').textContent=line;w.el('playPrompt').textContent=text;this.hudStamp=line+text;
    }
  }
  resume(){
    cancelAnimationFrame(this.frame);this.previous=null;this.balance=0;
    this.input.active=!!this.running&&this.ws.active&&!document.hidden;
    if(!this.input.active){this.input.clear();return;}
    const draw=now=>{
      const elapsed=this.previous===null?0:Math.min(.08,(now-this.previous)/1000);
      this.previous=now;this.balance+=elapsed;
      const i=this.input.sample(this.match.players[this.match.focus]);
      while(this.balance>=1/120){this.step(1/120,i);this.balance-=1/120;}
      if(!this.lastDoors||now-this.lastDoors>90){this.updateDoors();this.lastDoors=now;}
      this.render();this.frame=requestAnimationFrame(draw);
    };
    this.frame=requestAnimationFrame(draw);
  }
  stop(){
    this.sequence=(this.sequence||0)+1;this.running=false;this.input.active=false;this.input.clear();this.pendingRestartTeam=null;
    cancelAnimationFrame(this.frame);this.canvas.hidden=true;
    if(this.match){
      const world=this.ws.el('fieldWorld');world.style.cssText='';
      this.cameraX=this.cameraY=this.camTime=null;
      if(this.savedView){this.ws.zoom=this.savedView.zoom;this.ws.center=this.savedView.center;this.ws.setView();}
      const art=this.ws.art;art.livePlayers=null;art.openRobotGates.clear();art.goalReplay.stop();
      art.clearDelivery();art.animateBallDelivery();art.updateGates();this.match=null;
    }
  }
  dispose(){this.stop();this.input.abort.abort();document.removeEventListener('visibilitychange',this.onVisible);}
}
