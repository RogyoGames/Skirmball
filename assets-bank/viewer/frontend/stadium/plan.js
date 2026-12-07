import {recoveryStations} from './recovery.js';
import {sportRailWidth} from './zone-markings.js';
// All drawing coordinates use the Level Editor's nine units per metre.
import {buildStands, random, rimPath} from '../level/stadium-layout.js';
import {roomPoint} from '../level/arena-geometry.js';

export const territories = ['Camp A', 'Avant-poste A', 'Milieu', 'Avant-poste B', 'Camp B'];
export const teams = {a:'#6fe0ed', b:'#ffa172', neutral:'#ffecc8'};
export const campPaint={a:'#56c7d1',b:'#e46359'};
export const controls = {
  length:['Longueur',60,106,82,'m'], depth:['Largeur',38,70,54,'m'],
  shoulder:['Épaules',32,72,49,'%'], end:['Fond de camp',20,60,37,'%'],
  rounding:['Arrondi',10,85,58,'%'], rows:['Rangées',2,5,4,''],
  camp:['Profondeur de chaque camp',11,23,17,'%']
};
export const initialPlan = () => ({
  ...Object.fromEntries(Object.entries(controls).map(([id,c])=>[id,c[3]])),
  origins:territories.map(()=>[.5,.5]),outposts:[1/3,1/3]
});
export const clamp=(n,lo,hi)=>Math.max(lo,Math.min(hi,n));
export function readPlan(raw) {
  const plan=initialPlan();
  if (!raw || raw.version!==1) return plan;
  for (const [id,[,lo,hi]] of Object.entries(controls)) {
    if (Number.isFinite(raw[id])) plan[id]=clamp(Math.round(raw[id]),lo,hi);
  }
  if (Array.isArray(raw.origins)) raw.origins.slice(0,5).forEach((p,i)=>{
    if (Array.isArray(p)&&p.length===2&&p.every(Number.isFinite)) plan.origins[i]=p.map(v=>clamp(v,.08,.92));
  });
  if(Array.isArray(raw.outposts)&&raw.outposts.length===2&&raw.outposts.every(s=>Number.isFinite(s)&&s>=.01-1e-10)&&raw.outposts[0]+raw.outposts[1]<=.99+1e-10){
    plan.outposts=[...raw.outposts];
  }
  return plan;
}
// Integrate the upper half of the symmetric floor as linear trapezoids. The
// profile comes from the same rounded polygon as the rendered playing field.
function floorAreas(border,w,h){
  const profile=[[0,h],...border.filter(([x,y])=>x>0&&y<0).map(([x,y])=>[x,-y])];
  const strips=[];
  let halfArea=0;
  for(let i=1;i<profile.length;i++){
    const [left,a]=profile[i-1],[right,b]=profile[i];
    if(right<=left)continue;
    strips.push({left,right,a,b,before:halfArea});
    halfArea+=(right-left)*(a+b);
  }
  function areaLeftOf(x){
    const distance=Math.min(w,Math.abs(x));
    const strip=strips.find(s=>distance<=s.right);
    if(!strip)return x<0?0:2*halfArea;
    const dx=distance-strip.left,height=strip.a+dx*(strip.b-strip.a)/(strip.right-strip.left);
    return halfArea+Math.sign(x)*(strip.before+dx*(strip.a+height));
  }
  function cutForArea(target){
    let left=-w,right=w;
    for(let i=0;i<45;i++){
      const mid=(left+right)/2;
      if(areaLeftOf(mid)<target)left=mid;else right=mid;
    }
    return (left+right)/2;
  }
  return {total:2*halfArea,areaLeftOf,cutForArea};
}

export function partitionZones(plan,w,floor){
  const campLine=w*(1-2*plan.camp/100),campArea=floor.areaLeftOf(-campLine);
  const available=floor.total-2*campArea,[a,b]=plan.outposts;
  const cuts=[-w,-campLine,floor.cutForArea(campArea+available*a),-floor.cutForArea(campArea+available*b),campLine,w];
  return {cuts,campArea,available,areas:[a*available,(1-a-b)*available,b*available]};
}

