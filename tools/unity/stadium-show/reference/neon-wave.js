// Position is a fraction of a complete physical circuit. Gate openings and
// missing perimeter LEDs occupy their normal distance on that circuit.
const wrap=n=>n-Math.floor(n);
const clamp=n=>Math.max(0,Math.min(1,n));
export const neonDefaults={
  rim:{base:28,shape:'bell',crests:5,span:58,softness:100,period:1.8,duty:45,travelDirection:-1},
  zones:{base:32,shape:'comet',crests:1,span:32,softness:100,period:2,duty:45}
};

function term(c){return {pattern:c.pattern,shape:c.shape,crests:c.crests,weight:1};}
export function blendNeonModes(from,to,t){
  if(!from.modes&&from.pattern===to.pattern&&from.shape===to.shape&&from.crests===to.crests)return;
  const previous=from.modes||[term(from)],modes=previous.map(v=>({...v,weight:v.weight*(1-t)}));
  const same=modes.find(v=>v.pattern===to.pattern&&v.shape===to.shape&&v.crests===to.crests);
  if(same)same.weight+=t;else modes.push({...term(to),weight:t});
  return modes;
}
function crest(delta,shape,span,softness,orientation){
  const half=span*.005;
  // A comet spends more of its width behind its moving peak.
  const skew=shape==='comet'?.62*orientation:0;
  const lag=wrap(delta+half*(1+skew))-half*(1+skew);
  const reach=half*(lag<0?1+skew:1-skew);
  const u=Math.abs(lag)/reach;
  if(u>=1)return 0;
  const edge=(shape==='band'?.38:1)*softness*.01;
  if(edge===0||u<=1-edge)return 1;
  const x=clamp((1-u)/edge);
  return x*x*(3-2*x);
}
function envelope(mode,count,shape,c,clock,station,reduced){
  if(mode==='steady')return 1;
  if(reduced)return mode==='blink'?c.duty/100:.5;
  if(mode==='blink')return clock.beat<c.duty/100?1:0;
  const travel=mode==='travel';
  const delta=travel?(station-clock.turn)*count:-clock.beat;
  return crest(delta,shape,c.span,c.softness,travel?clock.orientation:1);
}
export function neonPower(c,clock,station,reduced=false,accent=0){
  const base=c.base/100,depth=c.depth/100;
  const power=(mode,count,shape)=>{
    if(mode==='steady')return 1;
    const wave=envelope(mode,count,shape,c,clock,station,reduced);
    return base+(1-base)*depth*clamp(wave*(1+accent));
  };
  if(!c.modes)return power(c.pattern,c.crests,c.shape);
  let value=0;for(const m of c.modes)value+=m.weight*power(m.pattern,m.crests,m.shape);
  return value;
}
export class NeonClock{
  constructor(direction){this.turn=0;this.beat=0;this.orientation=direction;}
  advance(dt,turnsPerSecond,direction,period){
    this.turn=wrap(this.turn+dt*turnsPerSecond*direction);
    this.beat=wrap(this.beat+dt/period);
    this.orientation+=(direction-this.orientation)*(1-Math.exp(-dt*5));
  }
}
export function measureCircuit(boundary){
  let length=0;
  const edges=boundary.map(([x,y],i)=>{
    const end=boundary[(i+1)%boundary.length],dx=end[0]-x,dy=end[1]-y,size=Math.hypot(dx,dy);
    const edge={x,y,dx,dy,size,from:length};length+=size;return edge;
  });
  return {length,station(p){
    let best=Infinity,distance=0;
    for(const e of edges){
      if(!e.size)continue;
      const t=clamp(((p.x-e.x)*e.dx+(p.y-e.y)*e.dy)/(e.size*e.size));
      const d=(p.x-e.x-t*e.dx)**2+(p.y-e.y-t*e.dy)**2;
      if(d<best){best=d;distance=e.from+t*e.size;}
    }
    return distance/length;
  }};
}
export function measureTube(el,circuit){
  const length=el.getTotalLength(),first=el.getPointAtLength(0),last=el.getPointAtLength(length);
  const dx=last.x-first.x,dy=last.y-first.y,steps=Math.max(4,Math.ceil(length/1.8));
  const samples=[];let offset=0;
  for(let i=0;i<=steps;i++){
    const p=el.getPointAtLength(i*length/steps);
    offset=Math.max(offset,clamp(((p.x-first.x)*dx+(p.y-first.y)*dy)/(dx*dx+dy*dy)));
    samples.push({x:p.x,y:p.y,offset:i===steps?1:offset,station:circuit.station(p),power:0});
  }
  return {el,first,last,samples,path:new Path2D(el.getAttribute('d')),length,
    xy:el.dataset.xy.split(',').map(Number),angle:Math.atan2(dy,dx)*180/Math.PI};
}
