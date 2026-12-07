import {contains,portalPoint} from './arena-geometry.js';
import {keyFor,worldPoint} from './level-model.js';
import {targetLabel} from './trace-plan.js';

export const tick=1/30;
const hypot=(a,b)=>Math.hypot(a.x-b.x,a.y-b.y);
const limit=(n,min,max)=>Math.max(min,Math.min(max,n));
export class Simulation {
  constructor(plan,scene,parts){
    this.label=id=>targetLabel(plan,scene,id);
    this.caches=[];this.stock=[];this.bosses=new Map();
    this.level=plan.level;this.scene=scene;this.parts=parts;this.events=this.level.events.filter(e=>e.wave===this.level.objective.wave);
    this.time=0;this.result='';this.log=[];this.signals=new Map();this.hatches=new Map();this.open=new Set();
    this.deliveries=[];this.equipment=new Map();this.done=new Map();this.jobs=[];this.enemies=[];this.serial=0;this.rewards=new Set();this.loot=new Set();this.light='normal';this.link=0;this.sound=0;this.cooldown=0;
    this.locations=new Map();for(const [id,p] of Object.entries(plan.items))this.locations.set(id,{x:p[0],y:p[1],a:p[2]});
    for(const g of scene.doors.concat(scene.exploration))this.locations.set(g.id,{...portalPoint(g,0,15),a:g.a});
    for(const g of scene.exploration){
      if(!this.level.zones[g.id].locked)this.open.add(g.id);
      for(const n of this.level.zones[g.id].nodes){const [x,y]=worldPoint(g,n.x,n.y);this.locations.set(keyFor(g.id,n.id),{x,y,a:g.a});}
    }
    this.site=this.level.objective.site;const start=scene.exploration.find(g=>g.id==='nord-est')||scene.exploration[0];
    this.crew=Array.from({length:this.level.objective.players},(_,i)=>({...portalPoint(start,(i-1)*10,32+i*4),a:0,health:100}));this.pilot=0;
    this.van={...portalPoint(start,0,46),a:start.a};this.driving=false;
    this.solids=scene.fixed.map(o=>o.outline);
    for(const g of scene.exploration){const route=this.level.zones[g.id].interior;if(!route)continue;
      for(const c of route.crates){const [x,y]=worldPoint(g,...c.at);this.caches.push({...c,x,y,gate:g.id,key:keyFor(g.id,c.id),site:keyFor(g.id,c.room)});}
      if(route.boss){const [x,y]=worldPoint(g,...route.boss);this.bosses.set(g.id,{x,y,hp:7,phase:'idle',age:0,hits:new Set()});}
      for(const [kind,x,y] of route.furniture){const pts=kind==='cabinet'?[[-1.42,-.9],[1.42,-.9],[1.42,.73],[-1.42,.73]]:Array.from({length:14},(_,i)=>[1.12*Math.cos(i*Math.PI/7),1.12*Math.sin(i*Math.PI/7)]);
        this.solids.push(pts.map(([u,v])=>worldPoint(g,x+u,y+v)));}
    }
    this.note('Début de la manche '+this.level.objective.wave);
  }
  visit(id){
    const g=this.scene.exploration.find(v=>v.id===id);if(!g)return;this.visitGate=id;this.open.add(id);
    this.events=[];this.crew.forEach((a,i)=>Object.assign(a,portalPoint(g,(i%2)*7,14+i*4),{a:g.a}));Object.assign(this.van,portalPoint(g,20,45),{a:g.a});
    this.note('Essai du parcours · '+g.name);
  }
  cacheAvailable(c){return this.rewards.has(c.site)||!this.events.some(e=>e.action==='reward'&&e.target===c.site);}
  nearbyCache(){return this.caches.find(c=>this.cacheAvailable(c)&&this.open.has(c.gate)&&!this.loot.has(c.key)&&hypot(c,this.actor)<19&&this.clearLine(this.actor,c));}
  get actor(){return this.crew[this.pilot];}
  note(text){this.log.push({t:this.time,text});if(this.log.length>180)this.log.shift();}
  signal(kind,id){const key=kind+'/'+id;if(!this.signals.has(key))this.signals.set(key,this.time);}
  floor(x,y,vehicle=false){
    if(contains(x,y,this.scene.boundary))return true;
    return this.parts.some(p=>{
      if(p.kind==='landmark'||!this.open.has(p.gate)||!contains(x,y,p.points)||p.holes?.some(r=>contains(x,y,r)))return false;
      if(vehicle&&p.kind==='interior'&&p.routeKind!=='service'){const g=p.gateFrame,a=g.a*Math.PI/180,depth=(-(x-g.x)*Math.sin(a)+(y-g.y)*Math.cos(a))/9;if(depth< -10.6)return false;}
      return !vehicle||p.width>=3.3;
    });
  }
  coverAt(x,y){
    for(const [id,type] of this.equipment){
      if(type!=='cover')continue;
      const pos=this.locations.get(id),angle=pos.a*Math.PI/180,dx=x-pos.x,dy=y-pos.y;
      if(Math.abs(dx*Math.cos(angle)+dy*Math.sin(angle))<12&&Math.abs(-dx*Math.sin(angle)+dy*Math.cos(angle))<5)return true;
    }
    return false;
  }
  free(x,y,r){
    for(const [a,b] of [[0,0],[r,0],[-r,0],[0,r],[0,-r]]){
      if(this.coverAt(x+a,y+b))return false;
      if(!this.floor(x+a,y+b,r>5)||this.solids.some(poly=>contains(x+a,y+b,poly)))return false;
    }
    return true;
  }
  walk(actor,dx,dy,speed,dt,r){
    const len=Math.hypot(dx,dy);if(!len)return;
    const k=dt*speed/Math.max(1,len),x=actor.x+dx*k,y=actor.y+dy*k;
    if(this.free(x,y,r)){actor.x=x;actor.y=y;}
    else if(this.free(x,actor.y,r))actor.x=x;else if(this.free(actor.x,y,r))actor.y=y;
    actor.a=Math.atan2(dx,-dy)*180/Math.PI;
  }
  born(e,i){
    const src=this.locations.get(e.target),a=(src.a||0)*Math.PI/180,unit=e.formation==='line'?10:e.formation==='fan'?7:2;
    const spread=(i%3-1)*unit,depth=e.formation==='fan'?Math.abs(spread):0;
    const bot={id:++this.serial,group:e.id,kind:e.robot,behavior:e.behavior,x:src.x+spread*Math.cos(a)-depth*Math.sin(a),y:src.y+spread*Math.sin(a)+depth*Math.cos(a),a:0,hp:['lourd','barricade','epicentre'].includes(e.robot)?5:2,contact:0};
    if(!this.free(bot.x,bot.y,2)){bot.x=src.x;bot.y=src.y;}
    this.enemies.push(bot);
  }
  clearLine(from,to){
    const steps=Math.max(2,Math.ceil(hypot(from,to)/5));
    for(let i=1;i<steps;i++){const t=i/steps,x=from.x+(to.x-from.x)*t,y=from.y+(to.y-from.y)*t;
      if(!this.floor(x,y)||this.coverAt(x,y)||this.solids.some(p=>contains(x,y,p)))return false;}
    return true;
  }
  shoot(){
    if(this.cooldown>0)return;
    const actor=this.actor;let near=null;
    for(const b of this.enemies){const distance=hypot(actor,b);if(distance>165||near&&hypot(actor,near)<distance)continue;
      if(this.clearLine(actor,b))near=b;}
    const boss=[...this.bosses.entries()].find(([id,b])=>this.open.has(id)&&b.hp>0&&hypot(actor,b)<61&&this.clearLine(actor,b));
    if(boss&&(!near||hypot(actor,boss[1])<hypot(actor,near))){boss[1].hp--;this.cooldown=.32;if(!boss[1].hp){boss[1].phase='down';this.note('Gardien neutralisé');}return;}
    this.cooldown=.22;
    if(near){near.hp--;if(near.hp<=0){this.enemies=this.enemies.filter(b=>b!==near);this.note('Éliminé · '+near.kind);}}
  }
  runEvent(e){
    switch(e.action){
      case 'spawn':this.jobs.push({event:e,left:e.count*this.crew.length,next:this.time,i:0});break;
      case 'open':this.hatches.set(e.target,{state:'warning',since:this.time});this.signals.delete('opened/'+e.target);break;
      case 'deliver':this.deliveries.push({pad:e.target,cargo:e.cargo||'pickup'});break;
      case 'close':this.hatches.delete(e.target);this.signals.delete('opened/'+e.target);break;
      case 'unlock':this.open.add(e.target);break;
      case 'lock':this.open.delete(e.target);break;
      case 'reward':this.rewards.add(e.target);break;
      case 'objective':this.site=e.target;this.link=0;break;
      case 'light':this.light=e.target;break;
      case 'sound':this.sound++;break;
      case 'buzzer':this.buzzer=true;break;
    }
    this.note(({spawn:'Arrivée '+e.robot,open:'Préavis de trappe',close:'Trappe fermée',deliver:'Livraison demandée',unlock:'Porte ouverte',lock:'Porte fermée',reward:'Butin disponible',objective:'Récepteur actif',light:'Lumière',sound:'Signal',buzzer:'Buzzer'})[e.action]+' · '+this.label(e.target));
    this.signal('after',e.id);
  }
  step(input={}){
    if(this.result)return;
    this.time+=tick;this.cooldown-=tick;
    if(input.switch&&this.crew.length>1&&!this.driving)this.pilot=(this.pilot+1)%this.crew.length;
    const actor=this.actor;
    if(input.vehicle){if(this.driving){this.driving=false;}else if(hypot(actor,this.van)<38){this.driving=true;}}
    this.walk(actor,input.x||0,input.y||0,this.driving?59:37,tick,this.driving?9:2.6);
    if(this.driving)Object.assign(this.van,{x:actor.x,y:actor.y,a:actor.a});
    if(input.fire)this.shoot();
    for(const p of this.parts){
      if(['link','interior','threshold'].includes(p.kind)||!this.open.has(p.gate)||!contains(actor.x,actor.y,p.points))continue;
      const key=keyFor(p.gate,p.id);this.signal('entered',key);
      if(input.take&&p.kind!=='landmark'&&this.rewards.has(key)&&!this.loot.has(key)){this.loot.add(key);this.signal('collected',key);this.note('Butin récupéré · '+this.label(key));}
    }
    const cache=this.nearbyCache();if(input.take&&cache&&!this.driving&&(!cache.guarded||!this.bosses.get(cache.gate)?.hp)){
      const item=cache.items.includes(input.item)?input.item:cache.items[0];this.stock.push(item);this.loot.add(cache.key);this.signal('collected',cache.site);this.note('Équipement récupéré · '+item);
    }
    for(const [id,b] of this.bosses){if(!this.open.has(id)||!b.hp)continue;const near=hypot(b,actor)<65&&this.clearLine(actor,b);b.age+=tick;
      if(b.phase==='idle'&&near&&b.age>.7){b.phase='warning';b.age=0;b.hits.clear();}
      else if(b.phase==='warning'&&b.age>=1.15){b.phase='impact';b.age=0;}
      else if(b.phase==='impact'){this.crew.forEach((a,i)=>{if(!b.hits.has(i)&&hypot(a,b)<=40.5*Math.min(1,b.age/.32)+3.5){b.hits.add(i);a.health=Math.max(0,a.health-9);const d=hypot(a,b)||1,x=a.x+(a.x-b.x)*8/d,y=a.y+(a.y-b.y)*8/d;if(this.free(x,y,2.6)){a.x=x;a.y=y;}}});if(b.age>.48){b.phase='recovery';b.age=0;}}
      else if(b.phase==='recovery'&&b.age>1.05){b.phase='idle';b.age=0;}
    }
    for(const [id,h] of this.hatches){
      const o=this.locations.get(id),occupied=this.crew.concat([this.van]).some(a=>hypot(a,o)<24);
      if(h.state==='warning'&&this.time-h.since>=1&&!occupied){h.state='opening';h.since=this.time;}
      if(h.state==='opening'&&occupied){h.state='warning';h.since=this.time;}
      if(h.state==='opening'&&this.time-h.since>=1.2){h.state='open';this.signal('opened',id);this.note('Trappe ouverte · '+this.label(id));}
    }
    this.deliveries=this.deliveries.filter(({pad,cargo})=>{
      const at=this.locations.get(pad);if(this.hatches.get(pad)?.state!=='open'||this.crew.some(c=>hypot(c,at)<16)||this.driving&&cargo==='pickup')return true;
      if(cargo==='pickup'){Object.assign(this.van,at);}
      else{this.equipment.set(pad,cargo);if(cargo==='supply')this.loot.delete(pad);}
      this.note('Livraison · '+({pickup:'Pickup',supply:'Ravitaillement',cover:'Barrière'})[cargo]+' · '+this.label(pad));return false;
    });
    if(input.take)for(const [pad,type] of this.equipment)if(type==='supply'&&hypot(actor,this.locations.get(pad))<18){this.equipment.delete(pad);this.loot.add(pad);this.signal('collected',pad);actor.health=Math.min(100,actor.health+30);this.note('Caisse récupérée · '+this.label(pad));}
    for(const e of this.events){
      const n=this.done.get(e.id)||0;if(n>=e.repeat)continue;
      const base=e.trigger==='time'?0:this.signals.get(e.trigger+'/'+e.when);
      if(base===undefined||this.time+1e-8<base+e.at+n*e.every)continue;
      this.done.set(e.id,n+1);this.runEvent(e);
    }
    for(const j of this.jobs){
      if(j.left&&this.time>=j.next&&this.enemies.length<this.level.objective.cap){
        if(j.event.target.startsWith('pads/')&&this.hatches.get(j.event.target)?.state!=='open')continue;
        this.born(j.event,j.i++);j.left--;j.next=this.time+j.event.interval;
      }
    }
    const site=this.locations.get(this.site);let connected=false;
    for(const b of this.enemies){
      const goal=b.behavior==='crew'?actor:site;
      let dx=goal.x-b.x,dy=goal.y-b.y;
      if(b.behavior==='patrol'){dx=Math.sin(this.time*.45+b.id);dy=Math.cos(this.time*.45+b.id);}
      if(hypot(b,goal)>12||b.behavior==='patrol')this.walk(b,dx,dy,b.kind==='rapide'?22:13,tick,2);
      if(b.kind==='projecteur'&&hypot(b,site)<81)connected=true;
      if(hypot(b,actor)<11){b.contact+=tick;if(b.contact>=1){actor.health=Math.max(0,actor.health-6);b.contact=0;}}
    }
    this.link=connected?this.link+tick:0;
    for(const e of this.events.filter(e=>e.action==='spawn')){
      if(this.done.get(e.id)===e.repeat&&!this.jobs.some(j=>j.event.id===e.id&&j.left)&&!this.enemies.some(b=>b.group===e.id))this.signal('cleared',e.id);
    }
    const obj=this.level.objective,groups=this.events.filter(e=>e.action==='spawn');
    if(this.visitGate){const caches=this.caches.filter(c=>c.gate===this.visitGate);if(caches.length&&caches.every(c=>this.loot.has(c.key))&&contains(actor.x,actor.y,this.scene.boundary))this.result='Parcours terminé';return;}
    if(this.link>=2||this.crew.every(a=>a.health<=0))this.result='Défaite';
    else if(obj.type==='clear'&&groups.length&&groups.every(e=>this.signals.has('cleared/'+e.id))||obj.type==='collect'&&this.loot.size)this.result='Victoire';
    else if(this.buzzer||this.time>=obj.duration)this.result=obj.type==='defend'?'Victoire':'Objectif incomplet';
    if(this.result)this.note(this.result);
  }
}
