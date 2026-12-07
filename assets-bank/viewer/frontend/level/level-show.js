import {framePreview} from '../scripts/SpriteFrame.js';
import {by,options,shape,editorRoot} from './level-dom.js';
import {newEvent,actions,triggers,robots} from './level-model.js';
import {tick} from './level-simulation.js';

export class ShowEditor {
  constructor(host){
    this.host=host;this.id='hatch';this.picking=false;
    options(by('ev-action'),Object.entries(actions));options(by('ev-trigger'),Object.entries(triggers));
    options(by('ev-robot'),robots.map(id=>[id,id==='epicentre'?'Épicentre':id[0].toUpperCase()+id.slice(1)]));
    const change=(id,fn)=>by(id).onchange=()=>{if(by(id).reportValidity())host.mutate(fn);};
    for(const k of ['duration','wave','players','cap'])change(k,p=>p.level.objective[k]=+by(k).value);
    for(const k of ['site','type'])change('objective-'+k,p=>p.level.objective[k]=by('objective-'+k).value);
    for(const k of ['wave','at','repeat','every','count','interval','formation','behavior','trigger','when','action','target','robot','cargo']){
      const el=by('ev-'+k);change(el.id,p=>{
        this.picking=false;
        const e=p.level.events.find(v=>v.id===this.id);e[k]=el.type==='number'?+el.value:el.value;
        if(k==='trigger')e.when=this.sources(p,e)[0]||'';
        if(k==='action')e.target=this.targets(p,e)[0]||'';
      });
    }
    by('add-event').onclick=()=>host.mutate(p=>{let i=0;while(p.level.events.some(e=>e.id===newEvent(i).id))i++;
      const e=newEvent(i);e.target=Object.keys(p.gates)[0];e.wave=p.level.objective.wave;this.id=e.id;p.level.events.push(e);});
    by('remove-event').onclick=()=>host.mutate(p=>p.level.events=p.level.events.filter(e=>e.id!==this.id));
    by('locate-target').onclick=()=>{const ev=host.plan().level.events.find(e=>e.id===this.id);if(ev)host.focusTarget(ev);};
    by('pick-target').onclick=()=>{
      this.picking=!this.picking;
      const p=host.plan(),e=p.level.events.find(v=>v.id===this.id);
      if(this.picking&&e&&this.targets(p,e).some(id=>id.includes('/')&&p.level.zones[id.split('/')[0]]))host.frameAnnexTargets();
      this.sync();
    };
  }
  pick(id){
    const ev=this.host.plan().level.events.find(e=>e.id===this.id);
    if(!this.picking||!ev||!this.targets(this.host.plan(),ev).includes(id))return;
    this.picking=false;this.host.mutate(p=>{p.level.events.find(e=>e.id===ev.id).target=id;});
  }
  rooms(p){return Object.entries(p.level.zones).flatMap(([g,z])=>z.nodes.map(n=>g+'/'+n.id));}
  items(p,prefix){return Object.keys(p.items).filter(k=>k.startsWith(prefix+'/'));}
  targets(p,e){
    switch(e.action){
      case 'spawn':return [...Object.keys(p.gates),...this.items(p,'pads'),...this.rooms(p),...this.items(p,'sites')];
      case 'open':case 'close':case 'deliver':return this.items(p,'pads');
      case 'unlock':case 'lock':return Object.keys(p.level.zones);
      case 'objective':return this.items(p,'sites');case 'reward':return this.rooms(p);
      case 'light':return ['normal','ambre','alerte'];case 'sound':return ['signal','sirène'];default:return ['manche'];
    }
  }
  sources(p,e){
    if(e.trigger==='opened')return this.items(p,'pads');
    if(e.trigger==='entered')return this.rooms(p);if(e.trigger==='collected')return this.rooms(p).concat(this.items(p,'pads'));
    if(e.trigger==='after'||e.trigger==='cleared')return p.level.events.filter(v=>v.id!==e.id&&v.wave===e.wave&&(e.trigger==='after'||v.action==='spawn')).map(v=>v.id);
    return [];
  }
  sync(){
    const p=this.host.plan(),o=p.level.objective,events=p.level.events;
    for(const k of ['duration','wave','players','cap'])by(k).value=o[k];
    by('objective-type').value=o.type;options(by('objective-site'),this.items(p,'sites').map(id=>[id,this.host.label(id)]),o.site);
    const e=events.find(v=>v.id===this.id)||events[0];this.id=e?.id;
    const tracks=by('tracks');tracks.replaceChildren();
    const eventName=id=>{const i=events.findIndex(ev=>ev.id===id);return i<0?id:'Événement '+(i+1);};
    const sourceName=(ev,id)=>['after','cleared'].includes(ev.trigger)?eventName(id):this.host.label(id);
    for(const ev of [...events].sort((a,b)=>a.wave-b.wave||(a.trigger==='time'?a.at:Infinity)-(b.trigger==='time'?b.at:Infinity))){
      const button=document.createElement('button');button.type='button';button.setAttribute('aria-pressed',ev===e);
      const timing=ev.trigger==='time'?ev.at+' s':triggers[ev.trigger]+' · '+sourceName(ev,ev.when)+(ev.at?' + '+ev.at+' s':'');
      const name=document.createElement('strong'),when=document.createElement('span');
      name.textContent=eventName(ev.id)+' · '+actions[ev.action];when.textContent='Manche '+ev.wave+' · '+timing+' · '+this.host.label(ev.target);
      button.append(name,when);button.onclick=()=>{this.id=ev.id;this.picking=false;this.sync();};tracks.append(button);
    }
    if(!by('tab-show').hidden)by('map-context').textContent='Manche '+o.wave+(e?' / '+eventName(e.id):'');
    by('remove-event').disabled=!e;by('event-form').hidden=!e;if(!e)return;
    for(const option of by('ev-trigger').options)option.disabled=option.value!=='time'&&!this.sources(p,{...e,trigger:option.value}).length;
    for(const option of by('ev-action').options)option.disabled=!this.targets(p,{...e,action:option.value}).length;
    for(const k of ['wave','at','repeat','every','count','interval','formation','behavior','trigger','action','robot'])by('ev-'+k).value=e[k];
    by('event-heading').textContent=eventName(e.id);
    by('time-label').textContent=e.trigger==='time'?'Temps de manche (s)':'Délai après déclenchement (s)';
    by('ev-every').closest('label').hidden=e.repeat<=1;
    by('locate-target').hidden=!this.host.positionOf(e.target);
    by('pick-target').hidden=['light','sound','buzzer'].includes(e.action);
    by('pick-target').setAttribute('aria-pressed',String(this.picking));
    by('pick-target').textContent=this.picking?'Annuler le choix sur la carte':'Choisir sur la carte';
    const select=(id,list,val,label)=>{const pairs=list.map(k=>[k,label(k)]);if(val&&!list.includes(val))pairs.unshift([val,label(val)+' · à vérifier']);options(by(id),pairs,val);};
    select('ev-when',this.sources(p,e),e.when,id=>sourceName(e,id));select('ev-target',this.targets(p,e),e.target,this.host.label);
    this.host.showTarget?.(e);
    by('cargo-label').hidden=e.action!=='deliver';by('ev-cargo').value=e.cargo||'pickup';
    by('when-label').hidden=e.trigger==='time';by('spawn-fields').hidden=e.action!=='spawn';
  }
}

