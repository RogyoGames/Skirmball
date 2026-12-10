import assert from 'node:assert/strict';
import {ballGeometry,ballPlan,canOpenAnnex,courtEquipment} from '../../viewer/frontend/stadium/plan.js';
import {Locker} from '../../viewer/frontend/stadium/match/locker.js';
import {StadiumCourt,toPitch} from '../../viewer/frontend/stadium/match/stadium-court.js';
import {bounds} from '../../viewer/frontend/stadium/match/athlete.js';
import {contains,portalPoint,roomPoint} from '../../viewer/frontend/level/arena-geometry.js';
import {annexLanding,campStripeWidth,courtMarkings,sportClearance,sportPen,sportRailWidth} from '../../viewer/frontend/stadium/zone-markings.js';
import {edgeDistance} from '../../viewer/frontend/level/stadium-layout.js';
import {scoreWaveStation} from '../../viewer/frontend/stadium/show.js';

let count=0;
for(const length of [64,80,100])for(const depth of [36,58])
for(const shoulder of [46,80])for(const end of [34,68])
for(const camp of [6,11])for(const rounding of [16,84]){
  const plan={...ballPlan(),length,depth,shoulder,end,camp,rounding,players:4,goal:9};
  const g=ballGeometry(plan);
  const markings=courtMarkings(g,plan);
  const court=new StadiumCourt(g,plan,()=>{});
  for(const s of g.recovery){
    const pad=s.half+5.1+.75;
    for(let i=0;i<=24;i++){
      const along=pad*(i/12-1);
      for(const [dx,dy] of [[along,pad],[pad,along],[along,-pad],[-pad,along]]){
        const point=toPitch(s.x+dx,s.y+dy),body={...point,vx:0,vy:0};
        assert.ok(point.x>=bounds.left&&point.x<=bounds.right&&point.y>=bounds.top&&point.y<=bounds.bottom);
        court.constrain(body);
        assert.ok(Math.hypot(body.x-point.x,body.y-point.y)<.001,'Walkable perimeter around each recovery station');
      }
    }
  }
  const stripe=markings.campStripe;
  assert.ok(stripe.length>=5 && stripe[0][1]<0 && stripe.at(-1)[1]>0);
  for(const [i,point] of stripe.entries()){
    const reflected=stripe[stripe.length-1-i];
    assert.ok(Math.hypot(point[0]-reflected[0],point[1]+reflected[1])<.001);
    assert.ok(point[0]-campStripeWidth/2>g.goalLine);
    assert.ok(Math.abs(edgeDistance(point,g.border)-(sportRailWidth/2+2+campStripeWidth/2))<.002);
  }
  const endX=g.goalLine-sportPen/2;
  assert.ok(markings.radius>39);
  for(const half of markings.parts.filter(m=>m.kind==='halfway')){
    const tip=Math.abs(Number(half.d.split('V')[1]));
    const gap=tip-markings.radius-sportPen/2;
    assert.ok(gap>3.6&&gap<3.8,'Each half stops half a painted dash short of the circle');
  }
  const flankX=endX;
  for(const [x] of markings.surface)assert.ok(Math.abs(x)<=Math.max(flankX,endX)+.00001,'The goal flanks remain inside the rear rail');
  assert.ok(!markings.parts.some(m=>m.kind==='wing'));
  for(const line of markings.campLines){
    for(const tip of [line[0],line.at(-1)])assert.ok(edgeDistance(tip,g.border)<.01,'Camp line meets the board');
  }
  const perimeterMarks=markings.parts.filter(m=>m.kind==='endLine'||m.kind==='halfway');
  assert.equal(perimeterMarks.length,6);
  for(const mark of perimeterMarks){
    const ledPoints=mark.leds.flatMap(({d})=>{
      const [x,y,a,b]=d.match(/-?[\d.]+/g).map(Number);
      return [[x,y],b===undefined?[x,a]:[a,b]];
    });
    const nearest=Math.min(...ledPoints.map(p=>edgeDistance(p,g.border)));
    const minDistance=sportRailWidth/2+sportPen/2+2;
    const lockerShoulder=mark.kind==='endLine'&&mark.d.split('L').length>2;
    if(lockerShoulder){
      const gate=g.annexes.find(gate=>gate.team===mark.team);
      const [x,y]=ledPoints[0],local=roomPoint(gate,{x,y});
      assert.ok(Math.abs(nearest-sportRailWidth/2)<.002,'Locker paint reaches the inner face of the board');
      const line=markings.campLines[gate.team==='a'?0:1];
      assert.ok(Math.abs(line[0][0]-line[1][0])<.001&&Math.abs(line[0][0]-x)<.002,'The resin and paint end at the same cut');
      assert.ok(local.x<0,'The return meets the wall beside the locker');
    }else{
      assert.ok(Math.abs(nearest-minDistance)<.002,'Paint stops two units before the wall: '+mark.kind);
      assert.ok(nearest-sportPen*3.1/2>sportRailWidth/2,'Even the goal-wave halo clears the wall');
    }
  }
  assert.equal(markings.parts.filter(m=>m.kind==='endLine').length,4);
  for(const sign of [-1,1])for(let n=-89;n<=89;n+=2){
    const angle=n*Math.PI/180,r=plan.goal*4.5+15;
    assert.ok(contains(sign*(endX-r*Math.cos(angle)),r*Math.sin(angle),markings.surface),'The whole goal arc stays in play');
  }
  for(const team of ['a','b']){
    for(const mark of markings.parts.filter(m=>m.kind!=='wing')){
      const stations=mark.leds.map(led=>scoreWaveStation({...led,kind:mark.kind,team:mark.team},team));
      assert.ok(stations.every(t=>t>=0&&t<1));
      assert.ok(Math.max(...stations)-Math.min(...stations)>.025,'The crest travels along '+mark.kind);
      if(mark.kind==='goalArc')assert.equal(mark.leds.map(led=>led.d).join(''),mark.d);
    }
  }
  assert.equal(new Set([...g.robotGates,...g.annexes].map(d=>d.clear)).size,1);
  assert.ok(g.outerHeight===g.h && g.w>g.outerHeight);
  for(const players of [2,4]){
    const room=new Locker(0,players);
    for(let i=1;i<=players;i++)assert.equal(room.stations.filter(s=>s.owner===i).length,2);
  }
  for(const gate of [...g.robotGates,...g.annexes]){
    assert.ok(Math.min(...g.rangeAt(gate.x).map(y=>Math.abs(gate.y-y)))<.02);
    for(const seat of g.stands){
      if(Math.hypot(seat.x-gate.x,seat.y-gate.y)>g.standDepth+50)continue;
      for(const x of [-6.6,6.6])for(const y of [-6.2,6.2]){
        const q=roomPoint(gate,portalPoint(seat,x,y));
        if(q.y>=-(gate.kind==='robot'?g.standDepth:12)&&q.y<=5)assert.ok(Math.abs(q.x)>gate.halfWidth+.5,'An occupied chair clears the gate housing');
      }
    }
    for(const span of g.railSpans){
      assert.ok(span.end>span.start && span.end-span.start<g.rim.total/2);
      for(let s=span.start;s<=span.end;s+=4){
        const q=roomPoint(gate,g.rim.at(s,4));
        if(Math.abs(q.y)<16)assert.ok(Math.abs(q.x)>gate.halfWidth+3.4,'LED and its halo clear the gate');
      }
    }
  }
  for(const gate of g.annexes){
    for(const x of [-annexLanding.halfWidth,0,annexLanding.halfWidth])for(const fraction of [.1,.5,1]){
      const light=portalPoint(gate,x,markings.approachDepth*fraction);
      assert.ok(!contains(light.x,light.y,markings.surface));
      assert.ok(edgeDistance([light.x,light.y],markings.surface)>4.95,'The entire neon approach clears the pitch');
    }
    const front={team:gate.team,...portalPoint(gate,0,10)};
    assert.ok(canOpenAnnex(gate,[front]));

    for(const [x,y] of [[0,-3],[0,20],[gate.clear/2+2,10]]){
      assert.ok(!canOpenAnnex(gate,[{team:gate.team,...portalPoint(gate,x,y)}]));
    }
    assert.ok(!canOpenAnnex(gate,[{...front,team:gate.team==='a'?'b':'a'}]));
  }
  for(const a of g.annexes)assert.ok(g.stands.some(s=>Math.hypot(s.x-a.x,s.y-a.y)<55));
  assert.equal(g.goals[0].x,-g.goals[1].x);
  assert.deepEqual(g.fieldHatches,[]);
  for(const coverArm of [2,3,4]){
    const {covers}=courtEquipment({...plan,withCover:true,coverArm},g);
    assert.equal(covers.length,2);
    for(const [i,p] of covers[0].points.entries()){
      assert.ok(Math.hypot(...p.map((x,j)=>x+covers[1].points[i][j]))<1e-8);
    }
    for(const wall of covers){
      const points=wall.points,mid=points[points.length>>1];
      assert.ok(edgeDistance(mid,[points[0],points.at(-1)])>4,'Cover has a curved shoulder');
      for(let j=1;j<wall.points.length;j++)for(let n=0;n<=12;n++){
        const t=n/12,[a,b]=wall.points[j-1],[u,v]=wall.points[j];
        const x=a+(u-a)*t,y=b+(v-b)*t,radius=(wall.width+2.6)/2;
        assert.ok(contains(x,y,markings.surface)&&edgeDistance([x,y],markings.surface)>radius,'Cover clears paint '+JSON.stringify({x,y,length,depth,camp,shoulder,end,rounding,coverArm}));
        assert.ok(x*y>0);
        for(const gate of [...g.robotGates,...g.annexes]){
          const angle=gate.a*Math.PI/180,tx=Math.cos(angle),ty=Math.sin(angle);
          const dx=x-gate.x,dy=y-gate.y;
          const jamb=Math.max(-gate.clear/2,Math.min(gate.clear/2,dx*tx+dy*ty));
          assert.ok(Math.hypot(dx-jamb*tx,dy-jamb*ty)-radius>=2*9,'Each gate needs a clear approach');
        }
        // Check the physical wall edge, including the round tips and the rim-side route.
        assert.ok(Math.abs(y)-radius>9,'The keeper-to-keeper route remains open');
        assert.ok(Math.abs(x)-radius>=9*4,'Both wings must connect at halfway');
        assert.ok(Math.abs(x)+radius<g.w-sportRailWidth/2);
        assert.ok(edgeDistance([x,y],g.border)-radius-sportRailWidth/2 >=3*9-1e-8,'Clear route behind the cover');
      }
    }
    count++;
  }
}
const matchPlan=ballPlan(),matchCourt=ballGeometry(matchPlan);
const {surface:matchSurface,campLines}=courtMarkings(matchCourt,matchPlan);
const match=new StadiumCourt(matchCourt,matchPlan,()=>{});
assert.ok(matchCourt.recovery.every(s=>s.half===9));
for(const [team,line] of campLines.entries()){
  const [[x,wallY],[,shoulderY]]=line,sign=team?1:-1;
  const y=(wallY+Math.sign(shoulderY-wallY)*sportRailWidth/2+shoulderY)/2;
  const fieldX=x-sign*3,resinX=x+sign*3;
  const field=toPitch(fieldX,y),resin=toPitch(resinX,y);
  assert.ok(contains(fieldX,y,matchSurface)&&!contains(resinX,y,matchSurface));
  assert.ok(!match.protectedAt(field)&&match.protectedAt(resin));
  for(const [from,to] of [[field,resin],[resin,field]]){
    const hit=match.campHit(from,to);
    assert.ok(hit?.team===team&&Math.abs(hit.x-toPitch(x,y).x)<.001,'Shot meets the locker line at the visible cut');
  }
}
for(const gate of matchCourt.annexes){
  for(const x of [-12,0,12]){
    const before=portalPoint(gate,x,annexLanding.depth+10.9);
    const after=portalPoint(gate,x,annexLanding.depth+11.1);
    assert.ok(!contains(before.x,before.y,matchSurface)&&contains(after.x,after.y,matchSurface),
      'The short front of the reference notch follows the doorway');
  }
  // Across this chord the pitch wraps around both sides of the dark resin.
  // A diagonal cut or a single convex corner would also put the middle in play.
  const inside=[-30,0,30].map(x=>{
    const point=portalPoint(gate,x,annexLanding.depth+9);
    return contains(point.x,point.y,matchSurface);
  });
  assert.deepEqual(inside,[true,false,true],'Each annex has its own concave pocket on the match court');
}
assert.equal(ballGeometry(ballPlan()).covers.length,0);
assert.equal(ballPlan({version:1,length:92,withCover:true}).length,92);
assert.equal(ballPlan({version:1,withCover:true}).withCover,false);
assert.equal(ballPlan({version:2,withCover:true}).withCover,true);
assert.equal(ballPlan({version:1,withCover:false}).withCover,false);
assert.equal(ballPlan({version:1,players:3}).players,2);
for(const [span,arm] of [[6,2],[10,3],[12,4]])assert.equal(ballPlan({version:1,coverOffset:span}).coverArm,arm);
assert.equal(ballPlan({version:1,coverOffset:12,coverArm:2}).coverArm,2);
console.log(count+' court layouts passed curved cover, protected camps, gate access, central delivery, station, passing lane and scoring light checks.');
