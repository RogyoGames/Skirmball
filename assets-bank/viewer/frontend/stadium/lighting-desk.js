import {NeonClock,neonPower} from './neon-wave.js';
import {LightingTransition,trackIds,values} from './lighting-transition.js';
import {courtMix,LightingTransport} from './lighting-transport.js';
import {broadcastMix,effects,families} from './lighting-mix.js';
import {EffectPanel} from './lighting-effects.js';
import {MixLibrary} from './lighting-library.js';

const scoreComet={pattern:'travel',shape:'comet',crests:1,base:0,depth:100,span:21,softness:100};

function bindSurfaceLighting(desk){
  const rows=[];
  for(const [surface,name,effect] of [['floor','Terrain','floor'],['stands','Gradins','tiers']]){
    const group=document.createElement('fieldset'),legend=document.createElement('legend');
    legend.textContent=name;group.append(legend);desk.el('surfaceLighting').append(group);
    for(const animated of [false,true]){
      const current=()=>animated?desk.mix.fx[effect]:desk.channels[surface];
      const id=surface+(animated?'Wash':'Ambient'),title=animated?'Bain animé':'Fond';
      const row=document.createElement('div'),label=document.createElement('label');
      row.className='surfaceRow';group.append(row);
      const colour=document.createElement('input'),level=document.createElement('input'),value=document.createElement('output');
      colour.type='color';colour.id=id+'Color';level.type='range';level.min='0';level.max='100';level.id=id+'Level';
      colour.title='Couleur · '+title+' · '+name;level.title='Intensité · '+title+' · '+name;
      colour.setAttribute('aria-label',colour.title);level.setAttribute('aria-label',level.title);
      value.htmlFor=level.id;
      let on;
      if(animated){
        on=document.createElement('input');on.type='checkbox';on.id=id+'On';on.setAttribute('aria-label',title+' · '+name);
        on.onchange=()=>desk.edit(()=>{current().on=on.checked;desk.restart(effect);});
        label.htmlFor=on.id;label.append(on);
      }else label.htmlFor=colour.id;
      label.append(title);row.append(label,colour,level,value);
      colour.oninput=()=>desk.edit(()=>{current().color=colour.value;});
      level.oninput=()=>desk.edit(()=>{current().level=Number(level.value);});
      rows.push(()=>{
        const state=current();
        colour.value=state.color;level.value=state.level;value.value=state.level+' %';
        if(on){on.checked=state.on;row.dataset.off=String(!state.on);}
      });
    }
  }
  return ()=>{for(const sync of rows)sync();};
}

