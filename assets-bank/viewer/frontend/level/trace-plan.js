import {contains,portalPoint,roomPoint} from './arena-geometry.js';
import {roomLabel} from './level-model.js';
import {buildStands,edgeDistance,furnish,markSiteRings,movePoints,random} from './stadium-layout.js';
import {courtArc,crossSegments,finishStroke,gateAt,referenceNodes,snap,stationNear,traceGeometry,validCoordinate} from './trace-path.js';

const gateList=t=>[...t.doors,...t.exploration];
const originalAnnexes={nord:'Annexe A','sud-ouest':'Annexe B','nord-est':'Annexe C'};
function gateName(id,meta){
  if(meta?.alias)return meta.alias;
  if(meta?.name&&meta.name.toLowerCase()!==id)return meta.name;
  return originalAnnexes[id]||id;
}
export const gateTitle=g=>!g.floors&&g.name===g.id?'Entrée robots '+g.id:g.name;
export function levelTemplate(t,plan,rim){
  const found=new Map(gateList(t).map(g=>[g.id,g])),doors=[],exploration=[];
  for(const [id,fraction] of Object.entries(plan.gates)){
    const meta=plan.portals?.[id],base=found.get(id);
    if(!base&&!meta)throw Error('Type de porte absent pour '+id);
    const custom=base?!!base.floors:meta.type==='custom',prototype=base||(custom?t.exploration[0]:t.doors[0]);
    const g={...prototype,id,name:gateName(id,meta),clear:meta?.width?meta.width*t.unit:prototype.clear};
    if(!base){try{rim??=traceGeometry(plan.nodes,plan.smoothing).rim;const pos=gateAt(rim,fraction,prototype);g.x=pos.x;g.y=pos.y;}catch{ /* Keep the editable door when a trace is unfinished. */ }}
    (custom?exploration:doors).push(g);
  }
  return {...t,doors,exploration};
}
function getItems(t){
  return [...['sites','pads','fixed'].flatMap(group=>t[group].map(obj=>[group+'/'+obj.id,obj])),['slow',t.slow]];
}
function poses(scene){return Object.fromEntries(getItems(scene).map(([id,o])=>[id,[snap(o.x),snap(o.y),snap(o.a||0)]]));}
const fraction=s=>Math.round(s*1e8)/1e8;
export function referencePlan(t,recipe){
  const nodes=referenceNodes(recipe.shape.curvesM,t.unit),{rim,border}=traceGeometry(nodes);
  return {version:1,nodes,gates:Object.fromEntries(gateList(t).map(g=>[g.id,fraction(stationNear(rim,border,[g.x,g.y])/rim.total)])),items:poses(t)};
}
export function itemLabel(id,t){
  if(id==='slow')return 'Dalles freinantes';
  const labels={'sites/centre':'Socle 1','sites/sud-ouest':'Socle 2','sites/nord-est':'Socle 3','pads/iris':'Trappe ronde 1','pads/well':'Trappe ronde 2','pads/lift':'Plateforme 1','pads/deck':'Plateforme 2'};
  if(labels[id])return labels[id];
  const [group,key]=id.split('/'),o=t[group]?.find(v=>v.id===key);
  return o?.name||key;
}
export function targetLabel(plan,template,id){
  if(!id)return '';
  if(Object.hasOwn(plan.items,id))return itemLabel(id,template);
  const [gate,room]=id.split('/');
  if(Object.hasOwn(plan.gates,gate)){
    const name=gateTitle({id:gate,name:gateName(gate,plan.portals?.[gate]),floors:plan.level.zones[gate]});
    const node=plan.level.zones[gate]?.nodes.find(n=>n.id===room);
    return room?name+' / '+(node?roomLabel(node):room):name;
  }
  return id.charAt(0).toUpperCase()+id.slice(1);
}
const rejectPlacement=message=>{throw Error(message);};
function attachDoors(t,scene,rim,gates,report=rejectPlacement){
  const attach=g=>{
    const f=gates[g.id];
    if(!Number.isFinite(f)||f<0||f>=1)throw Error('Emplacement manquant pour la porte '+g.id+'.');
    const d=gateAt(rim,f,g);
    if(g.floors){
      d.floors={};
      try{d.courtArc=courtArc(scene,rim,d);}catch(error){report(error.message);}
    }
    return d;
  };
  scene.doors=t.doors.map(attach);scene.exploration=t.exploration.map(attach);
  const all=gateList(scene).sort((a,b)=>a.s-b.s);
  all.forEach((g,i)=>{
    const next=all[(i+1)%all.length],gap=next.s-g.s+(i===all.length-1?rim.total:0);
    if(gap<(g.clear+next.clear)/2+16)report('Écarte les portes '+(g.name||g.id)+' et '+(next.name||next.id)+'.');
    for(const x of [-g.clear/2+3,0,g.clear/2-3])for(const y of [-12,19]){
      const p=portalPoint(g,x,y);
      if(contains(p.x,p.y,scene.boundary)!==(y>0))report('Déplace la porte '+(g.name||g.id)+' sur une portion moins courbe.');
    }
  });
}
function sceneFrame(t,border){
  const x=border.map(p=>p[0]),y=border.map(p=>p[1]),left=Math.min(...x),top=Math.min(...y);
  return {...t,boundary:border,clearFloor:border,bounds:[left-160,top-160,Math.max(...x)-left+320,Math.max(...y)-top+320]};
}
function autoDoors(t,scene,rim){
  const slots=[],chosen=[],gates={};
  for(let s=0;s<rim.total;s+=5){
    const d=gateAt(rim,s/rim.total,{}),q=[-42,0,42].flatMap(x=>[-16,22].map(y=>[portalPoint(d,x,y),y>0]));
    if(q.every(([p,inside])=>contains(p.x,p.y,scene.boundary)===inside))slots.push(d);
  }
  for(const g of [...t.exploration,...t.doors]){
    const target=[g.x,g.y];
    const valid=slots.filter(p=>{
      if(!chosen.every(d=>Math.min(Math.abs(p.s-d.s),rim.total-Math.abs(p.s-d.s))>(g.clear+d.clear)/2+25))return false;
      if(g.floors){
        if(scene.boundary.some(([x,y])=>{const q=roomPoint(p,{x,y});return Math.abs(q.x)<275&&q.y<-4&&q.y>-545;}))return false;
        try{courtArc(scene,rim,{...p,name:g.name});}catch{return false;}
      }
      return true;
    });
    if(!valid.length)throw Error('Ce contour manque de place pour les huit portes. Élargis ou simplifie le tracé.');
    const cost=p=>Math.hypot(p.x-target[0],p.y-target[1]);
    const best=valid.reduce((a,b)=>cost(a)<cost(b)?a:b);
    gates[g.id]=fraction(best.s/rim.total);chosen.push({...best,clear:g.clear});
  }
  return gates;
}
export function populateTrace(t,nodes,seed=2048,routes,smoothing=50){
  const {border,rim}=traceGeometry(nodes,smoothing),scene=sceneFrame(t,border),gates=autoDoors(t,scene,rim);
  attachDoors(t,scene,rim,gates);
  // Populate only the draft. The builder below consumes the saved poses without another random placement pass.
  for(let attempt=0;attempt<12;attempt++){
    try{
      furnish(scene,t,random(seed+attempt*9901));
      if(!scene.slow||scene.pads.length<2||!scene.fixed.length)continue;
      const items=poses(scene);delete items['sites/relais'];
      const plan={version:1,nodes,gates,items,smoothing};
      const stadium=buildTrace(t,plan);
      if(routes)validateAnnexes(stadium,routes);
      return plan;
    }catch(error){if(attempt===11)throw error;}
  }
  throw Error('Agrandis le terrain pour loger les équipements.');
}
export function proceduralPlan(t,seed,routes){
  const r=random(seed);
  // Each anchor is sampled from an angular sector. The harmonic profile and radii vary with the seed.
  for(let trial=0;trial<16;trial++){
    const count=9+Math.floor(r()*11),phase=r()*Math.PI*2,lobes=2+Math.floor(r()*4),depth=.08+r()*.19;
    const height=150+r()*145;
    const points=Array.from({length:count},(_,i)=>{
      const a=2*Math.PI*(i+(r()-.5)*.38)/count;
      const radius=.92+depth*Math.cos(lobes*a+phase)+(r()-.5)*.17;
      return [390+365*Math.cos(a)*radius,245+height*Math.sin(a)*radius];
    });
    // Cut a bay into a sampled edge on some courts. Re-entrant traces can turn back on themselves.
    if(r()<.6){
      const i=Math.floor(r()*count),a=points[i],b=points[(i+1)%count],dx=b[0]-a[0],dy=b[1]-a[1],l=Math.hypot(dx,dy);
      const depth=l*(.25+r()*.70);
      const at=(f,inset)=>[a[0]+f*dx-inset*dy/l,a[1]+f*dy+inset*dx/l];
      if(l>85)points.splice(i+1,0,at(.18,0),at(.12,depth),at(.84,depth),at(.78,0));
    }
    try{return populateTrace(t,finishStroke(points,false),seed+trial,routes);}catch(error){if(trial===15)throw error;}
  }
}
function footprint(key,o){
  if(key==='fixed'||key==='slow')return o.outline;
  if(key==='sites'||o.shape==='disc'){
    const radius=o.width/2;
    return Array.from({length:24},(_,i)=>[o.x+radius*Math.cos(i*Math.PI/12),o.y+radius*Math.sin(i*Math.PI/12)]);
  }
  return [[-1,-1],[1,-1],[1,1],[-1,1]].map(([x,y])=>{const p=portalPoint(o,x*o.width/2,y*o.height/2);return [p.x,p.y];});
}
export function itemOutline(template,id,pose){
  const [group,key]=id.split('/'),o=group==='slow'?template.slow:template[group].find(item=>item.id===key);
  const [x,y,a]=pose,item={...o,x,y,a};
  if(o.outline)item.outline=movePoints(o.outline,o,item);
  return footprint(group,item);
}
function intersects(a,b){
  if(contains(...a[0],b)||contains(...b[0],a))return true;
  return a.some((p,i)=>b.some((q,j)=>crossSegments(p,a[(i+1)%a.length],q,b[(j+1)%b.length])));
}
export function buildTrace(template,plan,report=rejectPlacement){
  if(plan?.version!==1||!plan.items||!plan.gates)throw Error('Plan de stade illisible.');
  const {border,rim}=traceGeometry(plan.nodes,plan.smoothing);
  template=levelTemplate(template,plan,rim);
  const scene=sceneFrame(template,border);
  attachDoors(template,scene,rim,plan.gates,report);
  const objects=[],circles=[];
  for(const group of ['sites','pads','fixed','slow']){
    const list=[];
    for(const o of group==='slow'?[template.slow]:template[group]){
      const id=group==='slow'?group:group+'/'+o.id,values=plan.items[id];
      if(!values){if(group==='sites'||group==='slow')throw Error('Emplacement manquant pour '+itemLabel(id,template)+'.');continue;}
      if(!Array.isArray(values)||values.length!==3||!values.every(Number.isFinite))throw Error('Position d’équipement invalide.');
      const [x,y,a]=values,item={...o,x,y,a};
      if(group==='fixed'||group==='slow'){
        item.outline=movePoints(o.outline,o,item);
        if(o.emitters)item.emitters=movePoints(o.emitters,o,item);
      }
      if(group==='sites')item.segments={};
      const shape=footprint(group,item),name=itemLabel(id,template);
      if(!shape.every(p=>contains(...p,border))||shape.some((p,i)=>border.some((q,j)=>crossSegments(p,shape[(i+1)%shape.length],q,border[(j+1)%border.length]))))
        report(name+' sort du terrain.');
      for(const other of objects)if(group!=='slow'&&intersects(shape,other.shape))report(name+' chevauche '+other.name+'.');
      objects.push({id,name,shape,blocker:group==='sites'?footprint('sites',{...item,width:2*item.bodyRadius}):shape});
      circles.push({x,y,r:Math.max(...shape.map(p=>Math.hypot(p[0]-x,p[1]-y)))});
      list.push(item);
    }
    scene[group]=group==='slow'?list[0]:list;
  }
  for(const door of gateList(scene)){
    const half=door.clear/2-3;
    const apron=[[-half,3],[half,3],[half,20],[-half,20]].map(([x,y])=>{const p=portalPoint(door,x,y);return [p.x,p.y];});
    if(objects.some(o=>(o.id.startsWith('fixed/')||o.id.startsWith('sites/'))&&intersects(apron,o.blocker)))
      report('Dégage le passage devant la porte '+(door.name||door.id)+'.');
  }
  for(const door of scene.exploration){
    const setback=door.pickupSetbackM??({nord:2.4,'sud-ouest':3.2,'nord-est':3.8})[door.id]??3.2;
    const truck=[[-9.55,-15.9],[9.55,-15.9],[9.55,15.9],[-9.55,15.9]].map(([x,y])=>{const p=portalPoint(door,x,y+setback*scene.unit);return [p.x,p.y];});
    if(!truck.every(p=>contains(...p,border))||objects.some(o=>(o.id.startsWith('fixed/')||o.id.startsWith('sites/'))&&intersects(truck,o.blocker)))report('Dégage l’approche du pickup à la porte '+door.name+'.');
  }
  const c=scene.sites.find(s=>s.id==='centre');
  scene.objective={...template.objective,x:c.x,y:c.y};
  const inkOffsets=[[0,45],[0,-45],[55,0],[-55,0],[62,38],[-62,-38],[60,-40],[-60,40]];
  const labelPositions=inkOffsets.map(([x,y])=>[c.x+x,c.y+y]);
  for(let y=scene.bounds[1]+135;y<scene.bounds[1]+scene.bounds[3]-125;y+=25)
    for(let x=scene.bounds[0]+135;x<scene.bounds[0]+scene.bounds[2]-125;x+=25)labelPositions.push([x,y]);
  const ink=labelPositions.find(([x,y])=>{
    const box=[[-34,-10],[34,-10],[34,10],[-34,10]].map(([dx,dy])=>[x+dx,y+dy]);
    return box.every(p=>contains(...p,border))&&!objects.some(o=>intersects(box,o.shape));
  });
  if(!ink)throw Error('Aucune place libre pour le marquage Iron Live.');
  scene.ink={x:ink[0],y:ink[1],a:0};
  markSiteRings(scene,circles);
  const spawn=scene.exploration.find(g=>g.id==='nord-est')||scene.exploration[0];
  scene.actors=template.actors.map((a,i)=>{const [x,y]=[[0,35],[-19,27],[19,27],[-19,50],[19,50]][i],p=portalPoint(spawn,x,y);return {...a,position:[p.x,p.y],angle:spawn.a};});
  return buildStands(scene,rim,random(2048),plan.level?.settings.rows??5,0,plan.level?.settings.attendance??100);
}
export function planFragment(plan){return '#'+encodeURIComponent(JSON.stringify(plan));}
export function parsePlan(text,template){
  if(text.length>1000000)throw Error('Plan trop volumineux.');
  let p;try{p=JSON.parse(text);}catch{throw Error('Le texte doit être un plan JSON valide.');}
  const record=o=>o&&typeof o==='object'&&!Array.isArray(o);
  if(p?.version!==1||!record(p.gates)||!record(p.items)||!Array.isArray(p.nodes)||p.nodes.length<3||p.nodes.length>64)
    throw Error('Le plan doit contenir une version, un contour, des portes et des équipements.');
  if(!p.nodes.every(n=>Array.isArray(n)&&(n.length===2||n.length===6)&&n.every(validCoordinate))||
    !p.nodes.every(n=>n.length===p.nodes[0].length))throw Error('Les points du contour sont invalides.');
  if(!Object.values(p.gates).every(v=>Number.isFinite(v)&&v>=0&&v<1))throw Error('La position d’une porte doit être comprise entre 0 inclus et 1 exclu.');
  if(!Object.values(p.items).every(n=>Array.isArray(n)&&n.length===3&&validCoordinate(n[0])&&validCoordinate(n[1])&&Number.isFinite(n[2])&&Math.abs(n[2])<2000))throw Error('Chaque équipement demande une position et un angle.');
  if(template){
    const doors=gateList(template).map(g=>g.id),items=new Set(getItems(template).map(([id])=>id));
    const keys=Object.keys(p.gates);if(!keys.length||keys.length>20)throw Error('Prévois de 2 à 20 portes.');
    for(const id of keys){
      const meta=p.portals?.[id];
      if(!doors.includes(id)&&(!/^(custom|robot)-[1-9][0-9]?$/.test(id)||!meta))throw Error('Identifiant de porte inconnu.');
      if(meta&&(!['custom','robot'].includes(meta.type)||!Number.isFinite(meta.width)||meta.width<3||meta.width>12||typeof meta.name!=='string'||meta.name.length>60||
        (meta.alias!==undefined&&(typeof meta.alias!=='string'||meta.alias.length>60))))throw Error('Paramètres de porte invalides.');
    }
    const resolved=levelTemplate(template,p);if(!resolved.doors.length||!resolved.exploration.length)throw Error('Garde une porte de robots et une porte custom.');
    if(Object.keys(p.items).some(id=>!items.has(id)))throw Error('Équipement inconnu dans le plan.');
  }
  return p;
}
export function readPlan(hash,template){
  if(hash.length>22000)throw Error('Plan trop volumineux.');
  return parsePlan(decodeURIComponent(hash.slice(1)),template);
}
export function validateAnnexes(stadium,routes){
  // All numbered rooms lie beyond the shared vestibule, within these local metre limits.
  const numberedBounds=[[-32.5,-13],[32.5,-13],[32.5,-79],[-32.5,-79]];
  const footprints=[...Object.values(routes).map(r=>r.outline),numberedBounds];
  for(const g of stadium.scene.exploration)for(const outline of footprints){
    const poly=outline.map(([x,y])=>{const p=portalPoint(g,x*stadium.scene.unit,y*stadium.scene.unit);return [p.x,p.y];});
    if(intersects(poly,stadium.scene.boundary))throw Error('La sortie '+g.name+' ramène le décor de l’annexe sur le terrain. Déplace cette porte.');
  }
}
