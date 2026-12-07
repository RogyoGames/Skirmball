import {rimPath} from '../level/stadium-layout.js';

// Nine drawing units per metre. The territory rim covers one metre of the floor.
const unit=9,clearance=.8*unit,cornerRadius=1.5*unit,strokeWidth=.3*unit,pitch=1.8*unit;
const campRadius=unit;
export const rimStrokeWidth=2*unit;
const epsilon=.00001;
const distance=(a,b)=>Math.hypot(b[0]-a[0],b[1]-a[1]);
const xy=p=>p.map(x=>+x.toFixed(5)).join(' ');

function clip(points,signedDistance){
  if(!points.length)return [];
  const result=[];
  let a=points.at(-1),da=signedDistance(a);
  for(const b of points){
    const db=signedDistance(b);
    if((da>=0)!==(db>=0)){
      const t=da/(da-db);
      result.push([a[0]+t*(b[0]-a[0]),a[1]+t*(b[1]-a[1])]);
    }
    if(db>=0)result.push(b);
    a=b;da=db;
  }
  return result;
}

function insideRim(border,inset){
  let polygon=border;
  for(let i=0;i<border.length;i++){
    const a=border[i],b=border[(i+1)%border.length],length=distance(a,b);
    if(length<epsilon)continue;
    const nx=(a[1]-b[1])/length,ny=(b[0]-a[0])/length;
    polygon=clip(polygon,p=>(p[0]-a[0])*nx+(p[1]-a[1])*ny-inset);
  }
  return polygon;
}

// Each upper chain starts and ends on the horizontal centreline. Mirroring
// it supplies the lower half, even when the two camp shoulders are different
// depths from the adjacent zone boundary.
function upperChain(polygon){
  const upper=clip(polygon,p=>-p[1]);
  const points=upper.filter((p,i)=>distance(p,upper[(i+upper.length-1)%upper.length])>epsilon);
  let start=-1;
  for(let i=0;i<points.length;i++){
    if(Math.abs(points[i][1])<epsilon&&(start<0||points[i][0]<points[start][0]))start=i;
  }
  return start<0?[]:points.slice(start).concat(points.slice(0,start));
}

export const sportRailWidth=16, sportPen=1.8, sportClearance=.8*unit;
export const campStripeWidth=3*sportPen;
const coords=(x,y)=>x.toFixed(3)+' '+y.toFixed(3);
const ringPitch=2*Math.PI*9*unit/44;

// The original nine-metre Shutout ring has 44 dashes covering 64% of each
// period. Fit the same physical pitch to each quadrant and split the gap at the axes.
function brokenArc(cx,radius,start,sweep,leds){
  const quadrants=Math.round(Math.abs(sweep)/(Math.PI/2));
  const sections=quadrants*Math.max(1,Math.round(radius*Math.PI/(2*ringPitch)));
  const step=sweep/sections;
  const point=angle=>coords(cx+Math.cos(angle)*radius,Math.sin(angle)*radius);
  let d='';
  for(let i=0;i<sections;i++){
    const a=start+step*(i+.18),b=start+step*(i+.82);
    const dash='M'+point(a)+'A'+radius+' '+radius+' 0 0 '+Number(sweep>0)+' '+point(b);
    leds.push({d:dash,position:(i+.5)/sections});d+=dash;
  }
  return d;
}

// All approach lights are in gate-local coordinates. The surrounding neutral
// floor gives the lit ends a margin before the first painted line.
export const annexLanding={halfWidth:18,depth:36};