function outline(plan) {
  const w=plan.length*4.5, h=plan.depth*4.5, shoulder=w*plan.shoulder/100, end=h*plan.end/100;
  const vertices=[[-shoulder,-h],[shoulder,-h],[w,-end],[w,end],[shoulder,h],[-shoulder,h],[-w,end],[-w,-end]];
  const border=[];
  for (let i=0;i<vertices.length;i++) {
    const p=vertices[i], a=vertices[(i+7)%8], b=vertices[(i+1)%8];
    const la=Math.hypot(a[0]-p[0],a[1]-p[1]), lb=Math.hypot(b[0]-p[0],b[1]-p[1]);
    const trim=Math.min(la,lb)*plan.rounding/200;
    const corner=(point,dist)=>point.map((v,k)=>p[k]+(v-p[k])*trim/dist);
    const start=corner(a,la),finish=corner(b,lb);
    for(let n=0;n<=12;n++){
      const t=n/12, u=1-t;
      border.push(p.map((v,k)=>u*u*start[k]+2*u*t*v+t*t*finish[k]));
    }
  }
  const rim=rimPath(border);
  function rangeAt(x) {
    const hits=[];
    border.forEach((p,i)=>{
      const q=border[(i+1)%border.length];
      if ((p[0]<=x&&x<q[0])||(q[0]<=x&&x<p[0])) hits.push(p[1]+(q[1]-p[1])*(x-p[0])/(q[0]-p[0]));
    });
    return hits.length?[Math.min(...hits),Math.max(...hits)]:[-end,end];
  }
  return {w,h,end,shoulder,rim,border,rangeAt};
}

export function geometry(plan) {
  const outlineData=outline(plan), {w,h,border,rim}=outlineData;
  const {stands}=buildStands({boundary:border,doors:[],exploration:[]},rim,random(781),plan.rows,0,96,false);
  const floor=floorAreas(border,w,h);
  return {...outlineData,stands,floor,...partitionZones(plan,w,floor)};
}
export function originAt(g,plan,i) {
  const [u,v]=plan.origins[i], x=g.cuts[i]+u*(g.cuts[i+1]-g.cuts[i]), [top,bottom]=g.rangeAt(x);
  return {x,y:top+v*(bottom-top)};
}


export const courtControls = {
  length:['Longueur du stade',64,100,80,'m'], depth:['Largeur du stade',36,58,44,'m'],
  shoulder:['Longueur des lignes droites',46,80,68,'%'], end:['Largeur des fonds',34,68,52,'%'],
  rounding:['Arrondi des virages',16,84,66,'%'], rows:['Rangées de gradins',2,5,4,''],
  wingDepth:['Profondeur des ailes',5,12,9,'m'], wingAngle:['Angle des flancs',60,87,84,'°'],
  camp:['Profondeur derrière les cages',6,11,8,'m'], goal:['Ouverture des cages',5,9,7,'m'],
  coverArm:['Longueur de chaque branche',2,4,3,'m']
};
export function ballPlan(raw) {
  const saved=raw?.version===1?raw:{};
  const plan={players:saved.players===4?4:2,withCover:saved.withCover!==false};
  for(const [key,[,lo,hi,base]] of Object.entries(courtControls)){
    plan[key]=Number.isFinite(saved[key])?clamp(Math.round(saved[key]),lo,hi):base;
  }
  if(!Number.isFinite(saved.coverArm)&&Number.isFinite(saved.coverOffset)){
    // Older drafts specified a 6–12 m span across an entire wing barricade.
    plan.coverArm=clamp(Math.round(saved.coverOffset/3),2,4);
  }
  return plan;
}

// Keep gate mouths tangent to the actual curve as the designer changes its outline.
function gateAt(g,x,top,kind,number,y=g.rangeAt(x)[top?0:1]){
  let nearest=Infinity,station=0;
  g.border.forEach(([ax,ay],i)=>{
    const [bx,by]=g.border[(i+1)%g.border.length],dx=bx-ax,dy=by-ay;
    const t=clamp(((x-ax)*dx+(y-ay)*dy)/(dx*dx+dy*dy),0,1);
    const error=Math.hypot(ax+t*dx-x,ay+t*dy-y);
    if(error<nearest){nearest=error;station=g.rim.stations[i]+t*Math.hypot(dx,dy);}
  });
  const robot=kind==='robot';
  const clear=36,scale=clear/(robot?54:42);
  return {...g.rim.at(station),s:station,kind,number,clear,scale,
    team:robot?null:(x<0?'a':'b'),halfWidth:(robot?35.6:32)*scale,
    tunnel:robot?g.standDepth:12};
}

