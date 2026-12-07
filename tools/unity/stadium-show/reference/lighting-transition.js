import {blendNeonModes} from './neon-wave.js';
// All times are seconds on the shared show clock. The desk owns the target mix;
// this player owns what the audience can currently see.
export function timing(enter=.8,exit=.7){return {enter,exit,tracks:{}};}
export function windowFor(plan,key,edge){
  if(plan[edge]===0)return {delay:0,fade:0};
  const override=plan.tracks[key]?.[edge];
  return {delay:override?.delay??0,fade:override?.fade??plan[edge]};
}
export function trackIds(mix){
  return [...Object.keys(mix.channels),'head0','head1',...Object.keys(mix.fx).map(k=>'fx.'+k),'glow'];
}
export function values(mix,key){
  if(key==='glow')return mix.glow;
  if(key.startsWith('fx.'))return mix.fx[key.slice(3)];
  if(key==='head0'||key==='head1')return mix.heads[Number(key.at(-1))];
  return mix.channels[key];
}
const lerp=(a,b,t)=>a+(b-a)*t;
const linear=Array.from({length:256},(_,i)=>{const v=i/255;return v<=.04045?v/12.92:((v+.055)/1.055)**2.4;});
function colour(a,b,t){
  if(a===b||t===0)return a;if(t===1)return b;
  let hex='#';
  for(const i of [1,3,5]){
    const v=lerp(linear[parseInt(a.slice(i,i+2),16)],linear[parseInt(b.slice(i,i+2),16)],t);
    hex+=Math.round(255*(v<=.0031308?v*12.92:1.055*v**(1/2.4)-.055)).toString(16).padStart(2,'0');
  }
  return hex;
}
function blend(a,b,t){
  if(t===0)return a;if(t===1)return b;
  const state={...a};
  for(const key of Object.keys(b)){
    if(key==='color')state.color=colour(a.color,b.color,t);
    else if(typeof b[key]==='number')state[key]=lerp(a[key],b[key],t);
  }
  return state;
}
function amount(elapsed,{delay,fade}){
  if(elapsed<delay)return 0;if(fade===0||elapsed>=delay+fade)return 1;
  const t=(elapsed-delay)/fade;return t*t*(3-2*t);
}
function advanceVoice(voice,dt){
  const f=voice.settings;voice.age+=dt;voice.distance+=dt*f.speed*9;
  if(f.loop&&f.pattern!=='pulse'&&voice.age>=f.period){voice.age%=f.period;voice.distance=voice.age*f.speed*9;}
}
function sameMotion(a,b){
  return Object.keys(b).every(k=>['color','level','on'].includes(k)||JSON.stringify(a[k])===JSON.stringify(b[k]));
}
function voice(settings){return {settings:{...settings},weight:1,age:0,distance:0};}

export class LightingTransition{
  constructor(mix){
    this.target=mix;const {channels,heads,direction,glow}=mix;
    this.frame=structuredClone({channels,heads,direction,glow});this.layers={};this.active=null;
    this.serial=0;this.headMoves=[null,null];
    for(const [key,f] of Object.entries(mix.fx))this.layers[key]=f.on?[voice(f)]:[];
  }
  start(mix,plan,edge,headPositions){
    const from=structuredClone(this.frame),windows={},paths={};
    for(const key of trackIds(mix))windows[key]=windowFor(plan,key,edge);
    for(const [key,f] of Object.entries(mix.fx)){
      const old=this.layers[key].filter(v=>v.weight>0);
      const match=f.on&&old.find(v=>sameMotion(v.settings,f));
      const pathsForKey=old.map(v=>({v,from:{...v.settings},to:v===match?f:v.settings,a:v.weight,b:v===match?1:0}));
      if(f.on&&!match){
        const v=voice(f);v.weight=0;pathsForKey.push({v,from:f,to:f,a:0,b:1});
      }
      paths[key]=pathsForKey;this.layers[key]=pathsForKey.map(p=>p.v);
    }
    const length=Math.max(...Object.values(windows).map(w=>w.delay+w.fade));
    this.target=mix;this.serial++;
    this.active={from,windows,paths,elapsed:0,length,manual:new Set()};
    this.headMoves=headPositions.map(p=>({from:p?{x:p.x,y:p.y}:null,amount:0,serial:this.serial}));
    this.advance(0);return length;
  }
  manual(key){
    this.active?.manual.add(key);const data=values(this.target,key);
    if(key.startsWith('fx.')){
      const id=key.slice(3),current=this.layers[id].findLast(v=>v.weight>0);
      if(!data.on)this.layers[id]=[];
      else{const v=current||voice(data);v.settings={...data};v.weight=1;this.layers[id]=[v];}
    }else if(key.startsWith('head')){
      const i=Number(key.at(-1));this.frame.heads[i]={...data};this.headMoves[i]=null;
    }else if(key==='glow')this.frame.glow=data;
    else{this.frame.channels[key]={...data};if(key==='zones')this.frame.direction=this.target.direction;}
  }
  restart(key){for(const v of this.layers[key]){v.age=0;v.distance=0;}}
  advance(dt){
    const run=this.active;
    if(!run){for(const voices of Object.values(this.layers))for(const v of voices)advanceVoice(v,dt);return;}
    run.elapsed+=dt;
    for(const [key,window] of Object.entries(run.windows)){
      const t=amount(run.elapsed,window);
      if(key.startsWith('fx.')){
        const id=key.slice(3);
        if(run.manual.has(key)){for(const v of this.layers[id])advanceVoice(v,dt);continue;}
        for(const p of run.paths[id]){
          p.v.weight=lerp(p.a,p.b,t);
          p.v.settings=blend(p.from,p.to,t);
          const activeDt=p.a===0?Math.min(dt,Math.max(0,run.elapsed-window.delay)):dt;
          if(p.v.weight>0)advanceVoice(p.v,activeDt);
        }
        if(t===1)this.layers[id]=run.paths[id].filter(p=>p.b>0).map(p=>p.v);
        continue;
      }
      if(run.manual.has(key))continue;
      const a=values(run.from,key),b=values(this.target,key);
      if(key==='glow')this.frame.glow=lerp(a,b,t);
      else if(key.startsWith('head')){
        const i=Number(key.at(-1)),h={...blend(a,b,t)};
        h.level=lerp(a.on?a.level:0,b.on?b.level:0,t);h.on=t===1?b.on:h.level>0;
        h.aim=b.aim;h.x=b.x;h.y=b.y;this.frame.heads[i]=h;this.headMoves[i].amount=t;
      }else{
        const channel=blend(a,b,t);
        if((key==='rim'||key==='zones')&&t>0&&t<1){
          channel.modes=blendNeonModes(a,b,t);
        }else if(t>0&&t<1&&(a.weights||a.pattern!==b.pattern)){
          channel.weights={};
          for(const kind of ['travel','pulse','steady']){
            const before=a.weights?.[kind]??Number(a.pattern===kind);
            channel.weights[kind]=lerp(before,Number(b.pattern===kind),t);
          }
        }
        this.frame.channels[key]=channel;
        if(key==='zones')this.frame.direction=lerp(run.from.direction,this.target.direction,t);
      }
    }
    if(run.elapsed>=run.length)this.active=null;
  }
}