export class TrialPlayer {
  constructor(host,zones){
    this.host=host;this.zones=zones;this.sprites=new Map();this.keys=new Set();this.once={};this.paused=true;this.frame=0;
    by('play').onclick=()=>this.start();by('restart').onclick=()=>this.start(this.visitGate);by('stop-trial').onclick=()=>this.stop();
    by('pause').onclick=()=>this.pause(!this.paused);
    by('step').onclick=()=>{this.pause(true);for(let i=0;i<30;i++)this.advance();this.draw();};
    by('seek').oninput=()=>{this.pause(true);const at=Math.round(+by('seek').value/tick);
      this.sim=this.host.simulation();if(this.visitGate)this.sim.visit(this.visitGate);this.cursor=0;while(this.cursor<at&&!this.sim.result){this.sim.step(this.tape[this.cursor++]||{});}this.draw();};
    for(const b of editorRoot.querySelectorAll('[data-dir],#fire')){
      const k=b.dataset.dir||'fire';b.onpointerdown=e=>{b.setPointerCapture(e.pointerId);this.keys.add(k);};
      b.onlostpointercapture=()=>this.keys.delete(k);
    }
    by('switch-player').onclick=()=>this.once.switch=true;
    by('vehicle').onclick=()=>this.once.vehicle=true;by('interact').onclick=()=>this.once.take=true;
    const mapping={ArrowLeft:'left',ArrowRight:'right',ArrowUp:'up',ArrowDown:'down',q:'left',a:'left',d:'right',z:'up',w:'up',s:'down',' ':'fire',e:'take',v:'vehicle',Tab:'switch'};
    for(const type of ['keydown','keyup'])editorRoot.addEventListener(type,e=>{
      if(!this.sim||e.target.closest?.('input,select,textarea')||e.ctrlKey||e.altKey||e.metaKey)return;
      const k=mapping[e.key.length===1?e.key.toLowerCase():e.key];if(!k)return;e.preventDefault();
      if(['take','vehicle','switch'].includes(k)){if(type==='keydown'&&!e.repeat)this.once[k]=true;}
      else if(type==='keydown')this.keys.add(k);else this.keys.delete(k);
    });
    window.addEventListener('blur',()=>{this.keys.clear();this.once={};if(this.sim)this.pause(true);});
    window.pauseLevelTrial=()=>{if(this.sim)this.pause(true);};
  }
  start(gate){
    this.visitGate=gate||null;try{this.sim=this.host.simulation();if(gate)this.sim.visit(gate);}catch(e){this.host.notice(e.message);return;}
    if(window.AudioContext){try{this.audio??=new AudioContext();this.audio.resume().catch(()=>{});}catch{}}
    this.keys.clear();this.once={};this.tape=[];this.cursor=0;this.zoneKey=null;this.logKey=null;this.doors=this.sim.scene.exploration.map(g=>({g,leaves:[...by('trace-drawing').querySelectorAll('#annex-door-'+g.id+' [data-shutter]')].map(node=>({node,original:node.getAttribute('transform')}))}));this.lastSound=0;
    by('switch-player').hidden=this.sim.crew.length<2;by('transport').hidden=false;by('event-log').hidden=false;by('map').focus();this.host.trialView(true);if(gate)this.host.frameRoom(gate,'entry');this.pause(false);this.draw();
  }
  stop(){if(!this.sim)return;this.pause(true);for(const d of this.doors||[])for(const {node,original} of d.leaves){if(original===null)node.removeAttribute('transform');else node.setAttribute('transform',original);}this.sim=null;this.keys.clear();by('transport').hidden=true;by('event-log').hidden=true;
    by('trial-layer').replaceChildren();by('trace-drawing').style.filter='';this.host.trialView(false);this.zones.draw();}
  pause(value){
    this.paused=value;cancelAnimationFrame(this.frame);by('pause').textContent=value?'Reprendre':'Pause';if(value)return;
    let last=performance.now(),acc=0;
    const loop=now=>{if(!this.sim||this.paused)return;acc+=Math.min(.2,(now-last)/1000);last=now;
      while(acc>=tick){this.advance();acc-=tick;}this.draw();
      if(this.sim.result)this.pause(true);else this.frame=requestAnimationFrame(loop);};this.frame=requestAnimationFrame(loop);
  }
  sprite(kind){
    if(this.sprites.has(kind))return this.sprites.get(kind);
    const service=editorRoot.levelServices;if(!service)return;
    const id=kind==='nettoyeur'?'props/ils-nettoyeur-standard-body-90-1':'characters/ils-'+kind+(['rapide','lourd','barricade'].includes(kind)?'-clips':kind==='projecteur'?'-brique-locomotion':'-brique-128-1');
    const config=service.catalog.entries.find(e=>e.id===id)?.configurations?.[0],frame=config?.frames?.[0];
    if(!frame)return;this.sprites.set(kind,null);framePreview(service.api,frame,{trim:true}).then(url=>{this.sprites.set(kind,url);if(this.sim&&this.paused)this.draw();}).catch(()=>this.sprites.delete(kind));
  }
  advance(){
    if(!this.sim||this.sim.result)return;
    const input={x:+this.keys.has('right')-this.keys.has('left'),y:+this.keys.has('down')-this.keys.has('up'),fire:this.keys.has('fire'),...this.once};this.once={};
    if(input.take)input.item=by('loot-choice').value;
    const manual=Object.values(input).some(Boolean);
    if(manual&&this.cursor<this.tape.length)this.tape.length=this.cursor;
    const actual=this.tape[this.cursor]||input;if(this.cursor===this.tape.length)this.tape.push(actual);
    this.sim.step(actual);this.cursor++;
  }
  draw(){
    const s=this.sim,layer=by('trial-layer');layer.replaceChildren();this.host.follow(s.actor);
    const nearby=s.scene.exploration.filter(g=>this.zones.near(g,s)).map(g=>g.id);const key=[...nearby,'/',...s.open,...s.rewards,'/',...s.loot].join('|');if(key!==this.zoneKey){this.zones.draw(s);this.zoneKey=key;}
    const dot=(a,r,fill,stroke='#182e35')=>shape(layer,'circle',{cx:a.x,cy:a.y,r,fill,stroke,'stroke-width':2});
    for(const {g,leaves} of this.doors){const open=s.open.has(g.id);for(const {node} of leaves)node.setAttribute('transform','translate('+(open?node.dataset.shutter*(g.clear/2-1):0)+' 0)');
      if(nearby.includes(g.id))shape(layer,'use',{href:'#annex-door-'+g.id});}
    const site=s.locations.get(s.site);dot(site,14,'none','#aaf7dc');
    for(const [id,h] of s.hatches){const pt=s.locations.get(id);dot(pt,17,h.state==='open'?'#19282a':'#d99849','#f1c778');}
    for(const [id,type] of s.equipment){const pt=s.locations.get(id);
      shape(layer,'rect',{x:pt.x-(type==='cover'?12:5),y:pt.y-5,width:type==='cover'?24:10,height:10,rx:2,fill:type==='cover'?'#787775':'#f1bc72',stroke:'#273a3b','stroke-width':2,transform:'rotate('+pt.a+' '+pt.x+' '+pt.y+')'});}
    const actorArt=(id,a)=>shape(layer,'use',{href:'#'+id,transform:'translate('+a.x+' '+a.y+') rotate('+a.a+')'});
    actorArt('van-closed',s.van);
    for(const b of s.enemies){const url=this.sprite(b.kind);
      if(url){const w=['lourd','epicentre','porteur'].includes(b.kind)?23:17;shape(layer,'image',{href:url,x:b.x-w/2,y:b.y-w/2,width:w,height:w,transform:'rotate('+b.a+' '+b.x+' '+b.y+')'});continue;}
      dot(b,6,b.kind==='projecteur'?'#e4be64':'#d66e55');shape(layer,'text',{x:b.x,y:b.y+2,'text-anchor':'middle',style:'font-size:5px;fill:white;stroke:none'},b.kind.slice(0,2).toUpperCase());}
    for(const [i,a] of s.crew.entries()){if(i===s.pilot&&s.driving)continue;dot(a,i===s.pilot?7:5,'none',i===s.pilot?'#9cf8df':'#8ba9bf');actorArt('soldier-rifle-walk-01',a);}
    by('trace-drawing').style.filter=s.light==='alerte'?'sepia(.4) saturate(1.7)':s.light==='ambre'?'sepia(.6)':'';
    if(s.sound>this.lastSound&&this.audio){const osc=this.audio.createOscillator(),gain=this.audio.createGain(),now=this.audio.currentTime;
      osc.type='sine';osc.frequency.setValueAtTime(660,now);gain.gain.setValueAtTime(.07,now);gain.gain.exponentialRampToValueAtTime(.001,now+.22);
      osc.connect(gain);gain.connect(this.audio.destination);osc.start();osc.stop(now+.23);}this.lastSound=s.sound;
    const cache=s.nearbyCache(),pick=by('loot-choice');if(pick.dataset.crate!==(cache?.key||'')){pick.dataset.crate=cache?.key||'';options(pick,cache?.items||[],cache?.items[0]);}pick.hidden=!cache||s.driving;
    by('interact').title=cache?.guarded&&s.bosses.get(cache.gate)?.hp?'Le gardien protège cette caisse.':'Prendre l’équipement (E)';
    this.zones.paint(s);
    by('clock').value=s.time.toFixed(1)+' s';by('seek').max=this.tape.length*tick;by('seek').value=s.time;
    by('trial-state').textContent=(s.result?s.result+' · ':'')+'J'+(s.pilot+1)+' · '+s.actor.health+' PV · '+s.enemies.length+' robots · '+s.loot.size+' butins'+(s.stock.length?' · '+s.stock.at(-1):'');
    const log=s.log.map(v=>v.t+v.text).join('|');if(this.logKey!==log){by('event-log').replaceChildren(...s.log.slice(-12).reverse().map(v=>{const el=document.createElement('li');el.textContent=v.t.toFixed(1)+' s · '+v.text;return el;}));this.logKey=log;}
  }
}