export class LightingDesk{
  constructor(root,changed,score,headPositions,rimLength){
    this.changed=changed;this.reduced=matchMedia('(prefers-reduced-motion: reduce)').matches;
    this.el=id=>root.getElementById(id);this.family='heads';this.head=0;this.solo='';
    this.profile='match';this.mix=courtMix('match');this.time=0;this.revision=0;this.live=null;
    this.score=score;this.headPositions=headPositions;this.stageTime=0;this.cycles={walls:0,ground:0,approach:0};
    this.rimLength=rimLength;this.neonClocks={rim:new NeonClock(this.mix.channels.rim.travelDirection),zones:new NeonClock(this.mix.direction)};
    this.player=new LightingTransition(this.mix);this.edge='enter';this.lastLook=null;
    const el=this.el;
    for(const key of ['heads','floor','stands','rim','walls','zones'])el('family').add(new Option(key==='zones'?'Marquages sportifs':families[key],key));
    el('profile').onchange=e=>this.recall(e.target.value);
    el('restoreProfile').onclick=()=>this.recall(this.profile);
    el('family').onchange=e=>{this.family=e.target.value;this.sync();};
    el('headSelect').onchange=e=>{this.head=Number(e.target.value);this.sync();};
    for(const key of ['level','color','speed','depth']){
      el(key).oninput=e=>this.edit(()=>{this.channel[key]=key==='color'?e.target.value:Number(e.target.value);});
    }
    el('pattern').onchange=e=>this.edit(()=>{this.channel.pattern=e.target.value;});
    el('ringDirection').onchange=e=>this.edit(()=>{
      if(this.family==='rim')this.channel.travelDirection=Number(e.target.value);
      else this.mix.direction=Number(e.target.value);
    });
    this.neonFields=['shape','base','crests','span','softness','period','duty'].map(key=>{
      const input=el('neon'+key[0].toUpperCase()+key.slice(1));
      input.addEventListener(key==='shape'?'change':'input',()=>this.edit(()=>{
        this.channel[key]=key==='shape'?input.value:Number(input.value);
      }));
      return {key,input,label:input.labels[0],value:el(input.id+'Val')};
    });
    el('isolate').onclick=()=>{this.solo=this.solo===this.family?'':this.family;this.change();};
    for(const [id,key] of [['width','width'],['tracking','aim'],['headSpeed','speed'],['aimX','x'],['aimY','y']]){
      el(id).addEventListener(key==='aim'?'change':'input',e=>this.edit(()=>{
        this.mix.heads[this.head][key]=key==='aim'?e.target.value:Number(e.target.value);
      }));
    }
    [0,1].forEach(i=>el('spot'+i).onclick=()=>this.edit(()=>{const h=this.mix.heads[i];h.on=!h.on;}));
    el('glow').oninput=e=>this.edit(()=>{this.mix.glow=Number(e.target.value);});
    for(const b of el('effects').querySelectorAll('button'))b.onclick=()=>this.play(b.dataset.cue);
    el('keepMix').onclick=()=>{this.live=null;this.change();};
    el('returnMix').onclick=()=>this.returnToBase();
    const chooseEditor=circuits=>{
      el('circuitEditor').hidden=!circuits;el('showSettings').hidden=circuits;
      el('editCircuits').setAttribute('aria-pressed',String(circuits));el('editEffects').setAttribute('aria-pressed',String(!circuits));
      if(matchMedia('(max-width:740px)').matches)el('editCircuits').parentElement.scrollIntoView({block:'start'});
    };
    el('editCircuits').onclick=()=>chooseEditor(true);el('editEffects').onclick=()=>chooseEditor(false);
    for(const id of ['transitions','surfaceLighting','circuitEditor','showSettings','mixLibrary','editCircuits','editEffects']){
      el(id).addEventListener('focusin',()=>this.holdLive());
    }
    this.syncSurfaceLighting=bindSurfaceLighting(this);
    this.transport=new LightingTransport(this,score);this.effectPanel=new EffectPanel(this);this.library=new MixLibrary(this);this.change();
  }
  get channels(){return this.mix.channels;}
  get channel(){return this.family==='heads'?this.mix.heads[this.head]:this.channels[this.family];}
  holdLive(refresh=true){
    if(this.transport.rehearsal)this.transport.rehearsal=null;
    let changed=false;
    if(this.transport.demo){
      const base=this.transport.demo.base;this.transport.cancel();this.live={id:null,label:'Reprise manuelle',base,held:true,holdAt:this.time};changed=true;
    }
    if(this.live&&!this.live.held){this.live.held=true;changed=true;}
    if(changed&&refresh)this.change();
  }
  edit(edit){
    this.holdLive(false);const before=structuredClone(this.mix);edit();
    for(const key of trackIds(this.mix)){
      if(JSON.stringify(values(before,key))!==JSON.stringify(values(this.mix,key))||key==='zones'&&before.direction!==this.mix.direction)this.player.manual(key);
    }
    this.change();
  }
  restart(key){this.player.restart(key);}
  go(target,plan,edge){
    this.lastLook=this.mix;this.mix=target;this.edge=edge;
    return this.player.start(target,plan,edge,this.headPositions());
  }
  recall(id){
    const custom=this.library?.entries.get(id),target=custom?structuredClone(custom.mix):courtMix(id);
    this.transport.cancel();this.profile=id;this.solo='';this.live=null;
    this.go(target,target.transition,'enter');this.el('mixName').value=custom?.name||'';this.change();
  }
  play(id){
    if(this.live?.id===id){this.returnToBase();return;}
    const base=this.transport.demo?.base||this.live?.base||this.mix;this.transport.cancel();
    const custom=this.library.entries.get(id),target=custom?structuredClone(custom.mix):broadcastMix(id,base,this.score);
    const length=this.go(target,target.transition,'enter');
    const label=custom?.name||({danger:'Danger',explosive:'Explosif',victory:'Victoire'})[id];
    this.live={id,label,base,holdAt:this.time+length,held:false};this.change();
  }
  returnToBase(){
    if(!this.live)return;
    const base=this.live.base;this.live=null;this.go(base,this.mix.transition,'exit');this.change();
  }
  tick(time){
    const dt=Math.max(0,time-this.stageTime);this.stageTime=time;if(dt>0)this.transport.advance(dt);
  }
  advance(dt){
    this.time+=dt;this.player.advance(dt);
    const frame=this.player.frame,zones=frame.channels.zones;
    for(const key of Object.keys(this.cycles))this.cycles[key]+=dt*frame.channels[key].speed/100;
    if(!this.reduced){
      const rim=frame.channels.rim;
      this.neonClocks.rim.advance(dt,210/this.rimLength*rim.speed/100,rim.travelDirection,rim.period);
      this.neonClocks.zones.advance(dt,zones.speed/400,frame.direction,zones.period);
    }
  }
  change(){this.revision++;this.sync();this.changed?.();}
  gain(key,index=0){
    if(this.solo&&this.solo!==key)return 0;
    if(key==='heads'){const h=this.player.frame.heads[index];return h.on?h.level/100:0;}
    return this.player.frame.channels[key].level/100;
  }
  tint(key,second=false){return key==='heads'?this.player.frame.heads[Number(second)].color:this.player.frame.channels[key].color;}
  neon(key,station,accent=0){
    return neonPower(this.player.frame.channels[key],this.neonClocks[key],station,this.reduced,accent);
  }
  scoreCrest(station,clock){
    return Math.abs(station-clock.turn)>.22?0:neonPower(scoreComet,clock,station);
  }
  pattern(key,travel,pulse,steady){
    const c=this.player.frame.channels[key];
    if(c.weights)return c.weights.travel*travel+c.weights.pulse*pulse+c.weights.steady*steady;
    return c.pattern==='travel'?travel:c.pattern==='pulse'?pulse:steady;
  }
  pulse(key,index,rate=1,period=12){
    if(this.reduced)return .72;
    const depth=this.player.frame.channels[key].depth/100,phase=this.cycles[key]*rate;
    const crest=x=>1-depth+depth*(.5+.5*Math.cos(x*Math.PI*2))**3;
    return this.pattern(key,crest(phase+index/period),crest(phase),.72);
  }
  sync(){
    const el=this.el,c=this.channel,h=this.mix.heads[this.head],isHead=this.family==='heads';
    el('profile').value=this.profile;el('family').value=this.family;el('headSelect').value=this.head;
    el('headSelectLabel').hidden=!isHead;el('headControls').hidden=!isHead;
    el('color').value=c.color;el('level').value=c.level;el('levelVal').value=c.level+' %';
    el('width').value=h.width;el('widthVal').value=h.width+' m';el('tracking').value=h.aim;
    el('headSpeed').value=h.speed;el('headSpeedVal').value=h.speed+' %';el('aimPoint').hidden=h.aim!=='point';
    for(const [id,key] of [['aimX','x'],['aimY','y']]){el(id).value=h[key];el(id+'Val').value=h[key]+' %';}
    for(let i=0;i<2;i++){
      const on=this.mix.heads[i].on;el('spot'+i).setAttribute('aria-pressed',String(on));
      el('spot'+i).textContent=(i?'Est':'Ouest')+(on?' allumé':' coupé');
    }
    const wave=['rim','ground','approach','zones','walls'].includes(this.family);
    el('waveControls').hidden=!wave;
    if(wave){
      for(const key of ['speed','depth','pattern'])el(key).value=c[key];
      for(const key of ['speed','depth']){el(key+'Val').value=c[key]+' %';el(key).disabled=c.pattern==='steady';}
      const neon=this.family==='zones'||this.family==='rim',travel=c.pattern==='travel',blink=c.pattern==='blink',fixed=c.pattern==='steady';
      el('neonControls').hidden=!neon;el('pattern').querySelector('[value=blink]').hidden=!neon;
      el('speed').min=neon?0:20;el('speed').value=c.speed;
      el('speed').hidden=el('speed').labels[0].hidden=neon&&!travel;
      el('depth').hidden=el('depth').labels[0].hidden=neon&&fixed;
      el('ringDirectionLabel').hidden=!neon||!travel;
      el('ringDirection').value=this.family==='rim'?c.travelDirection:this.mix.direction;
      el('pattern').options[0].textContent=this.family==='zones'?'Course entre les repères':this.family==='rim'?'Course sur le mur':'Propagation';
      if(neon){
        const low=c.level*c.base/100,high=low+(c.level-low)*c.depth/100;
        const percent=n=>n.toLocaleString('fr-FR',{maximumFractionDigits:2})+' %';
        el('neonRange').textContent=fixed?'Niveau fixe '+percent(c.level):'Creux '+percent(low)+' · Pic '+percent(high);
        if(travel)el('speedVal').value=!c.speed?'Arrêt':this.family==='zones'?(400/c.speed).toLocaleString('fr-FR',{maximumFractionDigits:1})+' s / tour':(21*c.speed/90).toLocaleString('fr-FR',{maximumFractionDigits:1})+' m/s';
        for(const {key,input,label,value} of this.neonFields){
          const visible=!fixed&&(key==='base'||key==='period'&&!travel||key==='duty'&&blink||key==='crests'&&travel||!blink&&['shape','span','softness'].includes(key));
          input.hidden=label.hidden=!visible;
          if(!visible)continue;
          input.value=c[key];
          if(value){
            value.value=c[key].toLocaleString('fr-FR')+(key==='crests'?'':key==='period'?' s':' %');
            if(key==='duty')value.value+=' · '+(c.period*c.duty/100).toLocaleString('fr-FR',{maximumFractionDigits:2})+' s';
          }
        }
      }
    }
    el('glow').value=this.mix.glow;el('glowVal').value=this.mix.glow+' %';el('duration').value=this.mix.duration;
    el('isolate').setAttribute('aria-pressed',String(this.solo===this.family));
    el('soloState').textContent=this.solo?'Circuit isolé · '+families[this.solo]:'';
    for(const b of el('effects').querySelectorAll('button'))b.setAttribute('aria-pressed',String(b.dataset.cue===(this.transport.demo?this.score.demo[this.transport.demo.index].look:this.live?.id)));
    el('liveTransport').hidden=!this.live;
    const named=this.live&&this.library.entries.get(this.live.id);
    this.transport.sync();
    el('playCustom').setAttribute('aria-pressed',String(Boolean(named)&&el('customCue').value===this.live.id));
    el('updateMix').hidden=!this.library.entries.has(this.profile);
    this.syncSurfaceLighting();this.effectPanel.sync();
  }
}