function upperTouchline(g,inset,endX,goalHalf){
  const radius=1.35*unit;
  let centres=insideRim(g.baseBorder,inset+radius);
  centres=clip(clip(centres,([x])=>x+endX-radius),([x])=>endX-radius-x);
  const corners=upperChain(centres),chain=[];
  for(let i=1;i<corners.length-1;i++){
    const [x,y]=corners[i],prev=corners[i-1],next=corners[i+1];
    const a=Math.atan2(y-prev[1],x-prev[0])-Math.PI/2;
    const b=Math.atan2(next[1]-y,next[0]-x)-Math.PI/2;
    const turn=Math.atan2(Math.sin(b-a),Math.cos(b-a));
    const steps=Math.max(1,Math.ceil(Math.abs(turn)/.055));
    for(let j=0;j<=steps;j++){
      const angle=a+turn*j/steps,p=[x+radius*Math.cos(angle),y+radius*Math.sin(angle)];
      if(!chain.length||distance(chain.at(-1),p)>epsilon)chain.push(p);
    }
  }

  // Follow the existing rounded touchline and its end-line return. Displace
  // only the stretch alongside the entrance, blending back into the rail.
  const gate=g.annexes.find(g=>g.team==='b'),angle=gate.a*Math.PI/180;
  const tx=Math.cos(angle),ty=Math.sin(angle),depth=annexLanding.depth+11;
  const shoulder=34,flat=annexLanding.halfWidth+2;
  const result=[chain[0]];
  chain.push([endX,-goalHalf]);
  for(let i=1;i<chain.length;i++){
    const a=chain[i-1],b=chain[i],count=Math.max(1,Math.ceil(distance(a,b)/(Math.min(a[0],b[0])<g.w*.4&&Math.max(a[0],b[0])>-g.w*.4?.23:3)));
    for(let j=1;j<=count;j++){
      const x=a[0]+(b[0]-a[0])*j/count,y=a[1]+(b[1]-a[1])*j/count;
      const dx=x-gate.x,dy=y-gate.y,u=dx*tx+dy*ty,v=-dx*ty+dy*tx;
      const t=Math.max(0,Math.min(1,(Math.abs(u)-flat)/shoulder));
      const weight=1-t*t*t*(10+t*(-15+6*t));
      const arcRoom=Math.max(0,Math.hypot(x-(g.goalLine-sportPen/2),y)-goalHalf-15-3);
      const shift=Math.min(weight*Math.max(0,depth-v),arcRoom*Math.min(1,arcRoom/10));
      // The end-line light strip begins the moment the shoulder meets that line.
      if(i===chain.length-1 && shift<epsilon && Math.abs(result.at(-1)[0]-endX)<epsilon)break;
      const point=[x-shift*ty,y+shift*tx];
      if(distance(result.at(-1),point)>epsilon)result.push(point);
      if(i===chain.length-1&&shift<epsilon)break;
    }
  }

  const gap=5,lip=annexLanding.halfWidth+gap;
  const localX=([x,y])=>(x-gate.x)*tx+(y-gate.y)*ty;
  const localY=([x,y])=>-(x-gate.x)*ty+(y-gate.y)*tx;
  // A wide goal on a compact court can shorten one shoulder. Fit the floor
  // lights to the shallowest point of the actual curve across their full width.
  let approachDepth=annexLanding.depth;
  const boundary=[...result,[endX,0]];
  for(let i=1;i<boundary.length;i++){
    const a=boundary[i-1],b=boundary[i],u0=localX(a),u1=localX(b);
    if(Math.min(u0,u1)>lip || Math.max(u0,u1)<-lip)continue;
    const v0=localY(a),v1=localY(b),du=u1-u0;
    for(const u of [Math.max(-lip,Math.min(u0,u1)),Math.min(lip,Math.max(u0,u1))]){
      const v=Math.abs(du)<epsilon?Math.min(v0,v1):v0+(v1-v0)*(u-u0)/du;
      approachDepth=Math.min(approachDepth,v-gap);
    }
  }
  // For the raised wings compute the inner envelope of a disc rolled along
  // the rail. A vertical translation alone narrows the margin on the slopes.
  const rail=g.border.map((p,i)=>[p,g.border[(i+1)%g.border.length]])
    .filter(([a,b])=>a[1]<0&&b[1]<0&&Math.min(a[0],b[0])<g.w*.4+inset&&Math.max(a[0],b[0])>-g.w*.4-inset);
  const chainWithWings=result.map(([x,y])=>{
    if(Math.abs(x)>g.w*.36+inset)return [x,y];
    let edge=-Infinity;
    for(const [a,b] of rail){
      const dx=b[0]-a[0];if(dx<=0||x<a[0]-inset||x>b[0]+inset)continue;
      const slope=(b[1]-a[1])/dx;
      const foot=Math.max(a[0],Math.min(b[0],x+inset*slope/Math.hypot(1,slope)));
      edge=Math.max(edge,a[1]+(foot-a[0])*slope+Math.sqrt(Math.max(0,inset*inset-(x-foot)**2)));
    }
    return [x,Number.isFinite(edge)?edge:y];
  });
  return {chain:chainWithWings,approachDepth};
}

