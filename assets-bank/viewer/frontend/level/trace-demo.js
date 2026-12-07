import {defaults,initialLevel,fieldNodes,routeZone,worldPoint,localPoint,validateData,validateLevel,zoneParts} from './level-model.js';
import {Simulation} from './level-simulation.js';
import {ZoneEditor} from './level-zones.js';
import {editorRoot,bindRoot,by} from './level-dom.js';
import {ShowEditor,TrialPlayer} from './level-show.js';
import {LevelLibrary} from './level-library.js';
import {areaOf,coordinateLimit,finishStroke,followWalls,gateAt,insertAnchor,measureWalls,removeAnchor,sampleTrace,snap,stationNear} from './trace-path.js';
import {buildTrace,gateTitle,levelTemplate,itemLabel,itemOutline,parsePlan,populateTrace,referencePlan,targetLabel} from './trace-plan.js';
import {createTracePreview,renderTrace} from './trace-render.js';
import {inspectStadium} from './stadium-quality.js';
import {rimPath} from './stadium-layout.js';

const $=by;let map,layer,drawing,ns;
let fitBounds=[-95,-95,985,680],fitted=true;
const fmt=new Intl.NumberFormat('fr-FR',{maximumFractionDigits:0});
let template,art,authoredRoutes,original,plan,geometry,stroke=null,pointer=null,selected='',index=-1;
let mode='contour',artView=false,ticket=0,fullDrawing=false,preview,placing=false;
let zones,show,library,trial,stadiumNow,checkedShell,trialCamera,tab="stage",workGrid=false;
const redoStack=[],undoStack=[],copy=p=>structuredClone(p);
const gates=()=>{const t=levelTemplate(template,plan,geometry?.rim);return t.doors.concat(t.exploration);};
const choices=()=>mode==='gates'?gates().map(g=>[g.id,gateTitle(g)]):Object.keys(plan.items).map(id=>[id,itemLabel(id,template)]);
function mark(tag,attrs){
  const n=document.createElementNS(ns,tag);for(const [k,v] of Object.entries(attrs))n.setAttribute(k,v);
  layer.append(n);return n;
}
const xy=list=>list.map(([x,y])=>x+','+y).join(' ');
function message(text,error=false){$('message').textContent=text;$('message').dataset.error=String(error);}
function view(value){
  artView=value;$('art-view').setAttribute('aria-pressed',String(value));$('plan-view').setAttribute('aria-pressed',String(!value));
  refreshOverlay();updateTools();
}
function updateTools(){
  const drafting=stroke!==null;
  map.classList.toggle('sketching',drafting||placing);
  $('place-selection').setAttribute('aria-pressed',String(placing));
  $('place-selection').textContent=placing?'Annuler le placement':'Placer sur la carte';
  for(const b of editorRoot.querySelectorAll('[data-mode]')){b.disabled=drafting;b.setAttribute('aria-pressed',String(mode===b.dataset.mode));}
  $('contour-tools').hidden=mode!=='contour'||drafting;$('stroke-tools').hidden=!drafting;
  $('shape-settings').hidden=mode!=='contour'||drafting;
  $('stage-views').hidden=tab!=='stage'||!!trial?.sim;
  $('selection-label').textContent=mode==='gates'?'Porte sélectionnée':'Équipement sélectionné';
  const point=mode==='contour'&&!drafting&&index>=0?plan.nodes[index]:null;
  $('point-position').hidden=!point;
  if(point){$('point-title').textContent='Position du point '+(index+1);$('point-x').value=+(point[0]/template.unit).toFixed(3);$('point-y').value=+(point[1]/template.unit).toFixed(3);}
  $('object-tools').hidden=mode==='contour';$('remove').disabled=artView||index<0||plan.nodes.length<=3;
  $('redo').disabled=!redoStack.length||drafting;
  $('undo').disabled=!undoStack.length||drafting;
  $('close-path').disabled=!drafting||stroke.length<3;
  $('portal-tools').hidden=mode!=='gates';
  if(mode==='gates'){const g=gates().find(g=>g.id===selected);if(g){
    $('gate-width').value=+(g.clear/template.unit).toFixed(2);
    $('gate-name').value=gateTitle(g);$('edit-annex').hidden=!g.floors;
    $('delete-gate').disabled=gates().filter(o=>!!o.floors===!!g.floors).length<2;
  }}
  const angle=mode==='items';$('item-tools').hidden=!angle;
  if(angle){
    const pose=plan.items[selected];if(pose){$('item-x').value=+(pose[0]/template.unit).toFixed(3);$('item-y').value=+(pose[1]/template.unit).toFixed(3);}
    const spare=Object.keys(original.items).filter(k=>!plan.items[k]&&/^(pads|fixed)\//.test(k));
    $('spare-item').replaceChildren(...spare.map(k=>new Option(itemLabel(k,template),k)));$('spare-tools').hidden=!spare.length;
    $('remove-item').disabled=!/^(pads|fixed)\//.test(selected);
  }
  $('angle-label').hidden=$('angle').hidden=!angle;
  const value=plan.items[selected]?.[2]||0;$('angle-value').textContent=Math.round(value)+'°';$('angle').value=value;
  $('hint').textContent=artView?'Aperçu du stade':drafting?'Trace une boucle ou touche ses sommets.':
    placing?(mode==='gates'?'Touche le mur à l’emplacement voulu.':'Touche la destination sur le terrain.'):
    mode==='gates'?'Glisse la porte le long du mur.':mode==='items'?'Glisse l’équipement sur le terrain.':
    'Glisse le fond pour déplacer la carte. Un clic sur le contour ajoute un point.';
}
function setMode(next){
  if(next!==mode)editorRoot.querySelector('.panel').scrollTop=0;
  mode=next;pointer=null;placing=false;
  if(mode!=='contour'){
    const options=choices();if(!options.some(([k])=>k===selected))selected=options[0][0];
    $('selection').replaceChildren(...options.map(([k,label])=>new Option(label,k,false,k===selected)));
  }
  view(false);
}
function refreshOverlay(){
  if(!plan)return;
  layer.replaceChildren();drawing.style.opacity=stroke?'0':artView?'1':'.84';
  let border;
  if(!stroke&&(!fullDrawing||tab==='stage'&&!artView&&!trial?.sim)){
    try{border=sampleTrace(plan.nodes,undefined,plan.smoothing);geometry={border,rim:rimPath(border)};}catch{border=plan.nodes;geometry=null;}
    if(!fullDrawing){
      preview.update(border,geometry?.rim,plan,gates());
      if(drawing.firstChild!==preview.group)drawing.replaceChildren(preview.group);
    }
  }
  if($('compare').checked&&!stroke&&tab==='stage'&&!trial?.sim)mark('polygon',{points:xy(template.boundary),fill:'none',stroke:'#c7cfd5','stroke-dasharray':'7 7','stroke-width':2.2});
  if(tab==='show'&&!trial?.sim){const ev=plan.level.events.find(e=>e.id===show?.id);if(ev)showTarget(ev);return;}
  if(artView||tab!=='stage'||trial?.sim)return;
  if(stroke!==null){
    mark('polyline',{points:xy(stroke),fill:'none',stroke:'#f7c181','stroke-width':4,'stroke-linejoin':'round'});
    for(const p of stroke)mark('circle',{cx:p[0],cy:p[1],r:3,fill:'#fff1d2'});
    $('nodes').textContent=stroke.length;$('area').textContent='—';return;
  }
  mark('polygon',{points:xy(border),fill:'none',stroke:'#e9cd91','stroke-width':2.5,'stroke-linejoin':'round'});
  mark('polygon',{points:xy(border),class:'trace-edge'});
  $('nodes').textContent=plan.nodes.length;$('area').textContent=fmt.format(Math.abs(areaOf(border))/template.unit**2)+' m²';
  if(geometry)for(const g of gates()){
    const d=gateAt(geometry.rim,plan.gates[g.id],g),active=g.id===selected,a=d.a*Math.PI/180;
    mark('rect',{x:-d.clear/2,y:g.floors?-16:-28,width:d.clear,height:g.floors?27:38,transform:'translate('+d.x+' '+d.y+') rotate('+d.a+')',fill:'transparent','data-id':g.id});
    if(mode!=='gates')continue;
    const dx=Math.cos(a)*d.clear/2,dy=Math.sin(a)*d.clear/2;
    mark('line',{x1:d.x-dx,y1:d.y-dy,x2:d.x+dx,y2:d.y+dy,stroke:active?'#ffbf6d':'#83d8c6','stroke-width':active?8:5});
    marker(d.x,d.y,g.id,active,gateTitle(g));
  }
  for(const [id,p] of Object.entries(plan.items)){
    const active=id===selected;
    mark('polygon',{points:xy(itemOutline(template,id,p)),fill:mode!=='items'?'transparent':active?'#e7ab6555':'#63afaa44',stroke:mode!=='items'?'none':active?'#ffcd83':'#8accba','stroke-width':active?2.4:1.6,'data-id':id});
    if(mode!=='items')continue;
    marker(p[0],p[1],id,active,active?itemLabel(id,template):'');
    if(active){const a=p[2]*Math.PI/180;mark('line',{x1:p[0],y1:p[1],x2:p[0]+12*Math.sin(a),y2:p[1]-12*Math.cos(a),stroke:'#ffca85','stroke-width':2,'pointer-events':'none'});}
  }
  if(mode==='contour'){
    plan.nodes.forEach(([x,y],i)=>marker(x,y,String(i),i===index,''));
  }
}
function marker(x,y,id,active,label){
  const scale=map.getScreenCTM().a||1;
  const anchor=mode==='contour';
  if(anchor&&active)mark('circle',{cx:x,cy:y,r:9/scale,fill:'none',stroke:'#ffd18c','stroke-width':1.5,'vector-effect':'non-scaling-stroke','pointer-events':'none'});
  mark('circle',{cx:x,cy:y,r:anchor?(active?5.5:4)/scale:(active?7:4.7),fill:active?'#ffd18c':'#80d9c2',stroke:'#17393c','stroke-width':anchor?1.5/scale:2});
  if(label){
    const text=mark('text',{x:x+7/scale,y:y-6/scale});
    text.textContent=label;text.style.fontSize=Math.min(32,12/scale)+'px';text.style.strokeWidth=(2.6/scale)+'px';
  }
  const hitRadius=anchor?(matchMedia('(pointer:coarse)').matches?13:8)/scale:Math.max(active?10:8,Math.min(38,13/scale));
  mark('circle',{cx:x,cy:y,r:hitRadius,fill:'transparent','data-id':id});
}
function lock(){
  ticket++;fullDrawing=false;stadiumNow=null;artView=false;$('plan-view').setAttribute('aria-pressed','true');$('art-view').setAttribute('aria-pressed','false');
  $('art-view').disabled=true;$('play').disabled=true;$('try-zone').disabled=true;
}
function remember(value){redoStack.length=0;undoStack.push(value);if(undoStack.length>40)undoStack.shift();}
function fit(){fitted=true;map.setAttribute('viewBox',fitBounds.join(' '));if(plan)refreshOverlay();}
function zoneGates(){
  try{const rim=rimPath(sampleTrace(plan.nodes,undefined,plan.smoothing));return levelTemplate(template,plan,rim).exploration.map(g=>gateAt(rim,plan.gates[g.id],g));}catch{return [];}
}
function setBox(bounds){fitted=false;map.setAttribute('viewBox',bounds.join(' '));refreshOverlay();}
function targetPosition(id){
  if(plan.items[id])return plan.items[id];
  const gatesNow=zoneGates(),g=gatesNow.find(d=>d.id===id);if(g)return [g.x,g.y];
  if(Object.hasOwn(plan.gates,id)){try{const rim=rimPath(sampleTrace(plan.nodes,undefined,plan.smoothing)),v=gateAt(rim,plan.gates[id],{});return [v.x,v.y];}catch{return;}}
  const [gate,room]=id.split('/'),door=gatesNow.find(d=>d.id===gate),node=plan.level.zones[gate]?.nodes.find(n=>n.id===room);
  if(door&&node)return worldPoint(door,node.x,node.y);
}
function showTarget(ev){
  if(tab!=='show'||trial?.sim)return;layer.replaceChildren();
  if(show.picking){
    const frames=zoneGates(),rim=geometry?.rim;
    for(const id of show.targets(plan,ev)){
      const [gate,room]=id.split('/'),door=frames.find(g=>g.id===gate),node=plan.level.zones[gate]?.nodes.find(n=>n.id===room);
      const p=plan.items[id]||(door&&node?worldPoint(door,node.x,node.y):null);
      const g=!p&&rim&&Object.hasOwn(plan.gates,id)?gateAt(rim,plan.gates[id],{}):null;
      if(!p&&!g)continue;
      const dot=mark('circle',{cx:p?p[0]:g.x,cy:p?p[1]:g.y,r:Math.max(7,10/map.getScreenCTM().a),fill:'#a6e2bf',stroke:'#16403a','stroke-width':2,'data-event-target':id});
      const title=document.createElementNS(ns,'title');title.textContent=targetLabel(plan,template,id);dot.append(title);
    }
    return;
  }
  const pt=targetPosition(ev.target);if(!pt)return;
  mark('circle',{cx:pt[0],cy:pt[1],r:16,fill:'none',stroke:'#ffd085','stroke-width':3});
  const label=mark('text',{x:pt[0]+19,y:pt[1]-10});label.textContent=targetLabel(plan,template,ev.target);
}
function frameParts(id){
  const pts=zoneGates().filter(g=>!id||id===g.id).flatMap(g=>zoneParts(g,plan.level.zones[g.id]).flatMap(q=>q.points));
  if(!id){const [x,y,w,h]=fitBounds;pts.push([x,y],[x+w,y+h]);}if(!pts.length)return;
  const xs=pts.map(p=>p[0]),ys=pts.map(p=>p[1]),left=Math.min(...xs),top=Math.min(...ys);
  const w=Math.max(...xs)-left,h=Math.max(...ys)-top;
  const padX=id?Math.max(30,(300-w)/2):30,padY=id?Math.max(30,(300-h)/2):30;
  setBox([left-padX,top-padY,w+2*padX,h+2*padY]);
}
function drawWorkspace(){
  const group=$('work-grid');group.replaceChildren();if(!workGrid||tab!=='stage'||trial?.sim)return;
  const {workWidth,workHeight}=plan.level.settings,w=workWidth*9,h=workHeight*9,x=395-w/2,y=245-h/2;
  const append=(tag,attrs)=>{const node=document.createElementNS(ns,tag);for(const [k,v] of Object.entries(attrs))node.setAttribute(k,v);group.append(node);};
  append('rect',{x,y,width:w,height:h,fill:'#202e33',stroke:'#77988b','stroke-dasharray':'9 5','stroke-width':2});
  const lines=[];for(let i=395%90+Math.ceil((x-395%90)/90)*90;i<x+w;i+=90)lines.push('M'+i+' '+y+'v'+h);
  for(let j=245%90+Math.ceil((y-245%90)/90)*90;j<y+h;j+=90)lines.push('M'+x+' '+j+'h'+w);
  append('path',{d:lines.join(' '),stroke:'#40565a','stroke-width':1});
}
function sync(){
  for(const [k,v] of Object.entries(plan.level.settings))$(k).value=v;
  $('smooth').value=plan.smoothing??50;$('smooth-value').value=$('smooth').value+' %';$('lockEquipment').checked=plan.level.lockEquipment;
  drawWorkspace();zones?.sync();show?.sync();zones?.draw();
}
async function check(changed=true){
  trial?.stop();lock();const mine=ticket;refreshOverlay();updateTools();sync();if(changed)library?.changed();
  message('Construction et contrôle visuel…');$('seats').textContent='…';
  $('plan-data').value=JSON.stringify(plan,null,2);$('data-error').textContent='';
  await new Promise(resolve=>requestAnimationFrame(resolve));if(mine!==ticket)return;
  try{
    const key=JSON.stringify([plan.nodes,plan.gates,plan.portals,plan.items,plan.smoothing,plan.level.settings.rows,plan.level.settings.attendance]);
    let shell=checkedShell;
    if(shell?.key!==key){
      const issues=new Set(),stadium=buildTrace(template,plan,message=>issues.add(message));
      const svg=new DOMParser().parseFromString(art,'image/svg+xml').documentElement;
      renderTrace(svg,stadium,template);
      shell={key,stadium,svg,issues};
    }
    const {stadium,svg,issues}=shell,[x,y,w,h]=stadium.scene.bounds;
    for(const [k,v] of Object.entries({x,y,width:w,height:h,viewBox:[x,y,w,h].join(' ')}))svg.setAttribute(k,v);
    drawing.replaceChildren(svg);fullDrawing=true;fitBounds=[x-7,y-7,w+14,h+14];
    $('annex-exterior-shape').setAttribute('d','M-10000 -10000H10000V10000H-10000ZM'+stadium.scene.boundary.map(p=>p.join(' ')).join('L')+'Z');
    if(fitted)fit();
    $('art-view').disabled=false;$('seats').textContent=stadium.stands.length;
    if(issues.size)throw Error(issues.values().next().value);
    const result=shell.result??await inspectStadium(svg,stadium);if(mine!==ticket)return;
    shell.result=result;checkedShell=shell;
    validateLevel(plan,stadium.scene);stadiumNow=stadium;$('play').disabled=false;$('try-zone').disabled=false;
    message('Contrôle visuel réussi · '+result.gates+' portes.');
  }catch(error){
    if(mine!==ticket)return;
    if(!fullDrawing){
      $('seats').textContent='—';
      const border=geometry?.border??plan.nodes,xs=border.map(p=>p[0]),ys=border.map(p=>p[1]),x=Math.min(...xs),y=Math.min(...ys);
      fitBounds=[x-160,y-160,Math.max(...xs)-x+320,Math.max(...ys)-y+320];if(fitted)fit();
    }
    message(error.message,true);
  }
  refreshOverlay();zones?.draw();
}
function prepared(next){const p=parsePlan(JSON.stringify(next),template);p.level??=copy(plan.level);p.smoothing??=50;validateData(p);return p;}
function replace(next){const value=prepared(next);remember(copy(plan));plan=value;index=-1;stroke=null;setMode('contour');check();}
function mutate(fn){try{const next=copy(plan);fn(next);validateData(next);remember(plan);plan=next;check();}catch(e){message(e.message,true);sync();}}
function travel(from,to){if(!from.length)return;to.push(plan);plan=from.pop();index=-1;stroke=null;setMode(mode);check();}
function undo(){travel(undoStack,redoStack);}
function position(e){
  const p=new DOMPoint(e.clientX,e.clientY).matrixTransform(map.getScreenCTM().inverse());
  return [snap(p.x),snap(p.y)];
}
function place(p){
  p=p.map(v=>Math.max(-coordinateLimit,Math.min(coordinateLimit,v)));
  if(mode==='contour'){if(index>=0){plan.nodes[index][0]=p[0];plan.nodes[index][1]=p[1];}}
  else if(mode==='items')plan.items[selected]=[...p,plan.items[selected]?.[2]||0];
  else if(geometry){const {rim,border}=geometry;plan.gates[selected]=Math.round(stationNear(rim,border,p)/rim.total*1e8)/1e8%1;}
}
function moveTarget(drag,p){
  if(mode==='contour'){
    const [x,y]=drag.before.nodes[index];
    if(!Object.hasOwn(drag,'walls')){
      try{drag.walls=measureWalls(drag.before.nodes,plan.smoothing);}catch{drag.walls=null;}
    }
    place([snap(x+p[0]-drag.start[0]),snap(y+p[1]-drag.start[1])]);
    if(drag.walls){
      try{plan.gates=followWalls(drag.before.gates,drag.walls,measureWalls(plan.nodes,plan.smoothing));}
      catch{plan.gates={...drag.before.gates};}
    }
  }else if(mode==='items'){
    const [x,y]=drag.before.items[selected];place([snap(x+p[0]-drag.start[0]),snap(y+p[1]-drag.start[1])]);
  }else{
    const gate=gateAt(geometry.rim,drag.before.gates[selected],{});
    place([gate.x+p[0]-drag.start[0],gate.y+p[1]-drag.start[1]]);
  }
}
function closeStroke(freehand){
  try{
    const nodes=finishStroke(stroke,freehand,true);
    let next;
    try{next=populateTrace(levelTemplate(template,plan),nodes,plan.level.settings.seed,undefined,plan.smoothing);next.portals=copy(plan.portals||{});}catch{
      // Keep the contour editable even when an automatic first placement is impossible.
      next={...copy(plan),nodes};
    }
    next.level=copy(plan.level);next.smoothing=plan.smoothing;if(next.level.lockEquipment)next.items=copy(plan.items);replace(next);
  }catch(error){message(error.message,true);updateTools();}
}
function deleteSelected(){
  if(tab!=='stage'||trial?.sim||mode!=='contour'||artView||stroke!==null||pointer||index<0||plan.nodes.length<=3)return false;
  remember(copy(plan));removeAnchor(plan.nodes,index,plan.smoothing);index=-1;check();return true;
}
function bind(){
  for(const kind of ['point','item'])for(const [axis,key] of ['x','y'].entries()){
    const field=$(kind+'-'+key);field.min=-coordinateLimit/template.unit;field.max=coordinateLimit/template.unit;field.required=true;
    field.onchange=()=>{
      if(!field.reportValidity())return;
      const before=copy(plan),pose=kind==='point'?plan.nodes[index]:plan.items[selected];if(!pose)return;
      const destination=pose.slice(0,2);destination[axis]=snap(field.valueAsNumber*template.unit);
      if(kind==='point')moveTarget({before,start:pose.slice(0,2)},destination);else place(destination);
      remember(before);check();
    };
  }
  new ResizeObserver(()=>{if(plan)refreshOverlay();}).observe(map);
  $('plan-view').onclick=()=>view(false);$('art-view').onclick=()=>view(true);$('compare').onchange=refreshOverlay;
  const zoom=(factor,center)=>{const v=map.viewBox.baseVal,w=Math.max(60,Math.min(6000,v.width*factor)),h=w*v.height/v.width;
    const [x,y]=center||[v.x+v.width/2,v.y+v.height/2];setBox([x-(x-v.x)*w/v.width,y-(y-v.y)*h/v.height,w,h]);};
  $('zoom').onclick=()=>zoom(.7);$('unzoom').onclick=()=>zoom(1/.7);$('fit').onclick=()=>{if(tab==='zone')frameParts(zones.gate);else if(zones.visible)frameParts();else fit();};
  map.onkeydown=e=>{
    if(trial?.sim||pointer||e.ctrlKey||e.metaKey||e.altKey)return;
    const direction={ArrowLeft:[-1,0],ArrowRight:[1,0],ArrowUp:[0,-1],ArrowDown:[0,1]}[e.key];if(!direction)return;
    e.preventDefault();const v=map.viewBox.baseVal;setBox([v.x+direction[0]*v.width/10,v.y+direction[1]*v.height/10,v.width,v.height]);
  };
  map.onwheel=e=>{e.preventDefault();zoom(e.deltaY>0?1.12:1/1.12,position(e));};
  for(const b of editorRoot.querySelectorAll('[data-mode]'))b.onclick=()=>setMode(b.dataset.mode);
  $('selection').onchange=e=>{selected=e.target.value;placing=false;view(false);};
  $('place-selection').onclick=()=>{placing=!placing;view(false);};
  for(const type of ['custom','robot'])$('add-'+type).onclick=()=>{
    const active=gates();if(active.length>=20){message('Le niveau contient déjà 20 portes.',true);return;}
    let i=1;while(plan.gates[type+'-'+i]!==undefined)i++;const id=type+'-'+i;
    const fractions=Object.values(plan.gates).sort((a,b)=>a-b);
    const candidates=Array.from({length:96},(_,k)=>k/96).sort((a,b)=>{
      const gap=f=>Math.min(...fractions.map(v=>Math.min(Math.abs(v-f),1-Math.abs(v-f))));return gap(b)-gap(a);});
    const next=copy(plan);next.portals??={};next.portals[id]={type,width:type==='custom'?4.7:6,name:(type==='custom'?'Annexe ':'Entrée robots ')+i};
    if(type==='custom')next.level.zones[id]=routeZone('service',authoredRoutes,(next.level.settings.seed+i-1)%999999+1);
    let valid=false;for(const f of candidates){next.gates[id]=f;try{validateLevel(next,buildTrace(template,next).scene);valid=true;break;}catch{}}
    if(!valid){message('Aucun emplacement libre pour cette porte. Déplace un équipement ou agrandis le terrain.',true);return;}
    remember(plan);plan=next;selected=id;check();
    setMode('gates');};
  $('delete-gate').onclick=()=>{const id=selected,g=gates().find(g=>g.id===id);if(!g)return;
    if(gates().filter(o=>!!o.floors===!!g.floors).length===1){message('Garde une porte de chaque type.',true);return;}
    mutate(p=>{delete p.gates[id];if(p.portals)delete p.portals[id];delete p.level.zones[id];});setMode('gates');};
  $('gate-width').onchange=()=>{if(!$('gate-width').reportValidity())return;const g=gates().find(g=>g.id===selected);
    mutate(p=>{p.portals??={};p.portals[g.id]={name:g.id,type:g.floors?'custom':'robot',...p.portals[g.id],width:+$('gate-width').value};});};
  $('gate-name').onchange=()=>{const g=gates().find(g=>g.id===selected),alias=$('gate-name').value.trim();
    mutate(p=>{p.portals??={};const meta=p.portals[g.id]??={name:g.id,width:g.clear/template.unit,type:g.floors?'custom':'robot'};
      if(alias)meta.alias=alias;else delete meta.alias;});setMode('gates');};
  $('edit-annex').onclick=()=>{zones.gate=selected;zones.room='entry';zones.layout=null;zones.interior.reset();editorRoot.querySelector('[data-tab=zone]').click();};
  $('back-gate').onclick=()=>{selected=zones.gate;editorRoot.querySelector('[data-tab=stage]').click();setMode('gates');};
  $('remove-item').onclick=()=>{const id=selected;if(!/^(pads|fixed)\//.test(id))return;mutate(p=>delete p.items[id]);setMode('items');};
  $('restore-item').onclick=()=>{const id=$('spare-item').value;if(!id)return;mutate(p=>p.items[id]=copy(original.items[id]));selected=id;setMode('items');};
  $('angle').oninput=e=>{$('angle-value').textContent=e.target.value+'°';};
  $('angle').onchange=e=>{if(!plan.items[selected])return;remember(copy(plan));plan.items[selected][2]=+e.target.value;check();};
  $('origin').onclick=()=>{const next=copy(original);next.level=copy(plan.level);next.level.zones=Object.fromEntries(template.exploration.map(g=>[g.id,plan.level.zones[g.id]||copy(original.level.zones[g.id])]));replace(next);};
  $('generate').onclick=()=>{const settings=plan.level.settings;let failure;
    for(let i=0;i<16;i++)try{
      const next=populateTrace(levelTemplate(template,plan),fieldNodes(settings,i),settings.seed+i,undefined,plan.smoothing);next.portals=copy(plan.portals||{});
      next.level=copy(plan.level);if(next.level.lockEquipment)next.items=copy(plan.items);
      const pads=Object.keys(next.items).filter(k=>k.startsWith('pads/'));
      for(const e of next.level.events)for(const k of ['when','target'])if(e[k]?.startsWith('pads/')&&!next.items[e[k]]&&pads.length)e[k]=pads[0];
      validateLevel(next,buildTrace(template,next).scene);replace(next);return;
    }catch(e){failure=e;}message(failure.message,true);};
  $('resize').onclick=()=>mutate(p=>{
    const xs=p.nodes.map(q=>q[0]),ys=p.nodes.map(q=>q[1]),mx=Math.min(...xs),my=Math.min(...ys),w=Math.max(...xs)-mx,h=Math.max(...ys)-my;
    const sx=p.level.settings.width*9/w,sy=p.level.settings.height*9/h,cx=mx+w/2,cy=my+h/2;
    for(const n of p.nodes){n[0]=snap(cx+(n[0]-cx)*sx);n[1]=snap(cy+(n[1]-cy)*sy);for(let i=2;i<n.length;i++)n[i]=snap(n[i]*(i%2?sy:sx));}
    if(!p.level.lockEquipment)for(const n of Object.values(p.items)){n[0]=snap(cx+(n[0]-cx)*sx);n[1]=snap(cy+(n[1]-cy)*sy);}
  });
  for(const k of Object.keys(defaults))$(k).onchange=()=>{if($(k).reportValidity())mutate(p=>p.level.settings[k]=+$(k).value);};
  $('smooth').oninput=()=>$('smooth-value').value=$('smooth').value+' %';
  $('smooth').onchange=()=>mutate(p=>p.smoothing=+$('smooth').value);
  $('lockEquipment').onchange=()=>mutate(p=>p.level.lockEquipment=$('lockEquipment').checked);
  $('workspace').onclick=()=>{workGrid=true;drawWorkspace();const {workWidth:w,workHeight:h}=plan.level.settings;setBox([395-w*4.5,245-h*4.5,w*9,h*9]);};
  $('zones-visible').onclick=()=>{zones.visible=!zones.visible;$('zones-visible').setAttribute('aria-pressed',zones.visible);zones.draw();if(zones.visible)frameParts();else fit();};
  for(const b of editorRoot.querySelectorAll('[data-tab]'))b.onclick=()=>{
    trial.stop();show.picking=false;placing=false;tab=b.dataset.tab;for(const t of editorRoot.querySelectorAll('[data-tab]')){const active=t===b;t.setAttribute('aria-pressed',active);$('tab-'+t.dataset.tab).hidden=!active;}
    $('map-context').hidden=tab==='stage';$('map').setAttribute('aria-describedby',tab==='stage'?'hint':tab==='zone'?'zone-hint':'event-heading');
    editorRoot.querySelector('.panel').scrollTop=0;
    drawWorkspace();zones.tab=tab==='zone';zones.tool='move';zones.sketch=[];zones.sync();show.sync();view(false);zones.draw();if(tab==='zone')frameParts(zones.gate);else fit();};
  $('undo').onclick=undo;$('redo').onclick=()=>travel(redoStack,undoStack);
  $('apply-data').onclick=()=>{try{replace(parsePlan($('plan-data').value,template));$('file-tools').open=false;}catch(e){$('data-error').textContent=e.message;}};
  $('copy-data').onclick=async()=>{try{await navigator.clipboard.writeText($('plan-data').value);$('data-error').textContent='Plan copié.';}
    catch{$('plan-data').focus();$('plan-data').select();$('data-error').textContent='Texte sélectionné. Utilise la commande Copier.';}};
  $('new-path').onclick=()=>{stroke=[];lock();fit();refreshOverlay();updateTools();message('Place le premier point.');};
  $('cancel-path').onclick=()=>{stroke=null;check();};$('close-path').onclick=()=>closeStroke(false);
  $('remove').onclick=deleteSelected;
  editorRoot.addEventListener('keydown',e=>{
    if(e.key==='Escape'&&!pointer){
      if(placing){placing=false;updateTools();return;}
      if(show.picking){show.picking=false;show.sync();return;}
      if(stroke!==null){$('cancel-path').click();return;}
      if(zones.tool!=='move'){zones.tool='move';zones.sketch=[];zones.sync();zones.draw();return;}
    }
    if((e.ctrlKey||e.metaKey)&&!e.altKey&&!e.target.closest?.('input,textarea,select,[contenteditable=true]')&&!trial?.sim&&!pointer&&stroke===null){
      const key=e.key.toLowerCase(),button=key==='y'||(key==='z'&&e.shiftKey)?$('redo'):key==='z'?$('undo'):null;
      if(button){e.preventDefault();button.click();return;}
    }
    if(e.key!=='Delete'||e.repeat||e.defaultPrevented||e.altKey||e.ctrlKey||e.metaKey)return;
    if(e.target.isContentEditable||e.target.closest?.('input,textarea,select'))return;
    if(deleteSelected())e.preventDefault();
  });
  function panMap(drag,e){
    const dx=e.clientX-drag.x,dy=e.clientY-drag.y;
    if(!drag.moved&&Math.hypot(dx,dy)<=drag.slop)return;
    drag.moved=true;fitted=false;map.classList.add('panning');
    const [x,y,w,h]=drag.box;
    map.setAttribute('viewBox',[x-dx/drag.scale,y-dy/drag.scale,w,h].join(' '));
  }
  map.onpointerdown=e=>{
    if(pointer||zones.drag||zones.interior.drag||!e.isPrimary||![0,1].includes(e.button))return;
    const p=position(e),target=e.target;
    map.focus({preventScroll:true});map.setPointerCapture(e.pointerId);
    const gesture={id:e.pointerId,x:e.clientX,y:e.clientY,slop:e.pointerType==='touch'?7:3};
    const camera=tap=>{const v=map.viewBox.baseVal;pointer={...gesture,tap,box:[v.x,v.y,v.width,v.height],scale:map.getScreenCTM().a};};
    if(e.button===1||trial?.sim){camera();return;}
    if(zones.tab){if(!zones.down(e,p))camera(()=>zones.tap(target,p));return;}
    if(tab==='show'){const id=target.closest('[data-event-target]')?.dataset.eventTarget;camera(id?()=>show.pick(id):undefined);return;}
    if(artView){camera();return;}
    if(stroke!==null){stroke.push(p);pointer={id:e.pointerId,stroke:true,start:p,first:stroke.length===1};refreshOverlay();updateTools();return;}
    if(zones.visible&&target.closest('#zone-layer [data-gate]')){
      camera(()=>{const v=map.getAttribute('viewBox');zones.gate=target.closest('[data-gate]').dataset.gate;zones.room='entry';zones.layout=null;zones.interior.reset();
        editorRoot.querySelector('[data-tab=zone]').click();setBox(v.split(' ').map(Number));zones.tap(target,p);});return;
    }
    const id=e.target.getAttribute('data-id');
    if(placing){
      camera(()=>{const before=copy(plan);place(p);placing=false;remember(before);check();});return;
    }
    if(id===null){
      camera(()=>{
        if(!target.classList.contains('trace-edge')){index=-1;refreshOverlay();updateTools();return;}
        if(mode!=='contour')setMode('contour');
        const before=copy(plan);
        try{index=insertAnchor(plan.nodes,p,plan.smoothing);remember(before);check();}
        catch(error){message(error.message,true);}
      });
      return;
    }
    if(id!==null){
      const kind=Object.hasOwn(plan.items,id)?'items':Object.hasOwn(plan.gates,id)?'gates':'contour';
      if(kind!==mode){selected=id;setMode(kind);}
      if(mode==='contour'){
        // On a small screen two hit circles can overlap. Select the nearer visible point.
        let nearest=Infinity;
        plan.nodes.forEach(([x,y],i)=>{
          const d=Math.hypot(x-p[0],y-p[1]);
          if(d<nearest){nearest=d;index=i;}
        });
      }else{selected=id;$('selection').value=id;}
      updateTools();refreshOverlay();
    }
    pointer={...gesture,start:p,before:copy(plan),moved:false};
  };
  map.onpointermove=e=>{
    if(zones?.interior.drag){zones.interior.move(e,localPoint(zones.frame(),position(e)));return;}if(zones?.drag){zones.move(e,position(e));return;}if(!pointer||e.pointerId!==pointer.id)return;
    if(pointer.box){panMap(pointer,e);return;}
    const p=position(e);
    if(pointer.stroke){
      if(Math.hypot(p[0]-stroke.at(-1)[0],p[1]-stroke.at(-1)[1])>4){stroke.push(p);refreshOverlay();}return;
    }
    if(!pointer.moved&&Math.hypot(e.clientX-pointer.x,e.clientY-pointer.y)<=pointer.slop)return;
    if(!pointer.moved){lock();$('seats').textContent='—';message('Placement en cours…');pointer.moved=true;}
    moveTarget(pointer,p);refreshOverlay();if(zones.visible&&mode!=='items')zones.draw();
  };
  map.onpointerup=e=>{
    if(zones.interior.drag?.id===e.pointerId){zones.interior.up(false);return;}if(zones.drag?.id===e.pointerId){zones.up();return;}
    if(pointer?.id!==e.pointerId)return;const drag=pointer;pointer=null;
    if(drag.box){panMap(drag,e);map.classList.remove('panning');if(!drag.moved)drag.tap?.();return;}
    if(drag.stroke){
      if(drag.first&&stroke.length>=6)closeStroke(true);else updateTools();return;
    }
    if(drag.moved){moveTarget(drag,position(e));remember(drag.before);check();}
  };
  map.onlostpointercapture=map.onpointercancel=e=>{if(zones.interior.drag?.id===e.pointerId){zones.interior.up(true);return;}if(zones.drag?.id===e.pointerId){zones.up(true);return;}if(pointer?.id!==e.pointerId)return;const drag=pointer;pointer=null;map.classList.remove('panning');if(drag.moved&&drag.before){plan=drag.before;check();}else updateTools();};
}
async function load(file){
  const r=await fetch(new URL(file,import.meta.url));if(!r.ok)throw Error('Ressource indisponible · '+file);
  return file.endsWith('.json')?r.json():r.text();
}
export async function startLevel(root=document){
  bindRoot(root);map=$('map');layer=$('overlay');drawing=$('trace-drawing');ns=map.namespaceURI;
  const [t,recipe,svg,routeArt]=await Promise.all(['scene.json','arenas/reference.json','arena.svg','annex-routes.json'].map(load));
  template=t;art=svg;preview=createTracePreview(art,t);original=referencePlan(t,recipe);original.smoothing=50;authoredRoutes=routeArt;original.level=initialLevel(t,authoredRoutes);plan=copy(original);
  const host={plan:()=>plan,original:()=>original,routes:()=>authoredRoutes,gates:zoneGates,label:id=>targetLabel(plan,template,id),mutate,notice:text=>message(text,true),frameZone:frameParts,
    frameAnnexTargets:()=>{zones.visible=true;$('zones-visible').setAttribute('aria-pressed','true');zones.draw();frameParts();},
    frameRoom:(id,room)=>{const g=zoneGates().find(d=>d.id===id),n=plan.level.zones[id].nodes.find(n=>n.id===room);if(!g||!n)return;const [x,y]=worldPoint(g,n.x,n.y);setBox([x-111,y-85,222,170]);},
    tryZone:id=>{if(!$('play').disabled)trial.start(id);},showTarget,positionOf:targetPosition,focusTarget:e=>{const p=targetPosition(e.target);if(!p)return;
      if(plan.level.zones[e.target.split('/')[0]]){zones.visible=true;$('zones-visible').setAttribute('aria-pressed','true');zones.draw();}
      setBox([p[0]-140,p[1]-95,280,190]);showTarget(e);},
    finishDrag:(before,cancel)=>{if(cancel){plan=before;check(false);return;}try{validateData(plan);remember(before);check();}catch(e){plan=before;sync();message(e.message,true);}},
    load:p=>{const next=prepared(p);trial?.stop();plan=next;undoStack.length=redoStack.length=0;index=-1;stroke=null;fitted=true;
      zones.visible=false;zones.gate=plan.level.zones['nord-est']?'nord-est':Object.keys(plan.level.zones)[0];zones.room='entry';zones.layout=null;zones.interior.reset();
      $('zones-visible').setAttribute('aria-pressed','false');setMode('contour');editorRoot.querySelector('[data-tab=stage]').click();check(false);},
    simulation:()=>{if(!stadiumNow)throw Error('Corrige le tracé avant de tester.');return new Simulation(plan,stadiumNow.scene,validateLevel(plan,stadiumNow.scene));},
    trialView:active=>{
      if(active)trialCamera={box:map.getAttribute('viewBox'),fitted,artView};
      $('editor').classList.toggle('rehearsing',active);drawWorkspace();view(active||trialCamera?.artView);
      if(active)fit();else if(trialCamera){map.setAttribute('viewBox',trialCamera.box);fitted=trialCamera.fitted;trialCamera=null;refreshOverlay();}
    },follow:actor=>{const b=map.viewBox.baseVal;if(actor.x<b.x+b.width*.12||actor.x>b.x+b.width*.88||actor.y<b.y+b.height*.12||actor.y>b.y+b.height*.88)setBox([actor.x-b.width/2,actor.y-b.height/2,b.width,b.height]);}};
  zones=new ZoneEditor(host);show=new ShowEditor(host);trial=new TrialPlayer(host,zones);library=new LevelLibrary(host);
  bind();fit();setMode('contour');check(false);await library.init();
  return {async openRoute(id,gate,room){if(library.doc.id!==id)await library.open(id);
    if(library.doc.id!==id||!plan.level.zones[gate])return;
    zones.gate=gate;zones.layout=null;zones.room=plan.level.zones[gate].nodes.some(n=>n.id===room)?room:'entry';
    editorRoot.querySelector('[data-tab=zone]').click();if(room)host.frameRoom(gate,zones.room);}};
}
if(document.getElementById('map'))startLevel().catch(error=>message(error.message,true));
