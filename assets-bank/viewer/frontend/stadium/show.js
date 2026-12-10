import {teams} from './plan.js';
import {sportPen} from './zone-markings.js';

const tau=2*Math.PI;
const saturate=n=>Math.max(0,Math.min(1,n));
function tint(hex,gain){
  const rgb=[1,3,5].map(i=>Math.round(parseInt(hex.slice(i,i+2),16)*Math.sqrt(saturate(gain))));
  return 'rgb('+rgb.join(',')+')';
}
function pool(ctx,x,y,rx,ry,angle,color,power){
  if(power<=.003)return;
  ctx.save();ctx.translate(x,y);ctx.rotate(angle);ctx.scale(rx,ry);
  const gradient=ctx.createRadialGradient(0,0,0,0,0,1);
  gradient.addColorStop(0,color);gradient.addColorStop(1,color+'00');
  ctx.globalAlpha=saturate(power);ctx.fillStyle=gradient;ctx.fillRect(-1,-1,2,2);ctx.restore();
}
function projectBeam(light,head,a,radius,colour,power,halo){
  const {x,y}=head.aim;
  const beam=light.createLinearGradient(head.x,head.y,x,y);
  beam.addColorStop(0,colour);beam.addColorStop(.58,colour+'70');beam.addColorStop(1,colour+'00');
  const nx=-Math.sin(a)*radius*.48,ny=Math.cos(a)*radius*.48;
  light.globalAlpha=power*(.07+.13*halo);light.fillStyle=beam;
  light.beginPath();light.moveTo(head.x,head.y);light.lineTo(x+nx,y+ny);
  light.quadraticCurveTo(x+Math.cos(a)*radius*.3,y+Math.sin(a)*radius*.3,x-nx,y-ny);light.closePath();light.fill();
  pool(light,x,y,radius,radius*.63,a,colour,power*(.42+.4*halo));
}
function flash(age,duration){
  if(age<0||age>=duration)return 0;
  return Math.min(1,age/.065)*(1-age/duration)**1.4;
}
// Stations describe one scoring cue from the struck net to the far end.
// The halfway branches feed the central ring.
export function scoreWaveStation({kind,team,position:p},receiving){
  if(kind==='halfway')return .49+.14*p;
  if(kind==='centre'){
    const turn=receiving==='a' ? .75-p : p-.25;
    return .58+.34*(turn-Math.floor(turn));
  }
  const near=team===receiving;
  if(kind==='goalArc')return (near ? .04 : .78)+.17*p;
  if(kind==='endLine')return near ? .09+.13*(1-p) : .76+.13*p;
  return near ? .035+.055*Math.abs(2*p-1) : .89+.065*(1-Math.abs(2*p-1));
}
function illuminate(ctx,path,colour,power,halo){
  if(power<=.003)return;
  ctx.strokeStyle=colour;
  if(halo>.001){
    ctx.lineWidth=sportPen*3.1;ctx.globalAlpha=saturate(power*.37*halo);ctx.stroke(path);
  }
  ctx.lineWidth=sportPen;ctx.globalAlpha=saturate(power);ctx.stroke(path);
}
export class StadiumShow {
  constructor(drawing,audience,ambient,glow) {
    this.art=drawing;this.audience=audience;this.canvases=[audience.canvas,ambient,glow];this.selected=1;this.lastAction=1;this.lastCrowd=-1;
    this.contexts=[ambient,glow].map(canvas=>canvas.getContext('2d',{willReadFrequently:true}));
    this.resize();
  }
  resize() {
    const svg=this.art.svg, box=svg.getBoundingClientRect(), matrix=svg.getScreenCTM();
    if (!matrix||!box.width||!box.height)return;
    const dpr=Math.min(window.devicePixelRatio||1,2);
    for(const canvas of this.canvases){
      if(canvas.hidden)continue;
      const width=Math.round(box.width*dpr),height=Math.round(box.height*dpr);
      if(canvas.width!==width||canvas.height!==height){canvas.width=width;canvas.height=height;}
      canvas.getContext('2d').setTransform(matrix.a*dpr,0,0,matrix.d*dpr,(matrix.e-box.left)*dpr,(matrix.f-box.top)*dpr);
    }
    this.audience.paint(this.art.seats);
    if(this.contexts[0].canvas.hidden)return;
    const p=new Path2D();this.art.g.border.forEach(([x,y],i)=>i?p.lineTo(x,y):p.moveTo(x,y));p.closePath();
    this.court=p;
    this.outside=new Path2D(p);this.outside.rect(-3000,-3000,6000,6000);
    this.ambientKey=null;
  }
  origin(f){
    const g=this.art.g;
    if(f.origin==='point'||f.aim==='point')return {x:(f.x/50-1)*g.w,y:(f.y/50-1)*g.h};
    if(f.origin==='centre')return {x:0,y:0};
    const source=f.origin||f.aim;
    return this.anchor(source==='action'?this.lastAction:this.selected);
  }
  anchor(index){
    const {goals}=this.art.g;
    return index===1?{x:0,y:0}:goals[index===0?0:1];
  }
  goal(team){
    this.lastAction=team==='a'?2:0;
    this.selected=this.lastAction;
    this.kickoffTime=null;
    if(this.contexts[1].canvas.hidden)return;
    const settings=this.desk.mix.fx.rings;
    const travel=Math.max(1.8,Math.min(3.2,.7+(2*this.art.g.goalLine)/(settings.speed*9*2)));
    this.goalCue={settings:{...settings,color:teams[team],loop:false},target:this.lastAction,start:this.desk.time,
      receiving:team==='a'?'b':'a',ink:team==='a'?'#299daf':'#de784b',travel};
  }
  kickoff(flashCircle=true){
    this.goalCue=null;this.lastAction=this.selected=1;
    this.kickoffTime=flashCircle&&!this.contexts[1].canvas.hidden?this.desk.time:null;
  }
  drawMarkings(light,boost,halo){
    const d=this.desk,art=this.art,gain=d.gain('zones');
    const cue=this.goalCue,age=cue?d.time-cue.start:0;
    const envelope=cue&&!d.reduced?saturate(age/.13)*saturate((cue.travel+.46-age)/.46):0;
    if(envelope*gain>0){
      art.scoreStrips.setAttribute('stroke',cue.ink);
      art.scoreStrips.setAttribute('opacity',envelope*Math.min(1,gain*2));
      this.scoreLit=true;
    }else if(this.scoreLit){
      art.scoreStrips.setAttribute('opacity',0);this.scoreLit=false;
    }
    if(gain<=0)return;
    const circuit=d.player.frame.channels.zones,tint=d.tint('zones');
    const groundWave=!d.solo&&d.player.layers.fixtures.some(v=>v.settings.targets.includes('ground'));
    const restarting=art.restartPhase==='rising';
    const marks=restarting?art.outerMarkLights:art.allMarkLights;
    light.save();light.clip(art.markingClip);light.lineCap='round';light.lineJoin='round';
    // The usual match look takes two strokes for the whole field. Directional
    // cues reuse the exact same fixed paths as the unlit floor underneath.
    if(circuit.pattern==='steady'&&!circuit.modes&&!groundWave){
      illuminate(light,marks,tint,gain*.48,halo);
    }else{
      for(const mark of art.markLights){
        if(restarting&&mark.kind==='centre')continue;
        const strength=d.neon('zones',mark.station)+.8*boost('ground',mark);
        illuminate(light,mark.path,tint,gain*.48*strength,halo);
      }
    }
    if(envelope>0){
      const clock={turn:age/cue.travel,orientation:1};
      illuminate(light,art.restartTeam?art.outerMarkLights:marks,cue.settings.color,envelope*gain*.6,halo*1.6);
      for(const led of art.scoreLeds){
        if(art.restartTeam&&led.kind==='centre')continue;
        const crest=d.scoreCrest(scoreWaveStation(led,cue.receiving),clock)*envelope*gain;
        if(crest<.008)continue;
        light.lineCap=led.kind==='centre'||led.kind==='goalArc'?'round':'butt';
        illuminate(light,led.path,cue.settings.color,crest*3,halo*3.5);
        light.strokeStyle='#fffcf0';light.lineWidth=sportPen*.75;light.globalAlpha=saturate(crest*1.8);light.stroke(led.path);
      }
    }else if(cue&&d.reduced&&age<.7){
      for(const mark of art.markLights)if(mark.team===cue.receiving&&['goalLine','goalArc'].includes(mark.kind)){
        illuminate(light,mark.path,cue.settings.color,gain*2*flash(age+.04,.7),halo*1.5);
      }
    }
    if(this.kickoffTime!=null){
      const age=d.time-this.kickoffTime;
      if(age>=.95)this.kickoffTime=null;
      else illuminate(light,art.centreLight,'#e1fff0',gain*2*flash(age+.04,.99),halo*2.5);
    }
    light.restore();
  }
  wave(v,x,y){
    const f=v.settings,origin=this.origin(f);
    if(f.pattern==='pulse')return .25+.75*(.5+.5*Math.cos(v.age*tau/f.beat))**2;
    const delta=v.distance-Math.hypot(x-origin.x,y-origin.y);
    const gap=Math.max(.01,f.gap*f.speed*9);
    const index=Math.max(0,Math.min(f.count-1,Math.round(delta/gap)));
    return saturate(1-Math.abs(delta-gap*index)/(f.width*9));
  }
  drawRing(ctx,v,o){
    const f=v.settings;
    ctx.save();if(f.clip)ctx.clip(this.art.playingSurface);
    ctx.strokeStyle=f.color;
    for(let i=0;i<f.count;i++){
      const radius=v.distance-i*f.gap*f.speed*9;
      if(radius<=0||radius>1900)continue;
      for(const [width,alpha] of [[1,.08],[.36,.18],[.09,.55]]){
        ctx.lineWidth=f.width*9*width;ctx.globalAlpha=saturate(alpha*f.level/100*v.weight);
        ctx.beginPath();ctx.arc(o.x,o.y,radius,0,tau);ctx.stroke();
      }
    }
    ctx.restore();
  }
  draw(dt) {
    if(!this.court)return;
    const d=this.desk, art=this.art, g=art.g, frame=d.player.frame, layers=d.player.layers;
    const [ambient,light]=this.contexts;
    light.save();light.resetTransform();light.clearRect(0,0,light.canvas.width,light.canvas.height);light.restore();
    const house=tint(d.tint('stands'),d.gain('stands')),floor=tint(d.tint('floor'),d.gain('floor'));
    if(this.ambientKey!==house+floor){
      ambient.save();ambient.resetTransform();ambient.fillStyle=house;ambient.fillRect(0,0,ambient.canvas.width,ambient.canvas.height);ambient.restore();
      ambient.fillStyle=floor;ambient.fill(this.court);
      ambient.save();ambient.clip(art.wallMask,'evenodd');
      for(const casing of art.wallCasings)ambient.fill(casing);
      ambient.restore();
      for(const casing of art.gateCasings)ambient.fill(casing);
      this.ambientKey=house+floor;
    }
    for(const [key,mask] of [['floor',art.playingSurface],['tiers',this.outside]]){
      if(d.solo)break;
      for(const v of layers[key]){
        const o=this.origin(v.settings), r=d.reduced?1300:Math.min(1500,v.distance);
        if(r<1)continue;
        light.save();light.clip(mask,key==='tiers'?'evenodd':'nonzero');
        pool(light,o.x,o.y,r,r,0,v.settings.color,.47*v.weight*v.settings.level/100);light.restore();
      }
    }
    const boost=(key,p)=>d.solo?0:layers.fixtures.reduce((sum,v)=>sum+(v.settings.targets.includes(key)?this.wave(v,p.x,p.y)*v.weight*v.settings.level/100:0),0);
    const halo=frame.glow/100;
    light.save();light.clip(art.lightMask,'evenodd');
    for(const [i,t] of art.tubes.entries()){
      const strength= d.gain('rim')*d.neon('rim',t.station,.58*boost('rim',t.mid));
      light.strokeStyle=d.tint('rim');light.globalAlpha=saturate(strength*.32*halo);light.lineWidth=7;light.stroke(t.path);
      light.globalAlpha=saturate(strength);light.lineWidth=1.6;light.stroke(t.path);
      if(t.pin){
        const p=t.pin;light.fillStyle=d.tint('walls');light.globalAlpha=saturate(d.gain('walls')*(.32+.54*d.pulse('walls',i,.26,15)+.48*boost('walls',p)));
        light.save();light.translate(p.x,p.y);light.rotate(p.a*Math.PI/180);
        light.beginPath();light.roundRect(-2.88,-.44,5.76,.96,.23);light.fill();light.restore();
      }
    }
    // Both rows of recessed lamps travel from the sill towards the court.
    // The equipment switch raises the output of the active robot lane only.
    const approachGain=d.gain('approach');
    if(approachGain>0){
      light.fillStyle=d.tint('approach');
      for(const lamp of art.approachLights){
        const open=art.openRobotGates.has(lamp.gate);
        light.globalAlpha=saturate(approachGain*(open?1.5:.48)*d.pulse('approach',-lamp.step,1,3));
        light.fill(lamp.lens);
      }
    }
    light.globalAlpha=1;
    this.drawMarkings(light,boost,halo);
    light.restore();
    light.globalAlpha=1;
    for(const [i,head] of art.heads.entries()){
      const f=frame.heads[i], power=d.gain('heads',i);
      const k=d.reduced?0:d.time*.24*f.speed/100;
      const goal=f.aim==='sweep'?{x:(i?1:-1)*g.w*.50*Math.cos(k*.73+i),y:g.h*.44*Math.sin(k+i*2.1)}:this.origin(f);
      const blend=head.aim&&!d.reduced?1-Math.exp(-dt*4.1*f.speed/100):1;
      const transition=d.player.headMoves[i];
      if(transition?.from&&transition.amount<1){
        head.aim={x:transition.from.x+(goal.x-transition.from.x)*transition.amount,y:transition.from.y+(goal.y-transition.from.y)*transition.amount};
      }else head.aim=head.aim?{x:head.aim.x+(goal.x-head.aim.x)*blend,y:head.aim.y+(goal.y-head.aim.y)*blend}:goal;
      const {x,y}=head.aim,a=Math.atan2(y-head.y,x-head.x),radius=4.5*f.width,color=f.color;
      head.el.setAttribute('transform','translate('+head.x+' '+head.y+') rotate('+(a*180/Math.PI-90)+')');
      if(!power)continue;
      light.save();
      projectBeam(light,head,a,radius,color,power,halo);light.restore();
    }
    if(!d.solo)for(const v of layers.rings)this.drawRing(light,v,this.origin(v.settings));
    let capture;
    if(this.goalCue){
      const c=this.goalCue,age=d.time-c.start, distance=age*c.settings.speed*9;
      const o=this.anchor(c.target);
      if(age>=c.travel+.46&&distance>2*Math.hypot(g.w,g.h)+c.settings.width*9+c.settings.count*c.settings.gap*c.settings.speed*9)this.goalCue=null;
      else{
        capture={o,age,distance};
        if(!d.reduced)this.drawRing(light,{settings:c.settings,distance,weight:1},o);
        else if(age<.6)pool(light,o.x,o.y,45,45,0,c.settings.color,(1-age/.6)*.6);
      }
    }
    if(d.time-this.lastCrowd>=.12||this.lastCrowd<0){
      this.lastCrowd=d.time;
      let changed=false;
      for(const f of art.people){
        let pose=(!d.reduced&&Math.sin(d.time*(.88+f.phase*.035)+f.phase)>.84)?'-lean':'';
        if(!d.reduced&&!d.solo)for(const v of layers.crowd){
          const s=v.settings,o=this.origin(s);
          const progress=(v.distance-Math.hypot(o.x-f.x,o.y-f.y))/(s.speed*9*s.hold);
          if(f.phase/9<v.weight*s.level/100&&progress>=0&&progress<1)pose=progress<.18||progress>.78?'-stand':'-cheer';
        }
        if(capture&&!d.reduced){
          const behind=capture.distance-Math.hypot(f.x-capture.o.x,f.y-capture.o.y);
          if(behind>=0&&behind<65)pose=behind<15||behind>47?'-stand':'-cheer';
        }
        if(pose!==f.pose){f.pose=pose;changed=true;}
      }
      if(changed)this.audience.paint(art.seats);
    }
  }
}