export function courtMarkings(g,plan){
  const inset=sportRailWidth/2+sportClearance+sportPen/2;
  // The outside of the end-line paint meets the front face of each camp.
  const endX=g.goalLine-sportPen/2;
  const {chain:top,approachDepth}=upperTouchline(g,inset,endX,plan.goal*4.5);
  const bottom=top.map(([x,y])=>[-x,-y]).reverse();
  const wings=[top,bottom],surface=[...top,...bottom.slice().reverse()];
  const parts=[];
  let length=0;
  const wingPaths=[];
  function add(kind,d,x,y,extra={}){
    parts.push({kind,d,x,y,station:(x+endX)/(2*endX),...extra});
  }
  function vertical(kind,x,from,to,extra){
    const count=Math.ceil(Math.abs(to-from)/12),step=(to-from)/count,leds=[];
    for(let i=0;i<count;i++)leds.push({d:'M'+coords(x,from+i*step)+'V'+(from+(i+1)*step),position:(i+.5)/count});
    add(kind,'M'+coords(x,from)+'V'+to.toFixed(3),x,(from+to)/2,{...extra,leds});
  }
  function ring(kind,x,r,start,sweep,midX,extra){
    const leds=[];
    add(kind,brokenArc(x,r,start,sweep,leds),midX,0,{...extra,leds});
  }
  for(const [side,chain] of wings.entries()){
    const rim=rimPath(chain);
    length=rim.stations[chain.length-1];
    wingPaths.push('M'+chain.map(([x,y])=>coords(x,y)).join('L'));
    // Only the light is divided into sections. The underlying paint is continuous.
    const count=Math.ceil(length/16);
    let vertex=1;
    for(let i=0;i<count;i++){
      const a=i*length/count,b=(i+1)*length/count,along=(a+b)/2;
      const first=rim.at(a),last=rim.at(b),mid=rim.at(along);
      let d='M'+coords(first.x,first.y);
      while(vertex<chain.length && rim.stations[vertex]<=b){
        if(rim.stations[vertex]>a && rim.stations[vertex]<b)d+='L'+coords(chain[vertex][0],chain[vertex][1]);
        vertex++;
      }
      d+='L'+coords(last.x,last.y);
      add('wing',d,mid.x,mid.y,{along,station:side===0?along/(2*length):1-along/(2*length)});
    }
  }
  const radius=Math.min(g.h*.34,endX*.27,76),outerY=g.outerHeight-inset;
  const halfwayEnd=radius+ringPitch*.32+sportPen/2;
  for(const side of [-1,1]){
    vertical('halfway',0,side*outerY,side*halfwayEnd);
  }
  ring('centre',0,radius,-Math.PI/2,Math.PI*2,0);
  for(const goal of g.goals){
    const sign=Math.sign(goal.x),x=sign*endX,half=plan.goal*4.5,collar=half+15;
    for(const wing of wings){
      const edge=(sign<0?wing[0]:wing.at(-1))[1];
      vertical('endLine',x,edge,Math.sign(edge)*half,{team:goal.team});
    }
    ring('goalArc',x,collar,-Math.PI/2,-sign*Math.PI,x-sign*collar,{team:goal.team});
    vertical('goalLine',x,-half,half,{team:goal.team});
  }
  // Follow the inner face of the rear rail and stop each rounded tip inside the camp.
  const stripeInset=sportRailWidth/2+2+campStripeWidth/2;
  const stripeEnd=Math.max(g.goalLine+sportClearance,Math.abs(g.annexes[0].x)+g.annexes[0].clear/2+campStripeWidth);
  const rear=clip(insideRim(g.baseBorder,stripeInset),p=>p[0]-stripeEnd);
  const upper=upperChain(rear).slice(1);
  const campStripe=[...upper,...upper.slice(0,-1).reverse().map(([x,y])=>[x,-y])];
  return {parts,length,radius,surface,campStripe,approachDepth,wingPath:wingPaths.join('')};
}

