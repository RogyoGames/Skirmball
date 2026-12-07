import {roomPoint} from './arena-geometry.js';
import {rimPath} from './stadium-layout.js';

export const snap=n=>Math.round(n*1000)/1000;
// Includes the complete 500 m workspace centred at (395, 245), in drawing units.
export const coordinateLimit=3000;
export const validCoordinate=v=>Number.isFinite(v)&&Math.abs(v)<=coordinateLimit;
const mix=(a,b,t)=>[a[0]+(b[0]-a[0])*t,a[1]+(b[1]-a[1])*t];
const dist=(a,b)=>Math.hypot(a[0]-b[0],a[1]-b[1]);
export const areaOf=pts=>pts.reduce((a,p,i)=>{const q=pts[(i+1)%pts.length];return a+p[0]*q[1]-q[0]*p[1];},0)/2;
function closest(p,a,b){
  const x=b[0]-a[0],y=b[1]-a[1],t=Math.max(0,Math.min(1,((p[0]-a[0])*x+(p[1]-a[1])*y)/(x*x+y*y||1)));
  const at=mix(a,b,t);return {t,d:dist(at,p)};
}
export function crossSegments(a,b,c,d){
  const sign=(p,q,r)=>(q[0]-p[0])*(r[1]-p[1])-(q[1]-p[1])*(r[0]-p[0]);
  const s=sign(a,b,c),t=sign(a,b,d),u=sign(c,d,a),v=sign(c,d,b);
  if(s*t<0&&u*v<0)return true;
  return [[s,c,a,b],[t,d,a,b],[u,a,c,d],[v,b,c,d]].some(([val,p,x,y])=>Math.abs(val)<1e-6&&closest(p,x,y).d<1e-6);
}
export function outlineIsSimple(points){
  for(let i=0;i<points.length;i++){
    const a=points[i],b=points[(i+1)%points.length];
    for(let j=i+2;j<points.length;j++){
      if(i===0&&j===points.length-1)continue;
      const c=points[j],d=points[(j+1)%points.length];
      if(Math.max(a[0],b[0])<Math.min(c[0],d[0])||Math.min(a[0],b[0])>Math.max(c[0],d[0])||
         Math.max(a[1],b[1])<Math.min(c[1],d[1])||Math.min(a[1],b[1])>Math.max(c[1],d[1]))continue;
      if(crossSegments(a,b,c,d))return false;
    }
  }
  return true;
}
export function referenceNodes(curves,unit){
  return curves.map((segment,i)=>{
    const anchor=segment[2],incoming=segment[1],outgoing=curves[(i+1)%curves.length][0];
    return [anchor[0],anchor[1],incoming[0]-anchor[0],incoming[1]-anchor[1],outgoing[0]-anchor[0],outgoing[1]-anchor[1]].map(v=>snap(v*unit));
  });
}
export function sampleTrace(nodes,spans,smoothing=50,anchorIndices){
  if(!Array.isArray(nodes)||nodes.length<3||nodes.length>64)throw Error('Le tracé doit comporter de 3 à 64 points.');
  if(!nodes.every(p=>Array.isArray(p)&&(p.length===2||p.length===6)&&p.every(validCoordinate)))throw Error('Coordonnées du tracé invalides.');
  if(nodes.some((p,i)=>dist(p,nodes[(i+1)%nodes.length])<2))throw Error('Deux points du tracé se touchent.');
  const result=[];
  const push=(p,index,t,step)=>{
    const q=p.map(snap);
    if(!result.length||dist(result.at(-1),q)>.01)result.push(q);
    if(spans)spans[result.length-1]={index,t,step};
  };
  const factor=smoothing/50;
  const cubic=nodes.every(p=>p.length===6);
  if(cubic){
    for(let i=0;i<nodes.length;i++){
      const a=nodes[i],b=nodes[(i+1)%nodes.length],c=[a[0]+a[4]*factor,a[1]+a[5]*factor],d=[b[0]+b[2]*factor,b[1]+b[3]*factor];
      const steps=Math.max(4,Math.ceil((dist(a,c)+dist(c,d)+dist(d,b))/4));
      for(let j=0;j<steps;j++){const t=j/steps;push(mix(mix(mix(a,c,t),mix(c,d,t),t),mix(mix(c,d,t),mix(d,b,t),t),t),i,t,1/steps);
        if(anchorIndices&&j===0)anchorIndices.push(result.length-1);}
    }
  }else{
    for(let i=0;i<nodes.length;i++){
      const p=nodes[i],prev=nodes[(i+nodes.length-1)%nodes.length],next=nodes[(i+1)%nodes.length];
      const cut=Math.min(25*factor,dist(p,prev)*.22*factor,dist(p,next)*.22*factor,dist(p,prev)*.48,dist(p,next)*.48);
      const a=mix(p,prev,cut/dist(p,prev)),b=mix(p,next,cut/dist(p,next));
      for(let j=0;j<=6;j++){const t=j/6;push(mix(mix(a,p,t),mix(p,b,t),t),j<3?(i+nodes.length-1)%nodes.length:i);
        if(anchorIndices&&j===3)anchorIndices.push(result.length-1);}
    }
  }
  return result;
}
// A gate belongs to the wall between two anchors while either endpoint is dragged.
// The saved format still uses fractions of the entire rim.
export function measureWalls(nodes,smoothing){
  const indices=[],border=sampleTrace(nodes,undefined,smoothing,indices),rim=rimPath(border);
  const starts=indices.map(i=>rim.stations[i]);
  return {border,rim,stations:[...starts,starts[0]+rim.total]};
}
export function followWalls(gates,before,after){
  const old=before.stations,next=after.stations;
  return Object.fromEntries(Object.entries(gates).map(([id,f])=>{
    let s=f*before.rim.total;
    if(s<old[0])s+=before.rim.total;
    const edge=old.findIndex((_,i)=>s<old[i+1]);
    const i=edge===-1?old.length-2:edge;
    const t=(s-old[i])/(old[i+1]-old[i]);
    const fraction=(next[i]+t*(next[i+1]-next[i]))/after.rim.total;
    return [id,Math.round(fraction*1e8)/1e8%1];
  }));
}
export function insertAnchor(nodes,point,smoothing=50){
  if(nodes.length>=64)throw Error('Le tracé contient déjà 64 points.');
  const factor=smoothing/50,spans=[],border=sampleTrace(nodes,spans,smoothing);
  let distance=Infinity,edge=0,fraction=0;
  border.forEach((p,i)=>{
    const near=closest(point,p,border[(i+1)%border.length]);
    if(near.d<distance){distance=near.d;edge=i;fraction=near.t;}
  });
  const span=spans[edge],i=span.index,a=nodes[i],b=nodes[(i+1)%nodes.length];
  let node=mix(border[edge],border[(edge+1)%border.length],fraction);
  if(Math.min(dist(node,a),dist(node,b))<2)throw Error('Choisis un endroit plus éloigné du point existant.');
  if(a.length===6&&factor>0){
    // Split the actual cubic at the parameter of the clicked span.
    const t=span.t+fraction*span.step,c=[a[0]+a[4]*factor,a[1]+a[5]*factor],d=[b[0]+b[2]*factor,b[1]+b[3]*factor];
    const l=mix(a,c,t),m=mix(c,d,t),r=mix(d,b,t),v=mix(l,m,t),w=mix(m,r,t);
    node=mix(v,w,t);
    a.splice(4,2,snap((l[0]-a[0])/factor),snap((l[1]-a[1])/factor));b.splice(2,2,snap((r[0]-b[0])/factor),snap((r[1]-b[1])/factor));
    node.push((v[0]-node[0])/factor,(v[1]-node[1])/factor,(w[0]-node[0])/factor,(w[1]-node[1])/factor);
  }else if(a.length===6)node.push(0,0,0,0);
  nodes.splice(i+1,0,node.map(snap));return i+1;
}
export function removeAnchor(nodes,i,smoothing=50){
  const factor=smoothing/50;
  if(nodes.length<=3||i<0||i>=nodes.length)return;
  const n=nodes[i];
  if(n.length===6){
    // Two halves of one cubic have tangent lengths in the ratio t : (1-t).
    // Restore the outer handles only when the reconstructed curve matches the split.
    const incoming=Math.hypot(n[2],n[3]),outgoing=Math.hypot(n[4],n[5]);
    if(factor>0&&incoming>.001&&outgoing>.001){
      const t=incoming/(incoming+outgoing),a=nodes[(i+nodes.length-1)%nodes.length],b=nodes[(i+1)%nodes.length];
      const c=[a[0]+a[4]*factor/t,a[1]+a[5]*factor/t],d=[b[0]+b[2]*factor/(1-t),b[1]+b[3]*factor/(1-t)];
      const middle=mix(c,d,t),left=mix(mix(a,c,t),middle,t),right=mix(middle,mix(d,b,t),t);
      if(dist(left,[n[0]+n[2]*factor,n[1]+n[3]*factor])<.025&&dist(right,[n[0]+n[4]*factor,n[1]+n[5]*factor])<.025){
        a.splice(4,2,snap((c[0]-a[0])/factor),snap((c[1]-a[1])/factor));b.splice(2,2,snap((d[0]-b[0])/factor),snap((d[1]-b[1])/factor));
      }
    }
  }
  nodes.splice(i,1);
}
export function traceGeometry(nodes,smoothing=50){
  const border=sampleTrace(nodes,undefined,smoothing);
  if(!outlineIsSimple(border))throw Error('Le contour se croise. Écarte les deux branches.');
  if(areaOf(border)<12000)throw Error('Le terrain est trop étroit pour le stade.');
  return {border,rim:rimPath(border)};
}
export function stationNear(rim,points,p){
  let s=0,d=Infinity;
  points.forEach((a,i)=>{const v=closest(p,a,points[(i+1)%points.length]);if(v.d<d){d=v.d;s=rim.stations[i]+v.t*(rim.stations[i+1]-rim.stations[i]);}});
  return s%rim.total;
}
export function gateAt(rim,fraction,base){
  const s=fraction*rim.total,p=rim.at(s),l=rim.at(s-6),r=rim.at(s+6);
  return {...base,x:p.x,y:p.y,a:Math.atan2(r.y-l.y,r.x-l.x)*180/Math.PI,s};
}
export function courtArc(scene,rim,door){
  const half=(door.clear??4.66*scene.unit)/2;
  const local=s=>roomPoint(door,rim.at(s));
  function jamb(sign){
    let hi=1;
    while(sign*local(door.s+hi*sign).x<half && hi<half*2)hi++;
    if(hi>=half*2)throw Error('Courbe trop serrée pour la porte '+door.name+'.');
    let lo=hi-1;
    for(let i=0;i<18;i++){const m=(lo+hi)/2;if(sign*local(door.s+sign*m).x<half)lo=m;else hi=m;}
    return door.s+sign*hi;
  }
  const left=jamb(-1),right=jamb(1);
  // Join the two physical jambs to the long arc around the playing floor.
  const stations=rim.stations.slice(0,-1).map(s=>s<=right?s+rim.total:s).map(s=>s<=right?s+rim.total:s)
    .filter(s=>s>right+1e-5&&s<left+rim.total-1e-5).sort((a,b)=>a-b);
  const a=local(right),b=local(left);
  if(Math.min(a.y,b.y)<-5.7)throw Error('Le seuil de la porte '+door.name+' dépasse dans le terrain.');
  return [[half/scene.unit,a.y/scene.unit],...stations.map(s=>{const p=local(s);return [p.x/scene.unit,p.y/scene.unit];}),[-half/scene.unit,b.y/scene.unit]];
}
function simplify(points,tolerance){
  if(points.length<=2)return points;
  let idx=0,best=0;
  for(let i=1;i<points.length-1;i++){const d=closest(points[i],points[0],points.at(-1)).d;if(d>best){best=d;idx=i;}}
  if(best<=tolerance)return [points[0],points.at(-1)];
  return [...simplify(points.slice(0,idx+1),tolerance).slice(0,-1),...simplify(points.slice(idx),tolerance)];
}
export function finishStroke(input,freehand,preserve=false){
  let pts=input.filter((p,i)=>!i||dist(input[i-1],p)>.5);
  if(pts.length>2&&dist(pts[0],pts.at(-1))<8)pts=pts.slice(0,-1);
  const xs=pts.map(p=>p[0]),ys=pts.map(p=>p[1]),lo=Math.min(...xs),top=Math.min(...ys);
  const w=Math.max(...xs)-lo,h=Math.max(...ys)-top;
  if(pts.length<3||w<12||h<12)throw Error('Dessine une boucle plus grande ou place au moins trois points.');
  const scale=Math.min(740/w,420/h);
  if(freehand){
    let far=1;for(let i=2;i<pts.length;i++)if(dist(pts[i],pts[0])>dist(pts[far],pts[0]))far=i;
    const tail=[...pts.slice(far),pts[0]],head=pts.slice(0,far+1);
    let tolerance=6/scale;
    do{pts=[...simplify(head,tolerance).slice(0,-1),...simplify(tail,tolerance).slice(0,-1)];tolerance*=1.35;}while(pts.length>48);
  }
  if(areaOf(pts)<0)pts.reverse();
  const nodes=preserve?pts.map(p=>p.map(snap)):pts.map(([x,y])=>[snap(395+(x-lo-w/2)*scale),snap(245+(y-top-h/2)*scale)]);
  traceGeometry(nodes);return nodes;
}
