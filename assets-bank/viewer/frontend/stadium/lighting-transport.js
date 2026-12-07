import {baseMix,broadcastMix,effects,families} from './lighting-mix.js';
import {trackIds} from './lighting-transition.js';

export function courtMix(profile){
  const mix=baseMix(profile);
  if(profile==='match')Object.assign(mix.channels.zones,{color:'#cce9d5',level:52,pattern:'steady'});
  return mix;
}

export class LightingTransport{
  constructor(desk,score){
    this.d=desk;this.score=score;this.demo=null;this.rehearsal=null;this.rate=1;this.finished=false;
    const el=desk.el;
    for(const id of trackIds(desk.mix)){
      if(!['head0','head1','floor','stands','rim','walls','zones','glow'].includes(id)&&!id.startsWith('fx.'))continue;
      const label=({zones:'Marquages sportifs',head0:'Projecteur ouest',head1:'Projecteur est',glow:'Halo général'})[id]||families[id]||effects[id.slice(3)];
      el('timingTrack').add(new Option(label,id));
    }
    el('timingTrack').value='walls';el('timingTrack').onchange=el('timingEdge').onchange=()=>this.sync();
    for(const [id,key] of [['fadeIn','enter'],['fadeOut','exit'],['duration','duration']]){
      el(id).onchange=e=>{
        const n=e.target.valueAsNumber;
        if(Number.isFinite(n)&&n>=0){
          desk.holdLive();
          if(key==='duration'){desk.mix.duration=n;if(desk.live){desk.live.held=false;desk.live.holdAt=Math.max(desk.time,desk.live.holdAt);}}
          else desk.mix.transition[key]=n;
        }
        desk.change();
      };
    }
    for(const [id,key] of [['trackDelay','delay'],['trackFade','fade']]){
      el(id).onchange=e=>{
        const text=e.target.value,n=e.target.valueAsNumber;
        if(text===''||Number.isFinite(n)&&n>=0){
          desk.holdLive();
          const tracks=desk.mix.transition.tracks,k=el('timingTrack').value,edge=el('timingEdge').value;
          const overrides=tracks[k]??={},window=overrides[edge]??={};
          if(text==='')delete window[key];else window[key]=n;
        }
        desk.change();
      };
    }
    el('inheritTiming').onclick=()=>{
      desk.holdLive();const overrides=desk.mix.transition.tracks[el('timingTrack').value];
      if(overrides)delete overrides[el('timingEdge').value];desk.change();
    };
    el('testTransition').onclick=()=>this.testEntry();
    el('demoPlay').onclick=()=>this.startDemo();el('demoStop').onclick=()=>this.stopDemo();
    el('demoRate').onchange=e=>{this.rate=Number(e.target.value);this.status();};
  }
  sync(){
    const d=this.d,el=d.el,plan=d.mix.transition,edge=el('timingEdge').value;
    const w=plan.tracks[el('timingTrack').value]?.[edge];
    el('fadeIn').value=plan.enter;el('duration').value=d.mix.duration;el('fadeOut').value=plan.exit;
    el('trackDelay').value=w?.delay??'';el('trackFade').value=w?.fade??'';
    el('trackFade').placeholder=String(plan[edge]);el('inheritTiming').disabled=!w;
    this.status();
  }
  status(){
    const d=this.d,el=d.el,session=this.demo;
    el('demoHud').hidden=!session;el('demoStop').hidden=!session;
    const profileLabel=session||d.live?'Profil de retour':'Profil d’ambiance';
    if(el('profileLabel').textContent!==profileLabel)el('profileLabel').textContent=profileLabel;
    const title=session?'Rejouer':this.finished?'Rejouer la démo':'Voir la démo';
    if(el('demoPlay').textContent!==title)el('demoPlay').textContent=title;
    if(session){
      const seconds=session.time.toFixed(1).replace('.',',');
      const step=this.score.demo[session.index];
      const moment=step.label==='Pression sur la balise'?'Pression devant la cage':step.label;
      const look=({match:'Soir de match',night:'Nocturne',explosive:'Explosif',danger:'Danger',victory:'Victoire'})[step.look]||'Retour';
      if(el('demoMoment').textContent!==moment)el('demoMoment').textContent=moment;
      const text=look+' · '+seconds+' s · × '+String(this.rate).replace('.',',');
      if(el('demoTime').textContent!==text)el('demoTime').textContent=text;
    }
    const label=d.live?.label;
    const state=d.player.active?(d.edge==='exit'?'Sortie':'Entrée'):label?'Maintien':'';
    const status=[label,state,label&&state==='Maintien'&&(d.live.held||!d.mix.duration)?'manuel':''].filter(Boolean).join(' · ');
    if(el('holdState').textContent!==status)el('holdState').textContent=status;
  }
  cancel(){this.demo=null;this.rehearsal=null;}
  testEntry(){
    const d=this.d,target=d.mix,base=d.live?.base||d.lastLook||courtMix('match');
    this.cancel();d.live=null;
    const exit=d.go(base,target.transition,'exit');
    this.rehearsal={target,base,remaining:exit};d.change();
  }
  startDemo(){
    const d=this.d,base=this.demo?.base||d.live?.base||d.mix;
    this.cancel();d.live=null;this.finished=false;
    this.demo={base,time:0,index:0,end:Infinity};
    this.stepDemo();d.change();
  }
  stepDemo(){
    const d=this.d,s=this.demo,step=this.score.demo[s.index];
    if(step.look==='return'){s.end=s.time+d.go(s.base,d.mix.transition,'exit');}
    else{
      const look=this.score.presets[step.look]?broadcastMix(step.look,courtMix('match'),this.score):courtMix(step.look);
      if(step.enter!==undefined)look.transition.enter=step.enter;
      d.go(look,look.transition,'enter');
    }
    d.change();
  }
  stopDemo(){
    if(!this.demo)return;
    const d=this.d,{base}=this.demo;this.cancel();d.go(base,d.mix.transition,'exit');d.change();
  }
  advance(realDt){
    const d=this.d;
    if(this.demo){
      const s=this.demo;let left=realDt*this.rate;
      while(this.demo){
        const next=this.score.demo[s.index+1]?.at??s.end;
        const dt=Math.min(left,Math.max(0,next-s.time));d.advance(dt);s.time+=dt;left-=dt;
        if(s.time+1e-8<next)break;
        if(s.index+1===this.score.demo.length){this.demo=null;this.finished=true;d.change();break;}
        s.index++;this.stepDemo();
      }
    }else if(this.rehearsal){
      const r=this.rehearsal,dt=Math.min(realDt,r.remaining);d.advance(dt);r.remaining-=dt;
      if(r.remaining<=0){this.rehearsal=null;d.live={id:null,label:'Essai',base:r.base,held:true,holdAt:Infinity};
        d.go(r.target,r.target.transition,'enter');d.advance(realDt-dt);d.change();}
    }else{
      const live=d.live,remaining=live&&!live.held&&d.mix.duration>0?Math.max(0,live.holdAt+d.mix.duration-d.time):Infinity;
      const dt=Math.min(remaining,realDt);d.advance(dt);
      if(realDt>=remaining){d.returnToBase();d.advance(realDt-dt);}
    }
    this.status();
  }
}
