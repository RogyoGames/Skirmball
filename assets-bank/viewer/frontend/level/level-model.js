import {generateRoute} from './numbered-annex.js';
import {contains,portalPoint,roomPoint} from './arena-geometry.js';
import {random} from './stadium-layout.js';
import {areaOf,crossSegments,outlineIsSimple,snap} from './trace-path.js';

export const robots=['rapide','lourd','barricade','projecteur','artillerie','porteur','frappeur','epicentre','support','diffuseur','nettoyeur'];
export const themes={metal:['Métal','#455d62'],glass:['Serre','#467762'],snow:['Neige','#839ead'],sand:['Désert','#a28659'],western:['Western','#88684f']};
export const kinds={room:'Salle',junction:'Jonction',boss:'Boss',reward:'Réserve'};
export const actions={spawn:'Faire entrer des robots',open:'Ouvrir une trappe',close:'Fermer une trappe',deliver:'Monter un équipement sur une trappe',unlock:'Ouvrir une porte custom',lock:'Fermer une porte custom',objective:'Activer le récepteur',reward:'Rendre le butin disponible',light:'Changer la lumière',sound:'Signal sonore',buzzer:'Fin de manche'};
export const triggers={time:'Temps de la manche',after:'Après un événement',cleared:'Groupe éliminé',opened:'Trappe entièrement ouverte',entered:'Entrée dans une salle',collected:'Butin récupéré'};
export const defaults={width:84,height:48,workWidth:160,workHeight:130,points:12,seed:2048,rows:5,attendance:100};
export const keyFor=(gate,id)=>gate+'/'+id;
export const roomLabel=n=>n.label||(n.id==='entry'?'Sas':kinds[n.kind]+' '+n.id.replace(/^r(?=\d)/,''));
const rect=(x,y,w,h)=>[[x-w/2,y-h/2],[x+w/2,y-h/2],[x+w/2,y+h/2],[x-w/2,y+h/2]];
export function newEvent(i=0){
  return {id:'e'+(i+1),trigger:'time',when:'',at:10,action:'spawn',target:'A',robot:'rapide',count:3,interval:1,formation:'file',behavior:'receiver',wave:1,repeat:1,every:5};
}
export function generateZone(seed,count=5){
  seed=(seed-1)%999999+1;
  const rand=random(seed),palette=Object.keys(themes),nodes=[{id:'entry',x:0,y:-4,w:5.2,h:6.5,kind:'junction',theme:'metal'}],links=[];
  for(let i=0;i<count;i++){
    const col=i%3,row=Math.floor(i/3),x=[0,-14,14][col]+(rand()-.5)*3,y=-17-row*16-(col?4:0)-rand()*3;
    nodes.push({id:'r'+(i+1),x:snap(x),y:snap(y),w:snap(6+rand()*6.5),h:snap(5+rand()*5.5),kind:i===count-1?'boss':i===1?'reward':'room',theme:i%3===0?'metal':palette[1+Math.floor(rand()*4)]});
    const from=i===0?'entry':col===0?'r'+(i-2):'r'+(row*3+1);
    links.push({a:from,b:'r'+(i+1),width:i===0?4.8:i%3===0?6:2.1,bend:i>1&&i%3===2?snap((rand()-.5)*5):0,theme:i%2?'metal':nodes.at(-1).theme});
    if(i>2&&col&&rand()>.42)links.push({a:'r'+(i-2),b:'r'+(i+1),width:2.3,theme:'metal'});
  }
  return {nodes,links,recipe:{seed,count},pinned:false,locked:false};
}
export const routeNames={maze:'Labyrinthe des décors',fork:'Fourche du boss',service:'Réserve technique',numbered:'Labyrinthe numéroté',free:'Construction libre'};
export const referenceZones={nord:'service','sud-ouest':'fork','nord-est':'maze'};
export function routeZone(kind,routes,seed=10234){
  const route=kind==='numbered'?generateRoute(seed):structuredClone(routes[kind]);
  route.kind=kind;route.islands??=[];route.furniture??=[];
  const nodes=[{id:'entry',x:0,y:-4,w:5.2,h:6.5,kind:'junction',theme:'metal',anchor:true,label:'Sas'}],links=[];
  const points=route.signs.slice(1),firstCrate=route.crates[0];
  const nearest=(pt,arr,xy)=>arr.reduce((best,n)=>{const a=xy(n),b=xy(best);return Math.hypot(a[0]-pt[0],a[1]-pt[1])<Math.hypot(b[0]-pt[0],b[1]-pt[1])?n:best;},arr[0]);
  const reward=nearest(firstCrate.at,points,v=>v);let next=1;
  for(const [x,y,label] of points){
    let id;if(label===reward[2])id='r2';else {if(next===2)next++;id='r'+next++;}
    const theme=({Serre:'glass',Saloon:'western',Halle:'snow'})[label]||'metal';
    nodes.push({id,x,y,w:5,h:5,kind:label==='Boss'?'boss':label===reward[2]?'reward':'room',theme,anchor:true,label});
    links.push({a:'entry',b:id,width:2.5,theme:'metal',guide:true});
  }
  for(const crate of route.crates)crate.room=nearest(crate.at,nodes,n=>[n.x,n.y]).id;
  return {nodes,links,interior:route,recipe:{seed,count:Math.max(1,nodes.length-1)},locked:false,pinned:false};
}
export function initialLevel(template,routes){
  const events=[{...newEvent(),id:'hatch',action:'open',target:'pads/deck',at:3},
    {...newEvent(),id:'escort',trigger:'opened',when:'pads/deck',at:0,target:'pads/deck',count:2},
    {...newEvent(),id:'door',trigger:'cleared',when:'escort',at:0,action:'unlock',target:'nord-est'},
    {...newEvent(),id:'signal',trigger:'entered',when:'nord-est/r2',at:0,action:'reward',target:'nord-est/r2'},
    {...newEvent(),id:'horn',action:'buzzer',at:90}];
  const zones=Object.fromEntries(template.exploration.map((g,i)=>[g.id,routes?routeZone(referenceZones[g.id]||'service',routes):generateZone(79+i,4)]));
  zones['nord-est'].locked=true;
  return {settings:{...defaults},zones,events,objective:{type:'defend',site:'sites/centre',duration:90,wave:1,players:1,cap:30},lockEquipment:false};
}
export function fieldNodes(settings,attempt=0){
  const {points,width,height,seed}=settings,r=random(seed+attempt*9907),phase=r()*2*Math.PI,lobes=2+Math.floor(r()*4);
  const pts=Array.from({length:points},(_,i)=>{const a=(i+(r()-.5)*.32)/points*2*Math.PI,rad=.96+.14*Math.cos(lobes*a+phase)+(r()-.5)*.18;return [Math.cos(a)*rad,Math.sin(a)*rad];});
  const axes=[0,1].map(k=>{const values=pts.map(p=>p[k]);return [Math.min(...values),Math.max(...values)];});
  return pts.map(p=>p.map((v,k)=>snap([395,245][k]+((v-axes[k][0])/(axes[k][1]-axes[k][0])-.5)*[width,height][k]*9)));
}
export function newLevelPlan(reference){
  const plan=structuredClone(reference),zone=generateZone(defaults.seed,1);
  zone.nodes.length=1;zone.links=[];
  plan.nodes=[[35,30],[770,30],[770,460],[35,460]];
  plan.gates={A:.16,nord:.59};plan.portals={};
  plan.items=Object.fromEntries(Object.entries(plan.items).filter(([id])=>
    id.startsWith('sites/')||['slow','pads/deck','pads/iris','fixed/lip'].includes(id)));
  plan.level.zones={nord:zone};plan.level.events=[];
  plan.level.settings={...defaults,width:82,height:48,points:4};
  return plan;
}
export function worldPoint(g,x,y){const p=portalPoint(g,x*9,y*9);return [p.x,p.y];}
export function localPoint(g,p){const q=roomPoint(g,{x:p[0],y:p[1]});return [snap(q.x/9),snap(q.y/9)];}
function strip(a,b,w,bend=0){
  const vx=b.x-a.x,vy=b.y-a.y,len=Math.hypot(vx,vy)||1,nx=-vy/len,ny=vx/len;
  const left=[],right=[],steps=bend?12:1;
  for(let i=0;i<=steps;i++){
    const t=i/steps,offset=4*t*(1-t)*bend,dx=vx+4*(1-2*t)*bend*nx,dy=vy+4*(1-2*t)*bend*ny,d=Math.hypot(dx,dy)||1;
    const x=a.x+t*vx+nx*offset,y=a.y+t*vy+ny*offset;
    left.push([x-dy/d*w/2,y+dx/d*w/2]);right.push([x+dy/d*w/2,y-dx/d*w/2]);
  }
  return left.concat(right.reverse());
}
export function zoneParts(g,z){
  const by=new Map(z.nodes.map(n=>[n.id,n])),parts=[];
  const add=(pts,kind,theme,id,width)=>parts.push({points:pts.map(p=>worldPoint(g,...p)),kind,theme,id,width,gate:g.id});
  add(rect(0,-.8,Math.min(4.5,g.clear/9),3.7),'threshold','metal','entry',4.5);
  if(z.interior){
    const base=z.interior,holes=base.islands.map(r=>r.map(p=>worldPoint(g,...p)));
    add(base.outline,'interior','metal','interior',6);Object.assign(parts.at(-1),{holes,gateFrame:g,routeKind:base.kind});
  }
  for(const [i,l] of z.links.entries()){
    if(l.guide)continue;
    if(by.has(l.a)&&by.has(l.b))add(strip(by.get(l.a),by.get(l.b),l.width,l.bend),'link',l.theme,String(i),l.width);
  }
  for(const n of z.nodes)add(n.outline?n.outline.map(([x,y])=>[x+n.x,y+n.y]):rect(n.x,n.y,n.w,n.h),n.anchor?'landmark':n.kind,n.theme,n.id,Math.min(n.w,n.h));
  return parts;
}
const finite=(x,lo,hi)=>Number.isFinite(x)&&x>=lo&&x<=hi;
export function validateData(p){
  const l=p.level,s=l?.settings;
  if(!s||!l.zones||!Array.isArray(l.events)||!l.objective)throw Error('Document de niveau incomplet.');
  for(const [k,min,max] of [['width',35,220],['height',26,180],['workWidth',50,500],['workHeight',45,500],['points',3,64],['rows',2,7],['attendance',0,100],['seed',1,999999]])
    if(!finite(s[k],min,max)||(['points','rows','seed'].includes(k)&&!Number.isInteger(s[k])))throw Error('Paramètre de terrain invalide : '+k);
  if(!finite(p.smoothing??50,0,100))throw Error('Lissage invalide.');
  if(!finite(l.objective.duration,1,3600)||!finite(l.objective.cap,1,150)||!finite(l.objective.players,1,4)||!finite(l.objective.wave,1,99)||!['defend','clear','collect'].includes(l.objective.type))throw Error('Objectif invalide.');
  for(const z of Object.values(l.zones)){
    if(z.recipe&&(!Number.isInteger(z.recipe.seed)||!finite(z.recipe.seed,1,999999)||!Number.isInteger(z.recipe.count)||!finite(z.recipe.count,1,18)))throw Error('Paramètres de génération de zone invalides.');
    if(z.interior){
      const r=z.interior,ring=v=>Array.isArray(v)&&v.length>=3&&v.length<=1200&&v.every(q=>Array.isArray(q)&&q.length===2&&q.every(n=>finite(n,-220,220)));
      if(!['service','fork','maze','numbered'].includes(r.kind)||!ring(r.outline)||!Array.isArray(r.islands)||r.islands.some(v=>!ring(v))||!Array.isArray(r.furniture)||!Array.isArray(r.crates)||!Array.isArray(r.mapBox)||r.mapBox.length!==4)throw Error('Parcours de référence incomplet.');
      if(r.kind==='numbered'&&(!r.number||!Array.isArray(r.passages)||!Array.isArray(r.rooms)||r.rooms.some(n=>!['glass','saloon','ice'].includes(n.id))))throw Error('Labyrinthe numéroté incomplet.');
      if(r.crates.some(c=>!c.id||!Array.isArray(c.at)||c.at.length!==2||!Array.isArray(c.items)||!c.items.length)||r.furniture.some(v=>!Array.isArray(v)||v.length!==3||!['cabinet','spool'].includes(v[0])))throw Error('Équipement de parcours invalide.');
    }
    if(!Array.isArray(z.nodes)||!Array.isArray(z.links)||z.nodes.length>80||z.links.length>160)throw Error('Taille de zone invalide.');
    const ids=new Set();
    for(const n of z.nodes){
      if(n.label!==undefined&&typeof n.label!=='string')throw Error('Le nom de salle doit être un texte.');
      if(!/^[a-z0-9-]{1,60}$/.test(n.id)||ids.has(n.id)||!Object.hasOwn(kinds,n.kind)||!Object.hasOwn(themes,n.theme)||!finite(n.x,-220,220)||!finite(n.y,-220,220)||!finite(n.w,2,45)||!finite(n.h,2,45))throw Error('Salle ou repère de zone invalide.');
      if(n.outline&&(!Array.isArray(n.outline)||n.outline.length<3||n.outline.length>64||n.outline.some(q=>!Array.isArray(q)||q.length!==2||q.some(v=>!finite(v,-90,90)))||!outlineIsSimple(n.outline)||Math.abs(areaOf(n.outline))<2))throw Error('Contour de salle invalide.');
      ids.add(n.id);
    }
    const entry=z.nodes.find(n=>n.id==='entry');if(!entry||entry.x!==0||entry.y!==-4)throw Error('Le sas doit rester relié à sa porte.');
    const links=new Set();
    for(const e of z.links){const k=[e.a,e.b].sort().join('/');
      if(!ids.has(e.a)||!ids.has(e.b)||e.a===e.b||links.has(k)||!finite(e.width,1.3,12)||!finite(e.bend??0,-25,25)||!Object.hasOwn(themes,e.theme))throw Error('Passage invalide.');links.add(k);}
  }
  if(l.events.length>256)throw Error('Le niveau dépasse 256 événements.');
  const ids=new Set();
  for(const e of l.events){
    if(e.action==='deliver'&&!['pickup','supply','cover'].includes(e.cargo??'pickup'))throw Error('Équipement de trappe inconnu.');
    if(!/^[a-z0-9-]{1,60}$/.test(e.id)||ids.has(e.id)||!Object.hasOwn(triggers,e.trigger)||!Object.hasOwn(actions,e.action)||!robots.includes(e.robot)||!finite(e.at,0,3600)||!Number.isInteger(e.count)||!finite(e.count,1,100)||!finite(e.interval,.1,120)||!Number.isInteger(e.wave)||!finite(e.wave,1,99)||!Number.isInteger(e.repeat)||!finite(e.repeat,1,20)||!finite(e.every,.5,3600)||!['file','line','fan'].includes(e.formation)||!['receiver','crew','patrol'].includes(e.behavior))throw Error('Événement de régie invalide.');
    ids.add(e.id);
  }
}
function overlap(a,b){return contains(...a[0],b)||contains(...b[0],a)||a.some((p,i)=>b.some((q,j)=>crossSegments(p,a[(i+1)%a.length],q,b[(j+1)%b.length])));}
export function validateLevel(plan,scene){
  validateData(plan);const {zones,events,objective}=plan.level,all=[];
  const rooms=new Set(),gates=new Set(scene.doors.concat(scene.exploration).map(g=>g.id));
  const sources=new Set([...gates,...Object.keys(plan.items)]);
  for(const g of scene.exploration){
    const z=zones[g.id];if(!z)throw Error('Zone absente derrière '+g.name);
    const reached=new Set(['entry']);
    for(let i=0;i<z.nodes.length;i++)for(const e of z.links){if(reached.has(e.a)||reached.has(e.b)){reached.add(e.a);reached.add(e.b);}}
    if(reached.size!==z.nodes.length)throw Error('Une salle est isolée derrière '+g.name+'. Relie-la au sas.');
    for(const n of z.nodes){rooms.add(keyFor(g.id,n.id));sources.add(keyFor(g.id,n.id));}
    const parts=zoneParts(g,z).filter(p=>p.kind!=='landmark');
    for(const part of parts.filter(p=>p.kind!=='threshold')){
      if(overlap(part.points,scene.boundary))throw Error('Une zone custom déborde dans le stade à '+g.name+'.');
      if(all.some(other=>overlap(part.points,other.points)))throw Error('Deux annexes se chevauchent à '+g.name+'.');
    }
    all.push(...parts);
  }
  const eventBy=new Map(events.map(e=>[e.id,e]));
  if(!plan.items[objective.site]||!objective.site.startsWith('sites/'))throw Error('Choisis un récepteur présent.');
  const actualGates=new Set(scene.exploration.map(g=>g.id));
  if(Object.keys(zones).some(id=>!actualGates.has(id)))throw Error('Une annexe référence une porte absente.');
  for(const e of events){
    let target=true;
    if(e.action==='spawn')target=sources.has(e.target);
    if(['open','close','deliver'].includes(e.action))target=!!plan.items[e.target]&&e.target.startsWith('pads/');
    if(['lock','unlock'].includes(e.action))target=Object.hasOwn(zones,e.target);
    if(e.action==='reward')target=rooms.has(e.target);
    if(e.action==='objective')target=!!plan.items[e.target]&&e.target.startsWith('sites/');
    if(!target)throw Error('Cible absente pour '+e.id+'.');
    if(e.trigger==='opened'&&(!plan.items[e.when]||!e.when.startsWith('pads/'))||e.trigger==='entered'&&!rooms.has(e.when)||e.trigger==='collected'&&!rooms.has(e.when)&&!(plan.items[e.when]&&e.when.startsWith('pads/')))throw Error('Déclencheur introuvable pour '+e.id+'.');
    if(e.trigger==='cleared'&&eventBy.get(e.when)?.action!=='spawn')throw Error('Groupe introuvable pour '+e.id+'.');
    const seen=new Set([e.id]);let at=e;
    while(['after','cleared'].includes(at.trigger)){at=eventBy.get(at.when);if(!at||at.wave!==e.wave||seen.has(at.id))throw Error('Dépendance manquante ou cyclique pour '+e.id+'.');seen.add(at.id);}
  }
  return scene.exploration.flatMap(g=>zoneParts(g,zones[g.id]));
}
