import {contains,radians,portalPoint,roomPoint} from './arena-geometry.js';

export const families={ovale:'Vélodrome',triangle:'Triangle',jumelles:'Double lobe',fer:'Fer à cheval'};
const round=n=>Math.round(n*1000)/1000;
const lerp=(a,b,t)=>a.map((v,i)=>v+(b[i]-v)*t);
const length=(a,b)=>Math.hypot(a[0]-b[0],a[1]-b[1]);
const point=(x,y)=>[round(x),round(y)];
const TAU=Math.PI*2;
export function seedNumber(text){
  return /^[1-9]\d{0,5}$/.test(String(text))?Number(text):null;
}
export function random(seed){
  let n=seed;
  return ()=>{n=(n+0x6d2b79f5)>>>0;let v=Math.imul(n^(n>>>15),1|n);
    v^=v+Math.imul(v^(v>>>7),61|v);return ((v^(v>>>14))>>>0)/4294967296;};
}
function footprint(kind,r){
  const half=370+r()*65, height=kind==='ovale'?152+r()*38:220+r()*44;
  const shear=(r()-.5)*.16,waist=.36+r()*.19,notch=.29+r()*.09;
  let knots,trim;
  if(kind==='triangle'){
    knots=[[-.16,-1],[.14,-1],[1,.64],[.90,.96],[-.90,1],[-1,.68]];trim=.26;
  }else if(kind==='fer'){
    knots=[[-1,-1],[1,-1],[1,.98],[notch,.98],[notch,-.19-r()*.15],[-notch,-.24],[-notch,1],[-1,1]];trim=.18;
  }else if(kind==='jumelles'){
    knots=[[-1,-.60],[-.76,-1],[-.38,-.88],[-.16,-waist],[.14,-waist],[.42,-.9],[.76,-1],[1,-.62],
      [1,.60],[.74,1],[.42,.90],[.14,waist],[-.16,waist],[-.43,.88],[-.76,1],[-1,.60]];trim=.29;
  }else{
    knots=[[-.70,-1],[.7,-1],[1,-.48],[1,.50],[.7,1],[-.7,1],[-1,.5],[-1,-.5]];trim=.36;
  }
  const vertices=knots.map(([x,y])=>point(410+half*(x+y*shear+(r()-.5)*.045),265+height*(y+(r()-.5)*.06)));
  const corners=vertices.map((v,i)=>{
    const prev=vertices[(i+vertices.length-1)%vertices.length],next=vertices[(i+1)%vertices.length];
    const distance=Math.min(length(prev,v),length(v,next))*trim;
    return {start:lerp(v,prev,distance/length(prev,v)),end:lerp(v,next,distance/length(v,next))};
  });
  const border=[],edges=[];
  vertices.forEach((v,i)=>{
    const {start,end}=corners[i];
    for(let j=0;j<=8;j++){const t=j/8;border.push(point(...lerp(lerp(start,v,t),lerp(v,end,t),t)));}
    edges.push({index:border.length-1,p:border.at(-1),q:point(...corners[(i+1)%vertices.length].start)});
  });
  return {border,edges};
}
export function rimPath(points){
  const stations=[0];
  for(let i=0;i<points.length;i++)stations.push(stations[i]+length(points[i],points[(i+1)%points.length]));
  const total=stations.at(-1);
  function at(s,out=0){
    s=((s%total)+total)%total;
    let lo=0,hi=points.length;
    while(lo+1<hi){const mid=(lo+hi)>>1;if(stations[mid]<=s)lo=mid;else hi=mid;}
    const p=points[lo],q=points[(lo+1)%points.length],len=stations[lo+1]-stations[lo];
    const dx=(q[0]-p[0])/len,dy=(q[1]-p[1])/len,t=(s-stations[lo])/len;
    return {x:p[0]+(q[0]-p[0])*t+out*dy,y:p[1]+(q[1]-p[1])*t-out*dx,a:Math.atan2(dy,dx)*180/Math.PI};
  }
  return {stations,total,at};
}
function gateSlots(border,edges,rim,r){
  const slots=[];
  for(const {p,q,index} of edges){
    const len=length(p,q),dx=(q[0]-p[0])/len,dy=(q[1]-p[1])/len;
    // The entire court must be behind the sill, including any concave wings.
    const supports=border.every(([x,y])=>-(x-p[0])*dy+(y-p[1])*dx >= -.02);
    const count=Math.floor(len/82)||Number(len>=58);
    for(let j=0;j<count;j++){
      const along=len*(j+.5)/count+(r()-.5)*Math.max(0,Math.min(12,len/count-82));
      const s=rim.stations[index]+along;
      const frame=rim.at(s),space=Math.min(along,len-along,len/count/2);
      const clear=[-34,0,34].every(x=>[-10,-35,-65,-95].every(y=>{
        const v=portalPoint(frame,x,y);return !contains(v.x,v.y,border);
      }));
      if(clear)slots.push({...frame,index,s,supports,space});
    }
  }
  return slots;
}
export function edgeDistance(p,border){
  let best=Infinity;
  for(let i=0;i<border.length;i++){
    const a=border[i],b=border[(i+1)%border.length],dx=b[0]-a[0],dy=b[1]-a[1];
    const t=Math.max(0,Math.min(1,((p[0]-a[0])*dx+(p[1]-a[1])*dy)/(dx*dx+dy*dy)));
    best=Math.min(best,(a[0]+t*dx-p[0])**2+(a[1]+t*dy-p[1])**2);
  }
  return Math.sqrt(best);
}
function rectangle(p,width,front,back){
  return [[-width/2,front],[width/2,front],[width/2,back],[-width/2,back]].map(([x,y])=>toWorld(p,[x,y]));
}
function overlaps(a,b){
  for(const rect of [a,b])for(let i=0;i<2;i++){
    const dx=rect[i+1][0]-rect[i][0],dy=rect[i+1][1]-rect[i][1];
    const project=p=>p[0]*dy-p[1]*dx;
    if(Math.max(...a.map(project))<Math.min(...b.map(project))||
       Math.max(...b.map(project))<Math.min(...a.map(project)))return false;
  }
  return true;
}
function pickGates(template,border,edges,rim,r){
  const slots=gateSlots(border,edges,rim,r);
  function take(cost,allowed=()=>true){
    const candidates=slots.filter(allowed);
    if(!candidates.length)throw Error('Façades trop courtes pour les accès.');
    const best=candidates.reduce((a,b)=>cost(a)<cost(b)?a:b);
    slots.splice(slots.indexOf(best),1);return best;
  }
  const exploration=['nord','nord-est','sud-ouest'].map((id,i)=>{
    const target=[[340,-70],[900,90],[0,550]][i];
    const slot=take(p=>Math.hypot(p.x-target[0],p.y-target[1]),p=>p.supports);
    return {...slot,id,name:template.exploration.find(d=>d.id===id).name,clear:42,floors:{},pickupSetbackM:3.8};
  });
  const doors=[];
  const count=Math.min(slots.length,3+Math.floor(r()*3));
  if(count<3)throw Error('Façades insuffisantes pour les portes de match.');
  for(let i=0;i<count;i++){
    const used=[...exploration,...doors],preference=new Map(slots.map(p=>[p,r()*35]));
    const slot=take(p=>-Math.min(...used.map(d=>Math.hypot(d.x-p.x,d.y-p.y)))-preference.get(p));
    const original=template.doors[i];
    doors.push({...slot,id:original.id,clear:Math.min(original.clear,54+18*Number(slot.space>=40)),tunnel:original.tunnel});
  }
  return {doors,exploration};
}
function toWorld(g,p,unit=1){const v=portalPoint(g,p[0]*unit,p[1]*unit);return point(v.x,v.y);}
function aroundCourt(scene,door){
  if(door.courtArc)return door.courtArc;
  const limit=2.33, result=[[limit,0]];
  for(let i=1;i<=scene.clearFloor.length;i++){
    const [x,y]=scene.clearFloor[(door.index+i)%scene.clearFloor.length];
    const local=roomPoint(door,{x,y});result.push(point(local.x/scene.unit,local.y/scene.unit));
  }
  result.push([-limit,0]);return result;
}
export function connectRoutes(scene,routes,entrance){
  const courts={};
  for(const door of scene.exploration){
    const arc=aroundCourt(scene,door);
    function replaceSill(points){
      const left=points.findIndex(([x,y])=>x===-2.33&&y===entrance.sillY);
      const right=points.findIndex(([x,y])=>x===2.33&&y===entrance.sillY);
      if(left<0||right<0)throw Error('Seuil manquant dans le parcours.');
      if(right===left+1)return [...points.slice(0,right),...arc.toReversed(),...points.slice(right)];
      if(left===right+1)return [...points.slice(0,left),...arc,...points.slice(left)];
      throw Error('Seuil de parcours discontinu.');
    }
    courts[door.id]=replaceSill(entrance.interior);
    for(const route of Object.values(routes)){
      route.floors[door.id]=replaceSill(route.outline).map(p=>toWorld(door,p,scene.unit));
    }
  }
  return {...entrance,courts};
}
export function movePoints(points,from,to){
  return points.map(([x,y,a])=>{
    const v=roomPoint(from,{x,y}),out=toWorld(to,[v.x,v.y]);
    return a===undefined?out:[...out,a+to.a-from.a];
  });
}
export function furnish(scene,template,r){
  const border=scene.boundary,bounds=scene.bounds;
  const circles=[...scene.exploration,...scene.doors].map(d=>{
    const p=portalPoint(d,0,32);return {...p,r:43};
  });
  // Choose physically separated positions in the actual floor. The biggest fixtures claim space first.
  function find(radius,goal){
    let best=null,score=Infinity;
    for(let i=0;i<600;i++){
      const x=bounds[0]+r()*bounds[2],y=bounds[1]+r()*bounds[3];
      const cost=Math.hypot(x-goal[0],y-goal[1]);
      if(cost>=score||!contains(x,y,border)||circles.some(c=>Math.hypot(c.x-x,c.y-y)<radius+c.r+7))continue;
      if(edgeDistance([x,y],border)<radius+9)continue;
      best={x:round(x),y:round(y),r:radius};score=cost;
    }
    if(!best)return null;
    circles.push(best);return best;
  }
  const pose=(p,a)=>({x:p.x,y:p.y,a:round(a)});
  const sites=[...template.sites];
  if(r()>.3)sites.push({...template.sites[1],id:'relais',name:'Relais'});
  const goals=[[410,250],[155,390],[650,155],[530,380]];
  scene.sites=sites.map((site,i)=>{
    const p=find(25,goals[i]);if(!p)throw Error('Socle inaccessible.');
    return {...site,x:p.x,y:p.y,segments:{}};
  });
  scene.objective={...template.objective,x:scene.sites[0].x,y:scene.sites[0].y};
  const ink=find(35,[scene.objective.x,scene.objective.y+55]);
  if(!ink)throw Error('Marquage central sans surface libre.');
  scene.ink={x:ink.x,y:ink.y,a:0};
  const slow=template.slow,p=find(54,[250,265]);
  scene.slow=p?{...slow,...pose(p,(r()-.5)*55)}:null;
  if(p)scene.slow.outline=scene.slow.local.map(v=>toWorld(scene.slow,v));
  scene.pads=[];
  for(const pad of [...template.pads].sort((a,b)=>b.width-a.width)){
    const p=find(Math.hypot(pad.width,pad.height)/2,[pad.x+(r()-.5)*150,pad.y+(r()-.5)*100]);
    if(p)scene.pads.push({...pad,...pose(p,(r()-.5)*90)});
  }
  scene.fixed=[];
  for(const item of template.fixed){
    const radius=Math.max(...item.outline.map(([x,y])=>Math.hypot(x-item.x,y-item.y)));
    const p=find(radius,[item.x+(r()-.5)*180,item.y+(r()-.5)*130]);
    if(p){const target=pose(p,(r()-.5)*180);
      scene.fixed.push({...item,...target,outline:movePoints(item.outline,item,target),emitters:movePoints(item.emitters,item,target)});}
  }
  const spawn=scene.exploration[1]||scene.exploration[0];
  const formation=[[0,35],[-19,27],[19,27],[-19,50],[19,50]];
  scene.actors=template.actors.map((a,i)=>({...a,position:toWorld(spawn,formation[i]),angle:spawn.a}));
  markSiteRings(scene,circles);
}
export function markSiteRings(scene,circles){
  const border=scene.boundary;
  for(const site of scene.sites){
    for(const radius of [9,12]){
      const marks=[],size=radius*scene.unit,count=Math.floor(TAU*size/13);
      for(let i=0;i<count;i++){
        const angle=i*TAU/count,x=site.x+Math.cos(angle)*size,y=site.y+Math.sin(angle)*size;
        if(!contains(x,y,border)||edgeDistance([x,y],border)<7)continue;
        if(circles.some(c=>Math.hypot(c.x-x,c.y-y)<c.r+6))continue;
        marks.push([round(x),round(y),round(angle*180/Math.PI+90)]);
      }
      site.segments[radius]=marks;
    }
  }
}
function assemble(template,seed,choice,attempt){
  const selected=Object.keys(families)[Math.floor(random(seed)()*4)],r=random((seed+Math.imul(attempt,0x9e3779b9))>>>0),kind=choice==='auto'?selected:choice;
  const {border,edges}=footprint(kind,r),rim=rimPath(border);
  const x=border.map(p=>p[0]),y=border.map(p=>p[1]),margin=140;
  const bounds=[Math.floor(Math.min(...x)-margin),Math.floor(Math.min(...y)-margin),
    Math.ceil(Math.max(...x)-Math.min(...x)+2*margin),Math.ceil(Math.max(...y)-Math.min(...y)+2*margin)];
  const scene={...template,bounds,boundary:border,clearFloor:border,...pickGates(template,border,edges,rim,r)};
  furnish(scene,template,r);
  const rows=3+Math.floor(r()*3),hue=Math.floor(r()*4);
  return {seed,kind,...buildStands(scene,rim,r,rows,hue)};
}
export function buildStands(scene,rim,r,rows,hue,attendance=100,reserveRigs=true,placeRow=null){
  const border=scene.boundary;
  const all=[...scene.doors,...scene.exploration];
  const distance=(s,t)=>Math.min(Math.abs(s-t),rim.total-Math.abs(s-t));
  const gatesClear=(s,extra)=>all.every(g=>distance(s,g.s)>g.clear/2+extra);
  const stands=[],occupied=new Map();
  function seatFree(p,shape){
    const col=Math.floor(p.x/18),row=Math.floor(p.y/18);
    for(let i=col-1;i<=col+1;i++)for(let j=row-1;j<=row+1;j++)
      if((occupied.get(i+','+j)||[]).some(other=>overlaps(shape,other)))return false;
    const key=col+','+row;if(!occupied.has(key))occupied.set(key,[]);
    occupied.get(key).push(shape);return true;
  }
  const anchors=[],rigFootprints=[];
  const doorFootprints=all.map(d=>rectangle(d,d.clear+15,d.tunnel?-d.tunnel:-20,10));
  for(const preferred of reserveRigs?[.14,.58,.82,.39]:[]){
    let best=null;
    for(let j=0;j<180;j++){
      const s=(preferred+j/180)%1*rim.total;
      if(!gatesClear(s,62)||anchors.some(a=>distance(s,a.s)<115))continue;
      const p=rim.at(s,rows*15+30);
      if(contains(p.x,p.y,border)||edgeDistance([p.x,p.y],border)<rows*14+18)continue;
      const large=anchors.length<2;
      const footprint=rectangle(p,large?104:20,large?-23:-10,large?23:10);
      if(footprint.some(q=>contains(...q,border))||[...doorFootprints,...rigFootprints].some(other=>overlaps(footprint,other)))continue;
      rigFootprints.push(footprint);best={...p,s};break;
    }
    if(!best)throw Error('Emplacement de régie indisponible.');
    anchors.push(best);
  }
  scene.heads=anchors.slice(2).map(p=>[p.x,p.y]);
  scene.sections=[0,.34,.68].map(t=>{const p=rim.at(t*rim.total,35);return [p.x,p.y];});
  for(const g of scene.exploration)g.seatExclusionDepth=12;
  const rowLength=[];
  for(let row=0;row<rows;row++){
    const offset=21+row*15,points=[];
    // Convex turns add real length to the outer rows.
    for(let i=0;i<border.length;i++){
      const s=rim.stations[i],p=border[i],a=rim.at(s-.005).a*Math.PI/180,b=rim.at(s+.005).a*Math.PI/180;
      const turn=Math.atan2(Math.sin(b-a),Math.cos(b-a)),steps=Math.max(1,Math.ceil(Math.abs(turn)*offset/4));
      for(let j=0;j<=steps;j++){
        const angle=a+turn*j/steps,q=[p[0]+offset*Math.sin(angle),p[1]-offset*Math.cos(angle)];
        if(!points.length||length(points.at(-1),q)>.025)points.push(q);
      }
    }
    const deck=rimPath(points);rowLength.push(deck.total);
    const count=Math.floor(deck.total/14.3),pitch=deck.total/count;
    const stations=placeRow?placeRow(points,deck):Array.from({length:count},(_,j)=>(j+(row%2?.56:.06))*pitch);
    for(const t of stations){
      const p=deck.at(t);
      if(contains(p.x,p.y,border)||edgeDistance([p.x,p.y],border)<offset-2.6)continue;
      if(!placeRow){
        if(all.some(g=>{const q=roomPoint(g,p);return Math.abs(q.x)<g.clear/2+7&&q.y<4&&q.y>-(g.floors?14:Math.max(90,g.tunnel+8));}))continue;
        if(scene.doors.some(g=>{const q=roomPoint(g,p);return Math.abs(q.x-g.clear/2-12)<4&&q.y<0&&q.y>-100;}))continue;
      }
      const shape=rectangle(p,12.4,-5.7,5.7);
      if(rigFootprints.some((rect,index)=>Math.hypot(p.x-anchors[index].x,p.y-anchors[index].y)<75&&overlaps(shape,rect)))continue;
      if(!seatFree(p,shape))continue;
      stands.push({...p,s:t/deck.total*rim.total,row,fan:Math.floor(r()*16),full:r()*100<attendance});
    }
  }
  scene.footlights=[];
  for(let s=35;s<rim.total;s+=143){if(gatesClear(s,15)){const p=rim.at(s,-10);scene.footlights.push({...p,a:p.a+90});}}
  return {scene,rim,stands,rows,hue,anchors,attendance,rowLength};
}

export function makeStadium(template,seed,choice='auto'){
  if(!seedNumber(seed)||!(choice==='auto'||Object.hasOwn(families,choice)))throw Error('Numéro ou forme de stade invalide.');
  let problem;
  for(let attempt=0;attempt<12;attempt++){
    try{return assemble(template,seed,choice,attempt);}catch(error){problem=error;}
  }
  throw problem;
}
