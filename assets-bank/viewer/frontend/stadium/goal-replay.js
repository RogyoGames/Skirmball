import {shape} from '../level/level-dom.js';
import {createGoalNet} from './goal-net-model.js';
import {prepareNetPulse} from './goal-net-energy.js';
import {goalPainter} from './goal-net-paint.js';

const rehearsals=[['centre',65],['haut',90],['oblique',84],['bas',90]];

class GoalSurface {
  constructor(parent,goal,net,painter){
    this.sign=Math.sign(goal.x);this.painter=painter;this.half=net.half;
    this.layer=shape(parent,'g',{transform:'translate('+goal.x+' '+goal.y+') scale('+this.sign+' 1)',
      'pointer-events':'none','aria-hidden':'true','data-goal-net':goal.team});
    this.window=shape(this.layer,'foreignObject',{});
    this.canvas=document.createElement('canvas');this.canvas.className='goal-net-canvas';
    this.window.append(this.canvas);this.ctx=this.canvas.getContext('2d');
  }
  size(scale,playing){
    const height=playing?170:2*this.half+10;
    this.bounds={x:playing?-132:-4,y:-height/2,w:playing?176:37,h:height};
    const {x,y,w,h}=this.bounds;
    for(const [key,value] of Object.entries({x,y,width:w,height:h}))this.window.setAttribute(key,value);
    this.scale=scale;
    this.canvas.width=Math.ceil(w*scale);this.canvas.height=Math.ceil(h*scale);
  }
  draw(shot,time=0){
    const {ctx:c,scale:k,bounds:{x,y,w,h}}=this;
    c.setTransform(k,0,0,k,-x*k,-y*k);c.clearRect(x,y,w,h);
    c.lineJoin=c.lineCap='round';
    if(shot)this.painter.paint(c,shot,time,k,this.sign);
    else this.painter.rest(c,k);
  }
}

export class StadiumGoalReplay {
  constructor(svg,onDelivery){
    this.svg=svg;this.onDelivery=onDelivery;this.surfaces={};
    this.enabled=true;this.reset();
  }
  reset(){
    this.stop();this.ordinal={a:0,b:0};
  }
  configure(opening){
    if(opening===this.opening)return;
    cancelAnimationFrame(this.frame);this.frame=0;
    if(this.playing)this.playing.last=null;
    this.worker?.terminate();this.worker=null;
    this.opening=opening;this.net=createGoalNet(opening);this.painter=goalPainter(this.net);
    this.clips=new Map();
    this.prepare(this.playing?.index??0);
  }
  prepare(index){
    const [mode,power]=rehearsals[index];
    if(this.clips.has(mode))return;
    this.clips.set(mode,null);
    if(!this.worker&&!this.useLocalSolver){
      try{
        this.worker=new Worker(new URL('./goal-shot-worker.js',import.meta.url),{type:'module'});
        this.worker.onmessage=({data:{mode,shot}})=>this.keepShot(mode,shot);
        this.worker.onerror=()=>{
          this.worker.terminate();this.worker=null;this.useLocalSolver=true;
          if(this.playing?.key)this.solveLocally(this.playing.key,75);
          for(const [name,strength] of rehearsals)if(this.clips.get(name)===null)this.solveLocally(name,strength);
        };
      }catch{this.useLocalSolver=true;}
    }
    if(this.worker)this.worker.postMessage({opening:this.opening,mode,power});
    else this.solveLocally(mode,power);
  }
  solveLocally(mode,power){
    const net=this.net;
    setTimeout(()=>{if(net===this.net)this.keepShot(mode,net.simulate(mode,power,mode==='match'?this.liveArrival:null));},0);
  }
  keepShot(mode,shot){
    const {samples}=shot,hz=this.net.hz;
    shot.at=t=>samples[Math.max(0,Math.min(samples.length-1,Math.round(t*hz)))];
    shot.pulse=prepareNetPulse(this.net,shot);
    this.clips.set(mode,shot);this.schedule();
  }
  mount(parent,goal){
    this.surfaces[goal.team]=new GoalSurface(parent,goal,this.net,this.painter);
  }
  resize(){
    const matrix=this.svg.getScreenCTM();
    if(!matrix||!matrix.a)return;
    const scale=Math.max(.5,Math.min(14,Math.abs(matrix.a)*(window.devicePixelRatio||1)));
    for(const [side,surface] of Object.entries(this.surfaces)){
      const active=this.playing?.side===side;
      surface.size(scale,active);
      this.paint(side);
    }
  }
  paint(side){
    const surface=this.surfaces[side],active=this.playing?.side===side?this.playing:null;
    const shot=active&&this.clips.get((active.key??rehearsals[active.index][0]));
    if(surface.bounds)surface.draw(shot,active?.time);
    let phase='repos';
    if(shot){
      const f=shot.at(active.time);
      phase=f.collected?'évacué':f.hatch>0?'trappe':active.time>=shot.events.contact?'contact':'tir';
    }
    surface.layer.dataset.phase=phase;
  }
  play(side,onScore){
    this.stop();
    if(matchMedia('(prefers-reduced-motion: reduce)').matches){onScore();this.onDelivery(side);return;}
    const index=this.ordinal[side]++%rehearsals.length;
    this.playing={side,index,onScore,time:0,last:null};
    this.prepare(index);this.resize();this.schedule();
  }
  playArrival(side,arrival){
    this.stop();
    if(matchMedia('(prefers-reduced-motion: reduce)').matches){this.onDelivery(side);return;}
    const key='match';this.clips.delete(key);
    this.playing={key,side,time:0,last:null};
    const message={opening:this.opening,mode:key,power:75,arrival};
    this.liveArrival=arrival;
    if(this.worker)this.worker.postMessage(message);
    else this.solveLocally(key,75);
    this.resize();this.schedule();
  }
  setVisible(enabled){
    this.enabled=enabled;
    cancelAnimationFrame(this.frame);this.frame=0;
    if(this.playing)this.playing.last=null;
    this.schedule();
  }
  schedule(){
    const active=this.playing;
    if(!this.enabled||!active||this.frame)return;
    const shot=this.clips.get((active.key??rehearsals[active.index][0]));
    if(!shot)return;
    this.frame=requestAnimationFrame(now=>{
      this.frame=0;
      if(active.last!==null)active.time+=(now-active.last)/1000;
      active.last=now;
      if(active.time>=shot.events.line&&active.onScore){
        active.onScore();active.onScore=null;
      }
      this.paint(active.side);
      if(shot.at(active.time).collected||active.time>=shot.duration)this.finish();
      else this.schedule();
    });
  }
  stop(){
    cancelAnimationFrame(this.frame);this.frame=0;
    const active=this.playing;this.playing=null;
    if(active)this.resize();
  }
  finish(){
    const {side,onScore}=this.playing;
    this.stop();onScore?.();this.onDelivery(side);
  }
  dispose(){
    this.stop();this.worker?.terminate();this.net=null;
  }
}
