import assert from 'node:assert/strict';
import {readFile, writeFile} from 'node:fs/promises';
import {browser, waitFor} from './cdp.mjs';

const id=process.argv[2];
if(!/^[a-f0-9-]{36}$/.test(id))throw Error('Temporary space required');
const space=new URL('../../../tmp/'+id+'/',import.meta.url);
const record=async n=>JSON.parse(await readFile(new URL('runtime/'+n,space),'utf8'));
const c=await browser((await record('browser.json')).port);
const url=(await record('fixture-host.json')).url+'?automation=1#vestiaire';
try{
  await c.send('Emulation.setDeviceMetricsOverride',{width:1450,height:950,deviceScaleFactor:1,mobile:false});
  await c.send('Page.navigate',{url});
  await waitFor(c,"document.querySelector('.level-surface')?.shadowRoot?.querySelector('[data-act=apply]:enabled')");
  await c.evaluate(`globalThis.root=document.querySelector('.level-surface').shadowRoot;
    globalThis.el=s=>root.querySelector(s);globalThis.click=s=>el(s).click();
    globalThis.set=(s,v)=>{el(s).value=v;el(s).dispatchEvent(new Event('change',{bubbles:true}));};
    set('[data-field=scenario]','dual');set('[data-field=credits]','12');set('[data-field=prices][data-i="0"]','7');click('[data-act=apply]');true`);
  await waitFor(c,`root.querySelectorAll('[data-room="1"]').length===2`);
  assert.match(await c.evaluate("el('[data-player=\"0\"]').textContent"),/Tourelle/);
  await c.evaluate(`window.pad={axes:[0,0,0,.9],buttons:Array.from({length:17},()=>({pressed:false,value:0}))};
    Object.defineProperty(navigator,'getGamepads',{configurable:true,value:()=>[window.pad]});true`);
  await waitFor(c,"el('[data-player=\\\"0\\\"]').textContent.includes('14 s')");
  await c.evaluate('pad.axes[3]=0;true');
  assert.match(await c.evaluate("el('[data-player=\"0\"]').textContent"),/14 s/);
  await c.evaluate('pad.buttons[2]={pressed:true,value:1};true');
  await waitFor(c, "el('[data-act=buy][data-seat=\\\"0\\\"]').disabled");
  await c.evaluate('pad.buttons[2]={pressed:false,value:0};true');
  assert.match(await c.evaluate("el('[data-player=\"0\"]').textContent"),/5 cr\./);
  assert.match(await c.evaluate("el('[data-player=\"2\"]').textContent"),/10 cr\./);
  assert.equal(await c.evaluate("el('[data-act=buy][data-seat=\"0\"]').disabled"),true);
  await c.evaluate(`click('[data-act=wide]');true`);
  assert.ok(await c.evaluate("el('#cards').getBoundingClientRect().bottom<=innerHeight+1"));
  if(process.argv.includes('--capture')){
    const {data}=await c.send('Page.captureScreenshot',{format:'png'});
    await writeFile(new URL('vestiaire-dual.png',space),Buffer.from(data,'base64'));
  }
  await c.evaluate(`click('[data-act=exit][data-seat="0"]');true`);
  await waitFor(c,`el('[data-player="0"]')?.dataset.room==='0'&&el('[data-player="2"]')?.dataset.room==='1'`,20000);
  await c.evaluate(`click('[data-act=restart]');true`);
  assert.match(await c.evaluate("el('[data-player=\"0\"]').textContent"),/12 cr\./);
  const proof=await c.evaluate(`(async()=>{
    const {StudyMatch}=await import('./vestiaire/engine.js'),{defaultSetup}=await import('./vestiaire/catalog.js');
    const {Arena}=await import('./vestiaire/arena.js');
    const canvas=document.createElement('canvas');canvas.style.cssText='position:fixed;left:-600px;width:560px;height:340px';document.body.append(canvas);
    const preview=new Arena(canvas);const g=new StudyMatch(),s=defaultSetup();await Promise.all([preview.load(),g.load()]);
    const cmd=(x=0,y=0,a=0,b=0,held=0,focus=0)=>({x,y,a,b,held,focus});
    const step=(n,control)=>{for(let i=0;i<n;++i)g.tick([{...control}]);};
    s.scenario='door';g.reset(s);
    const gate=g.gates[0],x=gate[0]-g.players[0][1],y=gate[1]-g.players[0][2],d=Math.hypot(x,y);
    step(115,cmd(x/d,y/d));const entered=g.players[0][33]===1;
    g.walkTo(0,1);step(460,cmd());const offer=g.offer(0);
    const identity=g.setup.seats[0].offers[1];
    g.credits[0]=0;const refused=!g.buy(0)&&g.credits[0]===0;
    g.credits[0]=10;g.api.select_slot(0,2);g.snapshot();const bought=g.buy(0)&&g.players[0][41]===identity;
    const tools=[];
    s.scenario='range';
    for(let id=0;id<10;id++){
      s.seats[0].health=id===7?85:150;s.seats[0].kit=[id,...[0,1,7,3].filter(x=>x!==id).slice(0,2)];g.reset(s);
      step(3,cmd());let shots=0,units=0,ground=0;
      for(let i=0;i<80;i++){
        g.tick([cmd(0,0,1,0,16,255)]);
        shots=Math.max(shots,g.board[8]);units=Math.max(units,g.board[10]);ground|=g.players[0][43];
      }
      preview.reset();preview.draw(g);
      tools.push({id,shots,units,ground,boost:g.players[0][24],shield:g.players[0][51],reflect:g.players[0][52],health:g.players[0][32]});
    }
    s.scenario='match';g.reset(s);
    let carries=new Set(), maxSpeed=0;
    for(let i=0;i<1200;i++){
      const before=g.board;g.tick([cmd()]);if(g.board[7]>=0)carries.add(g.board[7]);
      maxSpeed=Math.max(maxSpeed,Math.hypot(g.board[3]-before[3],g.board[4]-before[4])*120);
    }
    canvas.remove();return {entered,offer,refused,bought,tools,carriers:[...carries],maxSpeed};
  })()`);
  console.log(JSON.stringify(proof));
  assert.ok(proof.entered);assert.equal(proof.offer,1);assert.ok(proof.refused&&proof.bought);
  for(const id of [0,1,3,9])assert.ok(proof.tools[id].shots>0);
  for(const id of [2,4])assert.ok(proof.tools[id].units>0);
  assert.ok(proof.tools[1].ground&&proof.tools[2].ground);
  assert.ok(proof.tools[7].health>85);assert.ok(proof.tools[8].boost);assert.equal(proof.tools[5].shield,90);assert.equal(proof.tools[6].reflect,60);
  assert.ok(proof.carriers.length>0&&proof.maxSpeed>2);
  const previousOrigin=await c.evaluate('performance.timeOrigin');
  await c.send('Page.reload',{ignoreCache:true});
  await waitFor(c,'performance.timeOrigin!== '+previousOrigin);
  await waitFor(c,`document.querySelector('.level-surface')?.shadowRoot?.querySelector('[data-room="1"]')`);
  assert.equal(await c.evaluate("document.querySelector('.level-surface').shadowRoot.querySelector('[data-field=credits]').value"),'12');
  assert.equal(await c.evaluate("document.querySelector('#notice').textContent"),'');
  assert.deepEqual(c.errors,[]);
  console.log('Vestiaire purchase, focus, replay, physical gates, moving range, ball, reload and four-seat HUD verified.');
}finally{await c.close();}
