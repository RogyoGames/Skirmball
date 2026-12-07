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
try{
 await c.send('Emulation.setDeviceMetricsOverride',{width:1450,height:880,deviceScaleFactor:1,mobile:false});
 await c.send('Page.navigate',{url:url+'?automation=1#stadium'});
 await waitFor(c,r+"?.getElementById('cycleGate')?.onclick",20000);
 await c.evaluate("globalThis.r="+r+";globalThis.e=id=>r.getElementById(id);e('resetPlan').click();true");
 await pause(450);await shot('cross-plan');
 assert.deepEqual(await c.evaluate("['robots','annexes','covers','hatches','recovery'].map(n=>r.querySelectorAll('[data-fixture='+n+']').length)"),[4,2,4,4,4]);
 await c.evaluate("(async()=>{const {StadiumSession}=await import('./stadium/match/stadium-session.js');const old=StadiumSession.prototype.step;StadiumSession.prototype.step=function(...args){window.testSession=this;return old.apply(this,args);};r.querySelector('[data-mode=play]').click();return true;})()");
 await waitFor(c,'!!window.testSession',15000);
 await pause(380);assert.match(await c.evaluate("e('playerStatus').textContent"),/Terrain/);await shot('cross-play');
 await c.evaluate("e('visitLocker').click();true");await pause(150);
 const result=await c.evaluate(`(async()=>{const s=testSession,p=s.match.players[s.match.focus],door=s.ws.g.annexes[p.team],a=door.a*Math.PI/180;
 const pad={connected:true,axes:[Math.sin(a),-Math.cos(a),0,0],buttons:Array.from({length:16},()=>({pressed:false,value:0}))};Object.defineProperty(navigator,'getGamepads',{configurable:true,value:()=>[pad]});window.testPad=pad;
 return {near:s.doorNear,from:[p.x,p.y]}})()`);assert.ok(result.from.every(Number.isFinite));
 await waitFor(c,'testSession.match.players[testSession.match.focus].inLocker===true',12000);
 await c.evaluate("testPad.axes=[0,0,0,0]");await pause(150);await shot('cross-locker');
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
  const cover=[];
  for(const side of [0,1]){
    const wall=m.walls[2],rail=wall.faces[side].rail;
    const at=rail.at(rail.length*.16);s.place(p,at);step(2);
    step(1,{shot:true});step(1);const anchor=p.cover.anchor;
    for(let i=0;i<320&&p.cover.face;i++){const t=rail.at(p.cover.position);step(1,{x:t.tx,y:t.ty});}
    cover.push(p.cover.face===wall.faces[side]&&p.cover.position>anchor+rail.length*.65);
    p.leaveDefence();
  }
  const mate=m.players[1];s.place(p,toPitch(-32,0));s.place(mate,toPitch(15,0));
  m.possess(p,'start');step(50,{pass:true});step(105);
  const received=m.ball.owner===mate.id;
  const gx=Court.right;s.place(p,{x:gx-120,y:Court.goalTop+20});m.possess(p,'start');step(66,{shot:true,x:.3});step(105);
  const goal=m.score[0],target=s.ws.art.goalReplay.liveArrival?.target;
  s.resume();
  return {kit,wanted,credits,still,concurrent,reserved,exited,healing,awayHealth,cover,received,goal,target};
 })()`);
 assert.equal(outcome.kit,outcome.wanted);assert.equal(outcome.still,outcome.credits);assert.ok(outcome.credits<12);
 assert.ok(outcome.concurrent>1&&outcome.reserved&&outcome.exited);assert.equal(outcome.healing.length,16);
 assert.ok(outcome.healing.every(Boolean),JSON.stringify(outcome));assert.equal(outcome.awayHealth,1);
 assert.deepEqual(outcome.cover,[true,true]);assert.ok(outcome.received);assert.equal(outcome.goal,1);assert.ok(outcome.target< -12);
 await waitFor(c,'!testSession.waitDelivery',12000);
 await c.evaluate("r.querySelector('[data-mode=plan]').click();r.querySelector('[data-players=\"4\"]').click();r.querySelector('[data-mode=play]').click();true");
 await waitFor(c,'testSession.match?.players.length===8');
 assert.deepEqual(await c.evaluate("testSession.rooms.map(r=>r.stations.map(s=>s.owner))"),[[1,1,2,2,3,3,4,4],[1,1,2,2,3,3,4,4]]);
 await c.evaluate("e('pilot').value='7';e('pilot').dispatchEvent(new Event('change'));e('visitLocker').click();true");
 await c.evaluate("const s=testSession,p=s.match.players[7],a=s.ws.g.annexes[1].a*Math.PI/180;testPad.axes=[Math.sin(a),-Math.cos(a),0,0]");
 try{await waitFor(c,'testSession.match.players[7].inLocker===true',6500);}catch(error){throw Error(error.message+' '+JSON.stringify(await c.evaluate("[testSession.match.focus,testSession.match.time,testSession.entryUntil,testSession.doorNear,e('playerStatus').textContent,testSession.match.players[7].x,testSession.match.players[7].y,testPad.axes]")));}await c.evaluate('testPad.axes=[0,0,0,0]');await shot('cross-locker-4v4');
 assert.deepEqual(c.errors,[]);console.log('Verified both formats, physical team entries, purchase ownership, live match behind the room, sixteen healing approaches, bent cover on both sides, charged pass, near-post goal and centre restart.');

}finally{await c.close();}
