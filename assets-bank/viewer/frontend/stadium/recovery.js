const bodyRadius=5.1;
function stationPosition(g,goalLine,halfGoal,half){
  // The runner can follow a complete square around the housing. Test its
  // outer corner against the curved wall and its inner edge against the net.
  const pad=half+bodyRadius+.75;
  const preferred=goalLine+(g.w-goalLine)*.4;
  let best=null,lowest=Infinity;
  for(let x=goalLine+half+1;x<=g.w-pad-8;x+=.5){
    const ceiling=g.rangeAt(x+pad)[1]-pad-10;
    const floor=x-pad>goalLine+26?pad+1:halfGoal+pad+4;
    if(ceiling<floor)continue;
    const y=Math.min(ceiling,Math.max(floor,g.rangeAt(x)[1]*.55));
    const cost=Math.abs(x-preferred)+Math.abs(y-(halfGoal+24))*.3;
    if(cost<lowest){lowest=cost;best={x,y,half};}
  }
  return best;
}
export function recoveryStations(g,plan,goalLine){
  // Use the two-metre housing wherever it fits. On the editor's narrowest
  // decks, keep the same passage before choosing a smaller housing.
  for(let half=9;half>0;half-=.5){
    const site=stationPosition(g,goalLine,plan.goal*4.5,half);
    if(site)return [-1,1].flatMap((side,team)=>[-1,1].map(end=>({x:site.x*side,y:site.y*end,half,team})));
  }
  throw Error('Recovery stations require a walkable camp deck');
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