function fillet(a,p,b){
  const la=distance(a,p),lb=distance(p,b);
  const ux=(p[0]-a[0])/la,uy=(p[1]-a[1])/la,vx=(b[0]-p[0])/lb,vy=(b[1]-p[1])/lb;
  const turn=Math.atan2(ux*vy-uy*vx,ux*vx+uy*vy);
  if(Math.abs(turn)<epsilon)return null;
  const tangent=Math.tan(Math.abs(turn)/2);
  const trim=Math.min(cornerRadius*tangent,la*.49,lb*.49),r=trim/tangent;
  return {start:[p[0]-trim*ux,p[1]-trim*uy],end:[p[0]+trim*vx,p[1]+trim*vy],r,turn};
}

export function zoneMarkings(border,cuts){
  const widths=cuts.slice(1).map((right,i)=>right-cuts[i]);
  // A one-percent zone may need a smaller gap. Use that same gap everywhere.
  const gap=Math.min(clearance,.36*Math.min(...widths));
  const rims=new Map();
  return widths.map((width,i)=>{
    const pen=Math.min(strokeWidth,width*.14);
    const isCamp=i===0||i===widths.length-1;
    const radius=isCamp?campRadius:0;
    const rimInset=rimStrokeWidth/2+gap+pen/2+radius;
    if(!rims.has(rimInset))rims.set(rimInset,insideRim(border,rimInset));
    // At a divider each neighbour contributes half the clear floor between strokes.
    const left=cuts[i]+(gap+pen)/2+radius,right=cuts[i+1]-(gap+pen)/2-radius;
    const polygon=clip(clip(rims.get(rimInset),p=>p[0]-left),p=>right-p[0]);
    return isCamp?campMarking(polygon,pen):zoneMarking(polygon,pen);
  });
}

// The inset polygon holds the arc centres. Offset its edges back out and
// join their tangents with a one-metre arc, even at an acute camp corner.
function campMarking(centres,pen){
  const points=centres.filter((p,i)=>distance(p,centres[(i+1)%centres.length])>epsilon);
  const sides=points.map((a,i)=>{
    const b=points[(i+1)%points.length],scale=campRadius/distance(a,b);
    const dx=(b[1]-a[1])*scale,dy=(a[0]-b[0])*scale;
    return {start:[a[0]+dx,a[1]+dy],end:[b[0]+dx,b[1]+dy]};
  });
  let d='M'+xy(sides.at(-1).end);
  for(const side of sides)d+='A'+campRadius+' '+campRadius+' 0 0 1 '+xy(side.start)+'L'+xy(side.end);
  return {pen,parts:[{d:d+'Z'}]};
}

function zoneMarking(polygon,pen){
  const chain=upperChain(polygon);
  const corners=[];
  for(let i=1;i<chain.length-1;i++){
    const corner=fillet(chain[i-1],chain[i],chain[i+1]);
    if(corner)corners.push(corner);
  }
  if(!corners.length)return {pen,parts:[]};
  const parts=[];
  function add(d,period,mirror=false){
    // Round caps add one pen width to the visible dash.
    const dash=period*2/3-pen;
    parts.push({d,dash,gap:period-dash,mirror});
  }
  function side(x,endY){
    const span=Math.floor(Math.abs(endY)/pitch)*pitch;
    if(span>0)add('M'+xy([x,-span])+'V'+span,pitch);
    return [x,-span];
  }
  // Anchor both straight dividers to the same dash at y=0. Only the curved
  // end runs adjust their pitch to close a whole number of periods.
  const from=side(chain[0][0],corners[0].start[1]);
  const to=side(chain.at(-1)[0],corners.at(-1).end[1]);
  let d='M'+xy(from),length=0,last=from;
  for(const c of corners){
    const r=+c.r.toFixed(5);
    d+='L'+xy(c.start)+'A'+r+' '+r+' 0 0 '+Number(c.turn>0)+' '+xy(c.end);
    length+=distance(last,c.start)+Math.abs(c.turn)*c.r;last=c.end;
  }
  d+='L'+xy(to);length+=distance(last,to);
  const period=length/Math.max(1,Math.round(length/pitch));
  add(d,period);add(d,period,true);
  return {pen,parts};
}