// Intersect the actual row or rail with each side of the gate frame. The
// forward-facing crossing picks the local side of the closed stadium outline.
function freeGateSpans(points,rim,gates,clearance){
  const gaps=gates.map(gate=>{
    const angle=gate.a*Math.PI/180,tx=Math.cos(angle),ty=Math.sin(angle);
    const along=points.map(([x,y])=>(x-gate.x)*tx+(y-gate.y)*ty);
    function crossing(target){
      let best=Infinity,station;
      for(let i=0;i<points.length;i++){
        const a=along[i],b=along[(i+1)%points.length];
        if(a<=target&&target<b){
          const t=(target-a)/(b-a),p=points[i],q=points[(i+1)%points.length];
          const distance=Math.hypot(p[0]+t*(q[0]-p[0])-gate.x,p[1]+t*(q[1]-p[1])-gate.y);
          if(distance<best){best=distance;station=rim.stations[i]+t*(rim.stations[i+1]-rim.stations[i]);}
        }
      }
      if(station!==undefined)return station;
      throw Error('Gate frame lies outside the stadium outline');
    }
    const radius=gate.halfWidth+clearance;
    return {gate,start:crossing(-radius),end:crossing(radius)};
  }).sort((a,b)=>a.start-b.start);
  return gaps.map(({end,gate},i)=>{
    const next=gaps[(i+1)%gaps.length];
    return {start:end,end:next.start>end?next.start:next.start+rim.total,fromGate:gate,toGate:next.gate};
  });
}

function stadiumRowStations(points,rim,gates,annexes){
  const stations=[];
  // Half the diagonal of an occupied seat, plus a clear strip beside the tunnel.
  for(const {start,end} of freeGateSpans(points,rim,gates,10.5)){
    const length=end-start,intervals=Math.floor(length/14.3);
    if(!intervals){stations.push((start+end)/2);continue;}
    for(let i=0;i<=intervals;i++)stations.push(start+i*length/intervals);
  }
  // The roof carries seats. At a sharp bend its shallow, straight lintel
  // can still reach a corner of a rotated chair in the first row.
  return stations.filter(s=>{
    const chair=rim.at(s);
    return annexes.every(gate=>{
      const local=roomPoint(gate,chair);
      const angle=(chair.a-gate.a)*Math.PI/180,cos=Math.abs(Math.cos(angle)),sin=Math.abs(Math.sin(angle));
      const halfX=6.6*cos+6.2*sin,halfY=6.6*sin+6.2*cos;
      return local.y+halfY < -13 || local.y-halfY > 5 || Math.abs(local.x)-halfX > gate.halfWidth+1;
    });
  });
}

export function canOpenAnnex(gate,players){
  return players.some(player=>{
    if(player.team!==gate.team)return false;
    const local=roomPoint(gate,player);
    return Math.abs(local.x)<=gate.clear/2 && local.y>=0 && local.y<=18;
  });
}

export function ballGeometry(plan){
  const g=outline(plan),{w,h}=g;
  g.baseBorder=g.border;
  // Ease the sideline out towards the central robot tunnels. All four tiers
  // follow the same contour, including the concave shoulders of each wing.
  const rise=Math.min(plan.wingDepth*9,w*.97-h),angle=plan.wingAngle*Math.PI/180;
  const radius=Math.min(15,rise*.23),flat=w*.205,arc=radius*Math.sin(angle);
  const lip=radius*(1-Math.cos(angle)),run=(rise-2*lip)/Math.tan(angle),edge=flat+2*arc+run;
  g.wingRise=x=>{
    const d=Math.abs(x)-flat;
    if(d<=0)return rise;
    if(d<arc)return rise-radius+Math.sqrt(Math.max(0,radius*radius-d*d));
    if(d<arc+run)return rise-lip-(d-arc)*Math.tan(angle);
    const tail=edge-Math.abs(x);
    return tail<=0?0:radius-Math.sqrt(Math.max(0,radius*radius-tail*tail));
  };
  const sections=[0];
  for(let i=0;i<=18;i++){
    const dx=radius*Math.sin(angle*i/18);
    sections.push(flat+dx,edge-dx);
  }
  const cornerSamples=[...new Set(sections.flatMap(x=>[-x,x]))];
  const oldRange=g.rangeAt;
  g.rangeAt=x=>{const [top,bottom]=oldRange(x),rise=g.wingRise(x);return [top-rise,bottom+rise];};
  g.border=g.baseBorder.flatMap((p,i)=>{
    const q=g.baseBorder[(i+1)%g.baseBorder.length];
    const dx=q[0]-p[0];
    const fractions=[0,...cornerSamples.filter(x=>(x-p[0])*(x-q[0])<0).map(x=>(x-p[0])/dx)].sort((a,b)=>a-b);
    return fractions.map(t=>{
      const x=p[0]+dx*t,y=p[1]+(q[1]-p[1])*t;
      return [x,y+Math.sign(y)*g.wingRise(x)];
    });
  });
  g.rim=rimPath(g.border);g.outerHeight=h+g.wingRise(0);
  g.standDepth=21+15*(plan.rows-1)+8;
  const robotGates=[[-.71,true],[0,true],[.71,false],[0,false]]
    .map(([u,top],i)=>gateAt(g,u*w,top,'robot',i+1));
  const annexes=[gateAt(g,-.77*w,false,'annex',1),gateAt(g,.77*w,true,'annex',2)];
  // The annex roof carries seating. Only the shallow portal mouth occupies a row.
  const scene={boundary:g.border,doors:robotGates,exploration:annexes.map(gate=>({...gate,floors:1}))};
  const {stands}=buildStands(scene,g.rim,random(781),plan.rows,0,96,false,
    (points,row)=>stadiumRowStations(points,row,robotGates,annexes));
  const railSpans=freeGateSpans(g.border,g.rim,[...robotGates,...annexes],6);
  const layout={...g,stands,robotGates,annexes,railSpans};
  return {...layout,...courtEquipment(plan,layout)};
}

