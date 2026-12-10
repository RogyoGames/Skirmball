import assert from 'node:assert/strict';
import {browser,waitFor} from './cdp.mjs';
import {readFile,writeFile} from 'node:fs/promises';
const id=process.argv[2];if(!/^[a-f0-9-]{36}$/.test(id))throw Error('Temporary space required');
const space=new URL('../../../tmp/'+id+'/',import.meta.url),local=n=>new URL(n,space);
const json=async n=>JSON.parse(await readFile(local(n),'utf8'));
const c=await browser((await json('runtime/browser.json')).port),url=(await json('runtime/fixture-host.json')).url;
const pause=t=>new Promise(r=>setTimeout(r,t));
const r="document.querySelector('.stadium-surface')?.shadowRoot";
async function shot(name){if(!process.argv.includes('--capture'))return;const {data}=await c.send('Page.captureScreenshot',{format:'png'});await writeFile(local(name+'.png'),Buffer.from(data,'base64'));}
async function checkRestart(players,scorer){
 await c.evaluate(`r.querySelector('[data-mode=plan]').click();e('resetPlan').click();
   r.querySelector('[data-players="${players}"]').click();r.querySelector('[data-mode=play]').click();true`);
 await waitFor(c,'testSession.running&&testSession.match?.players.length==='+2*players);
 const score=await c.evaluate(`(async()=>{
   const {Court}=await import('./stadium/match/athlete.js');
   const s=testSession,m=s.match,side=${scorer},sign=side?-1:1;
   cancelAnimationFrame(s.frame);m.scene.pilot=()=>({});s.robots.units=[];s.robots.next=Infinity;
   const team=m.players.filter(p=>p.team===side),opponents=m.players.filter(p=>p.team!==side);
   const [shooter,waiting]=team,[defender,entrant]=opponents;
   const centre={x:420,y:220},radius=s.court.restartRadius;
   const tick=(n,input={})=>{for(let i=0;i<n;i++)s.step(1/120,{x:0,y:0,...input});};
   s.pick(side,1);s.place(shooter,centre);tick(1);
   const neutralOpening=m.ball.owner===shooter.id;
   s.place(shooter,{x:(side?Court.left:Court.right)-sign*120,y:Court.goalTop+20});
   s.place(waiting,centre);s.place(defender,{x:465,y:220});s.place(entrant,{x:420,y:220+radius+.5});
   m.possess(shooter,'start');tick(66,{shot:true,x:sign*.3});tick(105);
   window.restartTest={s,m,waiting,defender,entrant,shooter,tick,centre,radius,spot:[shooter.x,shooter.y]};
   return {goals:m.score[side],free:m.walls.length===0,neutralOpening,phase:m.ball.kind};
 })()`);
 assert.deepEqual(score,{goals:1,free:true,neutralOpening:true,phase:'goal'});
 try{await waitFor(c,"testSession.ws.art.restartPhase==='rising'",12000);}
 catch(error){throw Error(error.message+' '+JSON.stringify(await c.evaluate('testSession.ws.art.goalReplay.liveArrival')));}
 const state=await c.evaluate(`(()=>{
   const {s,m,waiting,defender,entrant,shooter,tick,centre,radius,spot}=restartTest,art=s.ws.art;
   const dist=p=>Math.hypot(p.x-centre.x,p.y-centre.y);
   const leds=()=>getComputedStyle(art.kickoffMount.ball.previousElementSibling.querySelector('circle[pathLength]:last-child')).stroke;
   const ring=()=>getComputedStyle(r.querySelector('.restart-circle')).display!=='none';
   const during={ring:ring(),hue:leds(),team:art.restartTeam};
   s.pick(entrant.team,entrant.number);tick(1,{y:-1,dash:true});
   const first=dist(waiting);let minDash=dist(entrant);
   for(let i=0;i<35;i++){tick(1,{y:-1});minDash=Math.min(minDash,dist(entrant));}
   const displaced=first>0&&first<radius&&dist(waiting)>=radius-.01&&dist(defender)>=radius-.01;
   const held=minDash>=radius-.01&&m.ball.kind==='goal';
   const untouched=Math.hypot(shooter.x-spot[0],shooter.y-spot[1])<.01&&m.players.every(p=>p.health===3);
   tick(120);const ready={ring:ring(),hue:leds(),allowed:m.ball.pickupTeam};
   // Approach through the open circle under normal movement, first with the
   // scoring side, then with the receiving side. A KO after pickup frees it.
   s.pick(waiting.team,waiting.number);s.place(waiting,{x:centre.x-35,y:centre.y});
   for(let i=0;i<160&&waiting.x<centre.x;i++)tick(1,{x:1});
   const missed=dist(waiting)<18&&m.ball.kind==='loose'&&m.ball.pickupTeam===defender.team;
   tick(40,{x:1});s.pick(defender.team,defender.number);
   s.place(defender,{x:centre.x,y:centre.y-35});
   for(let i=0;i<160&&m.ball.owner===null;i++)tick(1,{y:1});
   const received=m.ball.owner===defender.id&&m.ball.pickupTeam==null&&art.restartPhase==='idle'&&!ring();
   defender.health=1;
   m.bolts.push({x:defender.x,y:defender.y,vx:0,vy:0,team:waiting.team,age:0,item:'rifle'});
   tick(1);s.place(waiting,{x:defender.x,y:defender.y});tick(1);
   return {during,displaced,held,untouched,ready,missed,received,regained:m.ball.owner===waiting.id};
 })()`);
 const team=scorer?'a':'b',hue=scorer?'rgb(86, 199, 209)':'rgb(228, 99, 89)';
 assert.deepEqual(state,{during:{ring:true,hue,team},displaced:true,held:true,untouched:true,
   ready:{ring:false,hue,allowed:1-scorer},missed:true,received:true,regained:true});
}
try{
 await c.send('Emulation.setDeviceMetricsOverride',{width:1450,height:880,deviceScaleFactor:1,mobile:false});
 await c.send('Page.navigate',{url:url+'?automation=1#stadium'});
 await waitFor(c,r+"?.getElementById('cycleGate')?.onclick",20000);
 await c.evaluate("globalThis.r="+r+";globalThis.e=id=>r.getElementById(id);e('resetPlan').click();true");
 await pause(450);await shot('stadium-plan');
 assert.deepEqual(await c.evaluate("['robots','annexes','covers','hatches','recovery'].map(n=>r.querySelectorAll('[data-fixture='+n+']').length)"),[4,2,0,0,4]);
 await c.evaluate("r.querySelector('[data-cover=on]').click()");
 await c.evaluate("(async()=>{const {StadiumSession}=await import('./stadium/match/stadium-session.js');const old=StadiumSession.prototype.step;StadiumSession.prototype.step=function(...args){window.testSession=this;return old.apply(this,args);};r.querySelector('[data-mode=play]').click();return true;})()");
 await waitFor(c,'!!window.testSession',15000);
 await pause(380);assert.match(await c.evaluate("e('playerStatus').textContent"),/Terrain/);await shot('stadium-play');
 await c.evaluate("e('visitLocker').click();true");await pause(150);
 const result=await c.evaluate(`(async()=>{const s=testSession,p=s.match.players[s.match.focus],door=s.ws.g.annexes[p.team],a=door.a*Math.PI/180;
 const pad={connected:true,axes:[Math.sin(a),-Math.cos(a),0,0],buttons:Array.from({length:16},()=>({pressed:false,value:0}))};Object.defineProperty(navigator,'getGamepads',{configurable:true,value:()=>[pad]});window.testPad=pad;
 return {near:s.doorNear,from:[p.x,p.y]}})()`);assert.ok(result.from.every(Number.isFinite));
 await waitFor(c,'testSession.match.players[testSession.match.focus].inLocker===true',12000);
 await c.evaluate("testPad.axes=[0,0,0,0]");await pause(150);await shot('stadium-locker');
 assert.match(await c.evaluate("e('playerStatus').textContent"),/Vestiaire/);
 const outcome=await c.evaluate(`(async()=>{
  const s=testSession,m=s.match,p=m.players[0],room=s.rooms[0],pad=testPad;
  cancelAnimationFrame(s.frame);
  const {toPitch}=await import('./stadium/match/stadium-court.js');
  const {Court}=await import('./stadium/match/athlete.js');
  const step=(n,raw={})=>{for(let k=0;k<n;k++)s.step(1/120,{x:0,y:0,...raw});};
  // Place the runner by a station, then buy through the normal gamepad mapping.
  const offer=room.stations[0],wanted=room.item(offer),start=m.time;
  s.place(p,{x:offer.x+29,y:offer.y});pad.buttons[0]={pressed:true,value:1};
  step(1,s.input.sample(p));const credits=p.credits,kit=p.carry.item;
  step(5,s.input.sample(p));pad.buttons[0]={pressed:false,value:0};step(121);
  const concurrent=m.time-start,still=p.credits;
  const away=room.stations.find(t=>t.owner!==p.number);s.place(p,{x:away.x-29,y:away.y});step(1,{use:true});
  const reserved=p.credits===still;
  s.place(p,{x:room.w/2,y:room.h-16});step(4,{y:1});
  const exited=!p.inLocker;m.scene.pilot=()=>({});
  // Each pad is approachable from all four faces. The rival's pad is inert.
  const healing=[];
  for(const node of s.court.g.recovery)for(const [dx,dy] of [[1,0],[-1,0],[0,-1],[0,1]]){
    const who=m.players.find(q=>q.team===node.team);
    s.place(who,toPitch(node.x+dx*(node.half+6),node.y+dy*(node.half+6)));
    who.health=1;who.healElapsed=0;step(129);healing.push(who.health===2);
  }
  const awayNode=s.court.g.recovery.find(q=>q.team!==p.team);
  s.place(p,toPitch(awayNode.x,awayNode.y+awayNode.half+6));p.health=1;step(130);const awayHealth=p.health;
  m.loose(420,220,0,0,0);m.bolts=[];s.robots.units=[];s.robots.next=1e5;
  const rearPassages=[];
  for(const node of s.court.g.recovery){
    const pad=node.half+6.5,x=node.x+Math.sign(node.x)*pad;
    const start=toPitch(x,node.y-pad),end=toPitch(x,node.y+pad);
    s.place(p,start);
    for(let i=0;i<240&&p.y<end.y;i++)step(1,{y:1});
    rearPassages.push(p.y>=end.y&&Math.abs(p.x-end.x)<1&&!p.inLocker);
  }
  const cover=[];
  for(const side of [0,1]){
    const wall=m.walls[0],rail=wall.faces[side].rail;
    const at=rail.at(rail.length*.16);s.place(p,at);step(2);
    step(1,{shot:true});step(1);const anchor=p.cover.anchor;
    for(let i=0;i<320&&p.cover.face;i++){const t=rail.at(p.cover.position);step(1,{x:t.tx,y:t.ty});}
    cover.push(p.cover.face===wall.faces[side]&&p.cover.position>anchor+rail.length*.65);
    p.leaveDefence();
  }
  // Geometry, actual bolt travel, and target selection must agree on each side.
  const checks={};
  for(const [index,goal] of s.court.g.goals.entries()){
    const sign=Math.sign(goal.x),y=s.court.goalHalf+20;
    const field=toPitch(goal.x-sign*8,y),safe=toPitch(goal.x+sign*8,y);
    checks['camp '+index]=!m.protectedAt(field)&&m.protectedAt(safe);
    const gate=s.court.g.annexes[index],rad=gate.a*Math.PI/180;
    const landing=d=>toPitch(gate.x-d*Math.sin(rad),gate.y+d*Math.cos(rad));
    checks['notch '+index]=m.protectedAt(landing(33))&&!m.protectedAt(landing(52))&&!!s.court.campHit(landing(52),landing(33));
    for(const [team,item] of [[0,'rifle'],[1,'rifle'],[-1,'neutral'],[index,'turret'],[1-index,'grenade']]){
      const hit=s.court.campHit(field,safe);
      m.effects=[];m.bolts=[{...field,vx:(safe.x-field.x)*10,vy:0,team,item,age:0,impulse:item==='grenade'}];
      m.projectiles(.1);
      const flash=m.effects.find(e=>e.type==='boundary');
      checks[index+' '+team+' '+item]=m.bolts.length===0&&!!hit&&!!flash&&Math.hypot(flash.x-hit.x,flash.y-hit.y)<.001&&!m.effects.some(e=>e.type==='blast');
    }
    s.place(p,safe);m.bolts=[];checks['disarmed '+index]=m.fire(p)===false&&m.bolts.length===0;
    p.kick={x:0,y:0};m.blast({...field,vx:sign,team:1-p.team});
    checks['splash '+index]=p.kick.x===0&&p.kick.y===0&&!m.canTarget(field,p);
  }
  const wall=m.walls[0],front=wall.faces[0],back=wall.faces[1],viewer=m.players[2];
  s.place(p,back.rail.at(back.rail.length/2));s.place(viewer,front.rail.at(front.rail.length/2));
  p.cover.toggle(p,m.walls,{});
  checks.attached=p.cover.face===back&&m.concealedFrom(viewer,p)&&!m.canTarget(viewer,p);
  // Exercise robot memory and turret targeting independently of match traffic.
  const sandbox=Object.create(m);
  sandbox.players=[p];sandbox.bolts=[];sandbox.effects=[];
  const robots=new s.robots.constructor(s.court.g);
  const position={x:viewer.x,y:viewer.y};
  const robot={p:{...position},goal:position,born:m.time-3,yaw:0,shot:0,hp:3};
  robots.next=Infinity;robots.units=[robot];
  p.cover.leave();robots.step(sandbox,1/120);
  const memory={...robot.lastSeen};
  p.cover.toggle(p,m.walls,{});sandbox.bolts=[];robot.shot=0;
  robots.step(sandbox,1/120);
  checks.robot=memory.x===p.x&&robot.lastSeen.x===memory.x&&robot.lastSeen.y===memory.y&&sandbox.bolts.length===0;
  const turret={x:viewer.x,y:viewer.y,start:position,end:position,age:1,yaw:0,team:viewer.team,cooldown:0};
  sandbox.turrets=[turret];sandbox.updateTurrets(1/120);
  checks.turretHidden=sandbox.bolts.length===0;
  const flank=back.rail.at(back.rail.length+24);
  checks.flank=m.canTarget(flank,p);
  p.cover.position=back.rail.length+22;p.cover.exposure=1;
  checks.peek=m.canTarget(viewer,p);
  sandbox.updateTurrets(1/120);checks.turretPeek=sandbox.bolts.some(b=>b.item==='turret');
  m.possess(p,'pickup');checks.carrier=p.cover.face===null;
  const mate=m.players[1];s.place(p,toPitch(-32,0));s.place(mate,toPitch(15,0));
  m.possess(p,'start');step(50,{pass:true});step(105);
  const received=m.ball.owner===mate.id;
  const gx=Court.right;s.place(p,{x:gx-120,y:Court.goalTop+20});m.possess(p,'start');step(66,{shot:true,x:.3});step(105);
  const goal=m.score[0],target=s.ws.art.goalReplay.liveArrival?.target;
  s.resume();
  return {checks,kit,wanted,credits,still,concurrent,reserved,exited,healing,awayHealth,rearPassages,cover,received,goal,target};
 })()`);
 for(const [key,value] of Object.entries(outcome.checks))assert.ok(value,key);
 assert.equal(outcome.kit,outcome.wanted);assert.equal(outcome.still,outcome.credits);assert.ok(outcome.credits<12);
 assert.ok(outcome.concurrent>1&&outcome.reserved&&outcome.exited);assert.equal(outcome.healing.length,16);
 assert.ok(outcome.healing.every(Boolean),JSON.stringify(outcome));assert.equal(outcome.awayHealth,1);
  assert.deepEqual(outcome.rearPassages,[true,true,true,true],'A moving Challenger clears the rear of every station');
 assert.deepEqual(outcome.cover,[true,true]);assert.ok(outcome.received);assert.equal(outcome.goal,1);assert.ok(outcome.target< -12);
 await waitFor(c,'testSession.pendingRestartTeam==null',12000);
 await c.evaluate("r.querySelector('[data-mode=plan]').click();r.querySelector('[data-players=\"4\"]').click();r.querySelector('[data-mode=play]').click();true");
 await waitFor(c,'testSession.match?.players.length===8');
 assert.deepEqual(await c.evaluate("testSession.rooms.map(r=>r.stations.map(s=>s.owner))"),[[1,1,2,2,3,3,4,4],[1,1,2,2,3,3,4,4]]);
 await c.evaluate("e('pilot').value='7';e('pilot').dispatchEvent(new Event('change'));e('visitLocker').click();true");
 await c.evaluate("const s=testSession,p=s.match.players[7],a=s.ws.g.annexes[1].a*Math.PI/180;testPad.axes=[Math.sin(a),-Math.cos(a),0,0]");
 try{await waitFor(c,'testSession.match.players[7].inLocker===true',6500);}catch(error){throw Error(error.message+' '+JSON.stringify(await c.evaluate("[testSession.match.focus,testSession.match.time,testSession.entryUntil,testSession.doorNear,e('playerStatus').textContent,testSession.match.players[7].x,testSession.match.players[7].y,testPad.axes]")));}await c.evaluate('testPad.axes=[0,0,0,0]');await shot('stadium-locker-4v4');
 await checkRestart(2,0);await checkRestart(4,1);
 assert.deepEqual(c.errors,[]);console.log('Verified both formats, locker access, recovery, optional covers, protected camps, goals at both ends, centre ejection, dash exclusion, team LEDs, reserved pickup and ordinary possession after the first touch.');

}finally{await c.close();}
