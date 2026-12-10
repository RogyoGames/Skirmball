import assert from 'node:assert/strict';
import {readFile,writeFile} from 'node:fs/promises';
import {browser,waitFor} from './cdp.mjs';

const id=process.argv[2];
if(!/^[a-f0-9-]{36}$/.test(id))throw Error('Temporary space required');
const space=new URL('../../../tmp/'+id+'/',import.meta.url);
const read=async path=>JSON.parse(await readFile(new URL(path,space),'utf8'));
assert.equal((await read('space.json')).space_id,id);
const client=await browser((await read('runtime/browser.json')).port);
const url=(await read('runtime/fixture-host.json')).url+'?automation=1';
const prefix="const r=document.querySelector('.stadium-surface')?.shadowRoot, el=k=>r?.getElementById(k);";
const expr=code=>'(()=>{'+prefix+code+'})()';
const run=code=>client.evaluate(expr(code));
const wait=code=>waitFor(client,expr(code),45000);
const change=(key,value,event='change')=>run('const input=el('+JSON.stringify(key)+');input.value='+JSON.stringify(value)+';input.dispatchEvent(new Event('+JSON.stringify(event)+'));');
const click=key=>run('el('+JSON.stringify(key)+').click()');
const ready=async()=>{
  try{await wait("return !!el('cycleGate')?.onclick&&el('map').querySelectorAll('[data-fixture=robots]').length===4");}
  catch(error){
    const state=await run("return [location.hash,document.readyState,document.getElementById('notice')?.textContent,!!r]");
    throw Error(error.message+' '+JSON.stringify(state));
  }
};
const pause=ms=>new Promise(resolve=>setTimeout(resolve,ms));
async function capture(name){
  if(!process.argv.includes('--capture'))return;
  const image=await client.send('Page.captureScreenshot',{format:'png',captureBeyondViewport:false});
  await writeFile(new URL(name+'.png',space),Buffer.from(image.data,'base64'));
}
const dimensions=(width,height)=>client.send('Emulation.setDeviceMetricsOverride',{width,height,deviceScaleFactor:1,mobile:false});
const lightSample=()=>run("const c=el('light'),pixels=c.getContext('2d').getImageData(0,0,c.width,c.height).data;let sum=0;for(let i=3;i<pixels.length;i+=388)sum+=pixels[i];return sum;");
const mouse=(type,x,y)=>client.send('Input.dispatchMouseEvent',{type,button:'left',buttons:type==='mouseReleased'?0:1,clickCount:1,x,y});
try{
  const mobile=process.argv.includes('--mobile');
  await dimensions(mobile?390:1420,mobile?820:840);
  const motion=value=>client.send('Emulation.setEmulatedMedia',{features:[{name:'prefers-reduced-motion',value}]});
  await motion('no-preference');
  await client.send('Page.navigate',{url:url+'#stadium'});await ready();
  if(!await run("return el('animatedLighting').checked"))await click('animatedLighting');
  await click('resetPlan');await pause(380);
  await capture(mobile?'stadium-mobile':'stadium-plan');
  const count=group=>run("return el('map').querySelectorAll('[data-fixture="+group+"]').length");
  assert.ok(await run(`return (async()=>{
    const bank=new DOMParser().parseFromString(await (await fetch('./level/arena.svg')).text(),'image/svg+xml');
    const originals=[...bank.getElementById('portal-A').querySelectorAll('[data-side]')];
    return [...el('map').querySelectorAll('[data-fixture=robots]')].every(g=>{
      const leaves=[...g.querySelectorAll('[data-side]')];
      return leaves.length===originals.length&&leaves.every((leaf,i)=>
        leaf.children.length===originals[i].children.length&&
        [...leaf.children].every((piece,j)=>piece.isEqualNode(originals[i].children[j])));
    });
  })()`),'Robot doors use the bank shutter artwork');
  assert.ok(await run(`return (async()=>{
    const {ballGeometry,ballPlan}=await import('./stadium/plan.js');
    const {rim,railSpans}=ballGeometry(ballPlan()),walls=[...el('map').querySelectorAll('.wall-casing')];
    return railSpans.every(({start,end},i)=>[start+1,end-1].every(s=>[-7.4,7.4].every(out=>{
      const p=rim.at(s,out);
      return walls[i].isPointInFill(new DOMPoint(p.x,p.y));
    })));
  })()`),'The wall keeps its depth beside each opening');
  // Sample the material immediately outside each bank socket at three depths.
  // A decorative overlay can hide a gap in one pose while the next curve exposes it.
  assert.ok(await run(`const map=el('map'),walls=[...map.querySelectorAll('.wall-casing')];
    return [...map.querySelectorAll('[data-fixture=robots],[data-fixture=annexes]')].every(g=>{
      const sockets=[...g.querySelectorAll('.gate-socket')];
      if(sockets.length!==2)return false;
      const art=sockets[0].parentNode.transform.baseVal.consolidate().matrix;
      const nativeWidth=g.dataset.fixture==='robots'?54:42;
      if(Math.abs(art.a*nativeWidth-40.5)>.00001||art.d!==1)return false;
      if(g.dataset.fixture==='robots'&&g.querySelectorAll('.floorLamp').length!==6)return false;
      return sockets.every((socket,index)=>{
        const box=socket.firstElementChild.getBBox(),m=map.getScreenCTM().inverse().multiply(socket.getScreenCTM());
        const x=index?box.x+box.width+.3:box.x-.3;
        return [.25,.5,.75].every(f=>{
          const p=new DOMPoint(x,box.y+box.height*f).matrixTransform(m);
          return walls.some(w=>w.isPointInFill(p));
        });
      });
    })`),'Each 4.5 m opening retains the native portal depth and meets the wall on both sides');
 for(const [group,n] of Object.entries({goals:2,camps:2,stations:0,recovery:4,robots:4,annexes:2,covers:0,hatches:0}))assert.equal(await count(group),n);
  await run("r.querySelector('[data-cover=off]').click()");assert.equal(await count('covers'),0);
  assert.equal(await run("return r.querySelector('[data-kind=covers]').disabled"),true);
 await run("r.querySelector('[data-cover=on]').click()");assert.equal(await count('covers'),2);
 assert.equal(await run("return el('coverCount').textContent"),'2');
 assert.deepEqual(await run("return [...r.querySelectorAll('[data-fixture=covers] title')].map(t=>t.textContent)"),Array(2).fill('Couvert d’aile'));
  const wallPath=()=>run("return r.querySelector('[data-fixture=covers] path').getAttribute('d')");
  const defaultWall=await wallPath();
  await change('plan-coverArm',2,'input');assert.notEqual(await wallPath(),defaultWall);
  await change('plan-coverArm',3,'input');assert.equal(await wallPath(),defaultWall);
  assert.ok(await run("return el('measure').textContent.includes('80 × 44.0 m · 64 m entre les buts')"));
  assert.equal(await run("return el('map').querySelectorAll('use[href=\"#stadium-head\"]').length"),2);
  for(const [kind,n,runs] of [['wing',0,0],['halfway',1,2],['endLine',2,2],['centre',1,36],['goalArc',2,12],['goalLine',2,1]]){
    const geometry=await run("return [...el('map').querySelectorAll('[data-mark="+kind+"]')].map(p=>p.getAttribute('d'))");
    assert.equal(geometry.length,n);
    for(const d of geometry)assert.equal(d.split('M').length-1,runs,kind+' pattern');
  }
  assert.ok(await run("return [...el('map').querySelectorAll('[data-mark=centre],[data-mark=goalArc]')].every(p=>p.getAttribute('stroke')==='#f8eac6'&&p.getAttribute('stroke-width')==='1.04'&&p.previousElementSibling.getAttribute('stroke')==='#416967')"));
  assert.ok(await run("const logo=el('map').querySelector('[aria-label=\"SKIRMBALL\"]');return logo.getAttribute('href')==='#stadium-skirmball'&&r.querySelectorAll('#stadium-skirmball > path').length===9&&logo.getBBox().width>0"));
  const ballAtRest="const ball=r.querySelector('.kickoff-ball');return getComputedStyle(ball).visibility==='visible'&&!ball.getAnimations().length&&getComputedStyle(ball).transform==='none'&&getComputedStyle(ball).opacity==='1'";
  const phase=(side,name)=>"return el('map').querySelector('[data-goal-net="+side+"]').dataset.phase==='"+name+"'";
  assert.ok(await run(ballAtRest));
  assert.equal(await run("return r.querySelector('[data-kind=hatches]')"),null);
  await motion('reduce');await click('teamB');assert.ok(await run(ballAtRest));
  await click('resetPlan');await motion('no-preference');
  assert.ok(await run("const c=el('audience'),a=c.getContext('2d').getImageData(0,0,c.width,c.height).data;let filled=0;for(let i=3;i<a.length;i+=100)if(a[i])filled++;return filled>350"));
  await run("r.querySelector('[data-players=\"4\"]').click()");assert.equal(await run("return Number(el('stationCount').textContent)"),16);
  assert.deepEqual(await run("return [...el('map').querySelectorAll('[data-fixture=stations] text')].map(n=>n.textContent).sort()"),[]);
  const darkFloor=()=>run("const groups=[...r.querySelectorAll('.annex-signal')];return groups.length===2 && groups.every(n=>getComputedStyle(n).opacity==='0' && getComputedStyle(n.previousElementSibling).opacity==='1')");
  assert.ok(await darkFloor());
  await click('cycleGate');
  const doorStates=()=>run("return [...r.querySelectorAll('[data-fixture=annexes]')].map(n=>n.dataset.open)");
  const approach=side=>run("r.querySelector('[data-approach="+side+"]').click()");
  const testTeam=team=>run("r.querySelector('[data-test-team="+team+"]').click()");
  assert.deepEqual(await doorStates(),['false','false']);
  assert.ok(await run("return el('gateStatus').dataset.available==='true'&&[...r.querySelectorAll('.approach-edge')].every(p=>getComputedStyle(p).opacity==='1')&&[...r.querySelectorAll('.approach-chevron')].every(p=>getComputedStyle(p).animationName==='annex-entry')&&[...r.querySelectorAll('.gate-emission')].every(p=>Number(getComputedStyle(p).opacity)===0)"));
  await approach('b');assert.deepEqual(await doorStates(),['false','false']);
  await approach('a');assert.deepEqual(await doorStates(),['true','false']);
  await wait("return r.querySelector('[data-team=a] .gate-leaf').getAnimations().some(a=>a.playState==='running') || Math.abs(new DOMMatrix(getComputedStyle(r.querySelector('[data-team=a] .gate-leaf')).transform).e)===21");
  await wait("return Number(getComputedStyle(r.querySelector('[data-team=a] .gate-emission')).opacity)===1");
  await capture(mobile?'annex-mobile-open':'annex-home-open');
  await testTeam('b');await approach('b');assert.deepEqual(await doorStates(),['true','true']);
  await approach('away');assert.deepEqual(await doorStates(),['true','false']);
  await wait("return el('gateStatus').dataset.available==='false' && [...r.querySelectorAll('.annex-signal')].every(n=>getComputedStyle(n).opacity==='0')");assert.deepEqual(await doorStates(),['true','false']);assert.ok(await darkFloor());
  await click('cycleGate');assert.deepEqual(await doorStates(),['true','false']);
  await testTeam('a');await approach('away');assert.deepEqual(await doorStates(),['false','false']);
  await click('cycleGate');
  await run("r.querySelector('[data-kind=robots]').click()");
  for(let n=1;n<=4;n++){
    const toggle=()=>run("r.querySelectorAll('[data-robot-gate]')["+String(n-1)+"].click()");
    await toggle();
    assert.deepEqual(await run("return [...r.querySelectorAll('[data-fixture=robots][data-open=true]')].map(n=>Number(n.dataset.number))"),[n]);
    await wait("return Math.abs(new DOMMatrix(getComputedStyle(r.querySelector('[data-fixture=robots][data-open=true] .gate-leaf')).transform).e)>=26.99");
    await toggle();
  }
  await run("r.querySelector('[data-cover=on]').click();r.querySelector('[data-kind=covers]').click()");assert.equal(await run("return el('map').dataset.focus"),'covers');
  await click('animatedLighting');assert.ok(await run("return el('ambient').hidden&&el('light').hidden&&!el('audience').hidden"));
  assert.ok(await run(ballAtRest));
  await run("r.querySelector('[data-mode=lighting]').click()");await click('teamA');
  await wait(phase('b','tir'));await wait(phase('b','contact'));await wait(phase('b','trappe'));
  assert.equal(await run("return getComputedStyle(r.querySelector('.kickoff-ball')).visibility"),'hidden');
  await wait("return !!r.querySelector('[data-restart=rising]')&&getComputedStyle(r.querySelector('.restart-circle')).display!=='none'");
  await wait(ballAtRest);
  assert.ok(await run("return !!r.querySelector('[data-restart=ready]')&&getComputedStyle(r.querySelector('.restart-circle')).display==='none'"));
  assert.equal(await run("return el('scoreA').textContent"),'1');
  await click('teamB');await wait(phase('a','tir'));
  await run("r.querySelector('[data-mode=plan]').click()");
  await click('resetPlan');assert.ok(await run(ballAtRest));
  await run("r.querySelector('[data-players=\"4\"]').click()");
  await click('cycleGate');
  if(!mobile){
    await wait("return el('gateStatus').dataset.available==='false'");
    await run("el('dimensions').querySelector('summary').click()");await click('editTrace');
    const [x,y]=await run("const m=el('map').querySelector('[data-handle=shoulder]').getScreenCTM();return [m.e,m.f]");
    await mouse('mousePressed',x,y);await mouse('mouseMoved',x+18,y);await mouse('mouseReleased',x+18,y);
    assert.ok(await run("return Number(el('plan-shoulder').value)>68"));
    await change('plan-length',68,'input');await change('plan-camp',10,'input');await change('plan-goal',9,'input');await change('plan-rows',3,'input');
    await click('plus');const zoomBox=await run("return el('map').viewBox.baseVal.width");await click('fit');
    assert.ok(zoomBox<await run("return el('map').viewBox.baseVal.width"));
    await client.evaluate('window.stadiumCheckBeforeReload=true');
    await client.send('Page.reload',{ignoreCache:false});
    await waitFor(client,'!window.stadiumCheckBeforeReload');await ready();
    assert.equal(await run("return Number(el('stationCount').textContent)"),16);assert.equal(await run("return el('plan-length').value"),'68');
    assert.equal(await run("return el('plan-camp').value"),'10');
    assert.equal(await run("return el('animatedLighting').checked"),false);
  }
  await click('animatedLighting');
  await run("r.querySelector('[data-mode=lighting]').click()");
  await click('kickoff');assert.ok(await run(ballAtRest));
  await click('teamA');await wait(phase('b','contact'));await wait(phase('b','trappe'));
  await wait("return r.querySelector('.kickoff-ball').getAnimations().length>0");
  const release=await run(`const ball=r.querySelector('.kickoff-ball'),pad=ball.previousElementSibling;
    const rising=pad.querySelector('[data-carriage] use'),leaf=pad.querySelector('[data-leaf="1"]');
    return [145,530,880].map(t=>{
      for(const a of ball.parentNode.getAnimations({subtree:true})){a.pause();a.currentTime=t;}
      return [Number(getComputedStyle(ball).opacity),Number(getComputedStyle(rising).opacity),
        new DOMMatrix(getComputedStyle(rising).transform).a,new DOMMatrix(getComputedStyle(leaf).transform).f];
    });`);
  assert.deepEqual(release[0].slice(0,2),[0,1]);assert.ok(release[0][3]>0&&release[0][3]<5);
  assert.deepEqual(release[1].slice(0,2),[0,1]);assert.ok(release[1][2]>release[0][2]);assert.equal(release[1][3],15);
  assert.deepEqual(release[2].slice(0,2),[1,0]);
  assert.equal(await run("return el('scoreA').textContent+' '+el('rigAnchor').value"),'1 2');
  await click('teamB');await wait(phase('a','contact'));
  assert.equal(await run("return el('scoreB').textContent+' '+el('rigAnchor').value"),'1 0');
  await wait(ballAtRest);
  assert.ok(await run("return [...r.querySelector('.kickoff-ball').parentNode.querySelectorAll('[data-leaf]')].every(n=>getComputedStyle(n).transform==='none')"));
  await click('kickoff');assert.equal(await run("return [el('rigAnchor').value,el('scoreA').textContent,el('scoreB').textContent].join(' ')"),'1 1 1');
  await change('profile','night');await change('family','rim');await change('pattern','blink');await change('neonDuty',31,'input');
  assert.match(await run("return el('neonDutyVal').value"),/^31 %/);await change('family','heads');await change('tracking','action');
  await click('demoPlay');await wait("return !el('demoHud').hidden&&el('demoMoment').innerText.length>0");await click('demoStop');
  await change('profile','match');await click('teamA');await pause(350);
  assert.ok(await lightSample()>0);await capture(mobile?'stadium-mobile-regie':'stadium-regie');
  assert.ok(await run("return document.documentElement.scrollWidth<=innerWidth&&r.querySelector('.studio').scrollWidth<=innerWidth"));
  await run("r.querySelector('[data-mode=plan]').click()");await click('resetPlan');assert.equal(await run("return Number(el('stationCount').textContent)"),8);
  await run("document.querySelector('[aria-current=page]').parentNode.querySelector('[data-medium=levels]').click()");
  await waitFor(client,"!!document.querySelector('.level-surface')?.shadowRoot?.getElementById('plan-data')?.value");
  await client.send('Page.navigate',{url:url+'#stadium'});await ready();
  assert.ok(await run("return el('plan-length').value==='80'&&el('gateStatus').dataset.available==='false'"));
  assert.deepEqual(client.errors,[]);
  console.log('Passed '+(mobile?'mobile':'desktop')+' sports court, private stations, shared gates, lighting, reset and navigation.');
}finally{await client.close();}