function annexCover(g,door,goalLine,armMetres){
  const width=11,capRadius=(width+2.6)/2,arm=armMetres*9;
  const side=Math.sign(door.x),wing=Math.sign(door.y),angle=door.a*Math.PI/180;
  const ux=Math.abs(Math.sin(angle)),uy=Math.abs(Math.cos(angle));
  const halfAngle=55*Math.PI/180,forward=arm*Math.cos(halfAngle),lateral=arm*Math.sin(halfAngle);
  const offsets=[
    [ux*forward-uy*lateral,uy*forward+ux*lateral],[0,0],
    [ux*forward+uy*lateral,uy*forward-ux*lateral]
  ];
  // Face the opening squarely. Reserve a passage behind both tips and the
  // central passing lane before fitting the wall along a tapered end.
  const clearance=4*9+sportRailWidth/2+capRadius;
  const ys=offsets.map(p=>p[1]),xs=offsets.map(p=>p[0]);
  const laneEdge=g.h/3+capRadius-Math.min(...ys);
  const y=clamp(Math.abs(door.y)-(clearance+forward)*uy,laneEdge,g.h-clearance-Math.max(...ys));
  let x=Math.min(Math.abs(door.x)-(clearance+forward)*ux,goalLine-capRadius-10-Math.max(...xs));
  for(let i=0;i<g.baseBorder.length;i++){
    const [ax,ay]=g.baseBorder[i],[bx,by]=g.baseBorder[(i+1)%g.baseBorder.length];
    const dx=bx-ax,dy=by-ay;
    if(dy<=.00001||dx>.00001)continue;
    const length=Math.hypot(dx,dy),nx=dy/length,ny=-dx/length;
    const tip=Math.max(...offsets.map(([ox,oy])=>nx*ox+ny*oy));
    x=Math.min(x,ax+(ny*(ay-y)-clearance-tip)/nx);
  }
  // Bring the whole cover 2 m towards midfield. On a narrow pitch the
  // inward move follows the edge of the reserved central passing lane.
  const step=2*9,fraction=step/Math.hypot(x,y);
  const shiftY=Math.min(y*fraction,Math.max(0,y-laneEdge));
  const elbowX=x-Math.sqrt(step*step-shiftY*shiftY),elbowY=y-shiftY;
  return {kind:'annex',annexNumber:door.number,width,points:offsets.map(([ox,oy])=>[side*(elbowX+ox),wing*(elbowY+oy)])};
}

export function courtEquipment(plan,g){
  const {w}=g;
  const goalLine=w-9*plan.camp;
  const goals=[{x:-goalLine,y:0,a:180,team:'a'},{x:goalLine,y:0,a:0,team:'b'}];

  const fieldHatches=goals.map(goal=>({side:goal.team,x:goal.x/2,y:0}));
  const covers=plan.withCover?g.annexes.map(door=>annexCover(g,door,goalLine,plan.coverArm)):[];
  for(const direction of [-1,1]){
    // Measure from the original sideline so a deeper robot tunnel leaves the hatch at its mouth.
    fieldHatches.push({side:direction<0?'n':'s',x:0,y:direction*(g.h-2.5*9)});
  }
  if(plan.withCover)for(const side of [-1,1]){
    const x=w*.305,y=g.h*.64,length=plan.coverArm*10;
    covers.push({kind:'wing',width:10,points:[
      [side*x,side*(y+length*.73)],[side*x,side*(y-length*.45)],
      [side*(x+length*.58),side*(y-length*.92)]
    ]});
  }
  return {goalLine,goals,covers,fieldHatches,recovery:recoveryStations(g,plan,goalLine)};
}
