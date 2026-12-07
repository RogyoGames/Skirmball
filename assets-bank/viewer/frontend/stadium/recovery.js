const half=10.6,bodyRadius=5.1;
export function recoveryStations(g,plan,goalLine){
  // Reserve a walkable strip on all four faces, including the side by the net.
  const pad=half+bodyRadius+2,halfGoal=plan.goal*4.5;
  const preferred=goalLine+(g.w-goalLine)*.5;
  let best=null,lowest=Infinity;
  for(let x=goalLine+pad;x<=g.w-pad-7;x+=1){
    const ceiling=g.rangeAt(x+pad)[1]-pad-8;
    const floor=x-pad>goalLine+26?pad:halfGoal+pad+4;
    if(ceiling<floor)continue;
    const y=Math.min(ceiling,Math.max(floor,g.rangeAt(x)[1]*.55));
    const cost=Math.abs(x-preferred)+Math.abs(y-(halfGoal+24))*.3;
    if(cost<lowest){lowest=cost;best={x,y};}
  }
  // On a very short and tapered deck the outer face still has priority.
  if(!best){
    const x=goalLine+half+bodyRadius;
    best={x,y:Math.min(g.rangeAt(x+pad)[1]-pad-7,halfGoal+pad+4)};
  }
  return [-1,1].flatMap((side,team)=>[-1,1].map(end=>({x:best.x*side,y:best.y*end,half,team})));
}
export function recoveryContact(p,s){
  const dx=Math.abs(p.x-s.x),dy=Math.abs(p.y-s.y);
  return Math.max(dx,dy)<=s.half+bodyRadius+3 && Math.min(dx,dy)<=s.half+1;
}
export function recoveryCollision(p,s){
  const dx=p.x-s.x,dy=p.y-s.y,ox=s.half+bodyRadius-Math.abs(dx),oy=s.half+bodyRadius-Math.abs(dy);
  if(ox<=0||oy<=0)return null;
  return ox<oy?{x:p.x+(Math.sign(dx)||1)*ox,y:p.y}:{x:p.x,y:p.y+(Math.sign(dy)||1)*oy};
}
