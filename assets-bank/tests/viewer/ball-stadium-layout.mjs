import assert from 'node:assert/strict';
import {ballGeometry,ballPlan,canOpenAnnex,courtEquipment} from '../../viewer/frontend/stadium/plan.js';
import {Locker} from '../../viewer/frontend/stadium/match/locker.js';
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
  for(const [i,wing] of markings.wingPath.slice(1).split('M').entries()){
    const points=wing.split('L');
    assert.equal(Number(points[0].split(' ')[0]),-Number(flankX.toFixed(3)));
    assert.equal(Number(points.at(-1).split(' ')[0]),Number(flankX.toFixed(3)));
    for(const [end,point] of [points[0],points.at(-1)].entries()){
      const ends=markings.parts.filter(m=>m.kind==='endLine'&&m.team===(end?'b':'a'));
      assert.ok(ends.some(m=>m.d.startsWith('M'+point+'V')),'End line joins wing '+i+' at its corner');
    }
  }
  const wings=markings.parts.filter(mark=>mark.kind==='wing');
  for(const mark of wings){
    for(const point of mark.d.matchAll(/[ML](-?[\d.]+) (-?[\d.]+)/g)){
      const gap=edgeDistance([Number(point[1]),Number(point[2])],g.border)-(sportRailWidth+sportPen)/2;
      const x=Math.abs(Number(point[1]));
      assert.ok(gap>=sportClearance-.12,'Rail clearance '+JSON.stringify({gap,point:point[0],length,depth,shoulder,end,camp,rounding}));
      if(x<g.w*.1 && Number(point[1])*Number(point[2])>=0 && Math.abs(g.rangeAt(x)[1]-g.h)<.00001)assert.ok(Math.abs(gap-sportClearance)<.001,'The unbroken straight at midfield follows the rail');
      if(Math.abs(x-flankX)<.00051)assert.ok(gap>sportClearance+.1,'The return curves inside at the end line');
      assert.ok(x<=flankX+.00051);
    }
    const mirror=wings.find(other=>Math.hypot(other.x+mark.x,other.y+mark.y)<.001);
    assert.ok(mirror);
    const position=mark.along/markings.length;
    assert.ok(Math.abs(scoreWaveStation({kind:'wing',position},'a')-
      scoreWaveStation({kind:'wing',position:1-position},'b'))<1e-8);
  }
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
  assert.ok(g.outerHeight>g.h && g.w>g.outerHeight);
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
  assert.deepEqual(g.fieldHatches.slice(0,2),g.goals.map(({team,x})=>({side:team,x:x/2,y:0})));
  const [north,south]=g.fieldHatches.slice(2);
  assert.deepEqual([north.side,south.side],['n','s']);
  assert.ok(north.x===0 && south.x===0 && north.y===-south.y);
  assert.ok(south.y+16.5<g.h && south.y>g.h-3*9,'The wing hatches sit just inside the original sidelines');
  assert.ok(g.goalLine/2>markings.radius+16.5,'The half-field hatches clear the centre circle');
  for(const coverArm of [2,3,4]){
    const {covers}=courtEquipment({...plan,coverArm},g);
    assert.equal(covers.length,4);
    const wings=covers.filter(wall=>wall.kind==='wing');
    assert.deepEqual(wings.map(wall=>wall.points.map(([x,y])=>[Math.sign(x),Math.sign(y)])),[
      [[-1,-1],[-1,-1],[-1,-1]],[[1,1],[1,1],[1,1]]
    ]);
    assert.deepEqual(covers.slice(0,2).map(wall=>wall.annexNumber),g.annexes.map(door=>door.number));
    for(let i=0;i<3;i++){
      assert.ok(Math.hypot(...covers[0].points[i].map((x,j)=>x+covers[1].points[i][j]))<1e-8);
    }
    for(const wall of covers.slice(0,2)){
      const door=g.annexes.find(gate=>gate.number===wall.annexNumber);
      const [tip,elbow,back]=wall.points;
      const lengthFromElbow=([x,y])=>Math.hypot(x-elbow[0],y-elbow[1]);
      assert.ok(Math.abs(lengthFromElbow(tip)-9*coverArm)<1e-8);
      assert.ok(Math.abs(lengthFromElbow(back)-9*coverArm)<1e-8);
      const bearing=door.a*Math.PI/180,tx=Math.cos(bearing),ty=Math.sin(bearing);
      assert.ok(Math.abs((tip[0]-back[0])*ty-(tip[1]-back[1])*tx)<1e-7,'The tips run parallel to their doorway');
      assert.ok((door.x-elbow[0])*ty-(door.y-elbow[1])*tx>0,'The pocket faces its annex');
      for(let j=1;j<wall.points.length;j++)for(let n=0;n<=12;n++){
        const t=n/12,[a,b]=wall.points[j-1],[u,v]=wall.points[j];
        const x=a+(u-a)*t,y=b+(v-b)*t,radius=(wall.width+2.6)/2;
        assert.ok(contains(x,y,markings.surface)&&edgeDistance([x,y],markings.surface)>radius,'Cover clears paint '+JSON.stringify({x,y,length,depth,camp,shoulder,end,rounding,coverArm}));
        assert.ok(x*door.x>0&&y*door.y>0);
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
        assert.ok(edgeDistance([x,y],g.border)-radius-sportRailWidth/2>=4*9-1e-8,'Four metres behind the cover');
      }
    }
    count++;
  }
}
const matchPlan=ballPlan(),matchCourt=ballGeometry(matchPlan);
const matchSurface=courtMarkings(matchCourt,matchPlan).surface;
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
assert.equal(ballGeometry({...ballPlan(),withCover:false}).covers.length,0);
assert.equal(ballPlan({version:1,withCover:false}).withCover,false);
assert.equal(ballPlan({version:1,players:3}).players,2);
for(const [span,arm] of [[6,2],[10,3],[12,4]])assert.equal(ballPlan({version:1,coverOffset:span}).coverArm,arm);
assert.equal(ballPlan({version:1,coverOffset:12,coverArm:2}).coverArm,2);
console.log(count+' court layouts passed equal-arm annex cover, gate access, midfield hatch, station, passing lane and scoring light checks.');
