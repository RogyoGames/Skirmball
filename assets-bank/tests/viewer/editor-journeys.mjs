import assert from 'node:assert/strict';
import {readFile,writeFile} from 'node:fs/promises';
import {browser,waitFor} from './cdp.mjs';
import {buildTrace} from '../../viewer/frontend/level/trace-plan.js';
import {worldPoint} from '../../viewer/frontend/level/level-model.js';

const id=process.argv[2];
assert.match(id,/^[a-f0-9-]{36}$/);
const space=new URL('../../../tmp/'+id+'/',import.meta.url);
const read=async url=>JSON.parse(await readFile(url,'utf8'));
assert.equal((await read(new URL('space.json',space))).space_id,id);
const client=await browser((await read(new URL('runtime/browser.json',space))).port);
const url=(await read(new URL('runtime/fixture-host.json',space))).url;
const template=await read(new URL('../../viewer/frontend/level/scene.json',import.meta.url));
const pre="const d=document.querySelector('.level-surface')?.shadowRoot,$=id=>d?.getElementById(id);";
const run=code=>client.evaluate('(()=>{'+pre+code+'})()');
const wait=(expr,ms=45000)=>waitFor(client,'(()=>{'+pre+'return '+expr+'})()',ms);
const plan=()=>run("return JSON.parse($('plan-data').value)");
async function ready(){
  await wait("$('play')&&(!$('play').disabled||$('message').dataset.error==='true')");
  assert.match(await run("return $('message').textContent"),/réussi/);
}
async function point(selector){
  return run("const n=d.querySelector("+JSON.stringify(selector)+");if(!n)throw Error('Missing target');n.scrollIntoView({block:'nearest'});const r=n.getBoundingClientRect(),x=r.x+r.width/2,y=r.y+r.height/2;const hit=d.elementFromPoint(x,y);if(!n.contains(hit))throw Error('Unreachable '+n.outerHTML.slice(0,90)+' behind '+hit?.outerHTML.slice(0,90));return {x,y}");
}
async function mouse(from,to=from){
  await client.send('Input.dispatchMouseEvent',{type:'mousePressed',button:'left',buttons:1,clickCount:1,...from});
  if(to!==from)await client.send('Input.dispatchMouseEvent',{type:'mouseMoved',button:'left',buttons:1,...to});
  await client.send('Input.dispatchMouseEvent',{type:'mouseReleased',button:'left',buttons:0,clickCount:1,...to});
}
const click=async selector=>mouse(await point(selector));
const change=(key,value)=>run("const n=$("+JSON.stringify(key)+");n.value="+JSON.stringify(value)+";n.dispatchEvent(new Event('change',{bubbles:true}));");
const pos=xy=>run("const p=new DOMPoint(..."+JSON.stringify(xy)+").matrixTransform($('map').getScreenCTM());return {x:p.x,y:p.y}");
const box=()=>run("return $('map').getAttribute('viewBox')");
async function background(touch=false){
  const before=await box(),doc=await plan();
  const start=await run("const m=$('map'),r=m.getBoundingClientRect();for(let x=r.left+8;x<r.right-55;x+=14)for(let y=r.top+10;y<r.bottom-32;y+=14)if(d.elementFromPoint(x,y)===m)return {x,y};throw Error('No empty map background')");
  const end={x:start.x+44,y:start.y+23};
  if(touch){
    for(const [type,points] of [['touchStart',[start]],['touchMove',[end]],['touchEnd',[]]])
      await client.send('Input.dispatchTouchEvent',{type,touchPoints:points});
  }else await mouse(start,end);
  assert.notEqual(await box(),before);assert.deepEqual(await plan(),doc);
}
async function capture(name){
  const {data}=await client.send('Page.captureScreenshot',{format:'png'});
  await writeFile(new URL('work/'+name+'.png',space),Buffer.from(data,'base64'));
}
const reports=[];
try{
  await client.send('Emulation.setDeviceMetricsOverride',{width:1440,height:940,deviceScaleFactor:1,mobile:false});
  await client.send('Page.navigate',{url});
  await wait("$('library')?.options.length>1&&!!$('plan-data')?.value");await ready();
  await click('#new-level');await ready();
  const basic=await plan();
  assert.equal(basic.nodes.length,4);assert.deepEqual(basic.level.events,[]);assert.equal(basic.level.zones.nord.nodes.length,1);
  assert.equal(await run("return $('file-tools').open||!!$('pan')"),false);
  await click('#new-path');
  for(const xy of [[40,22],[766,22],[766,462],[40,462]])await mouse(await pos(xy));
  await click('#close-path');await ready();
  reports.push('New level, drawn on an empty canvas, no sample encounter');
  const current=await plan(),key=Object.keys(current.items).find(k=>k.startsWith('pads/'));
  const gear=await pos(current.items[key].slice(0,2));await mouse(gear);
  assert.equal(await run("return $('selection').value"),key);
  await background();
  const scene=buildTrace(template,current).scene,door=scene.exploration[0];
  await mouse(await pos([door.x,door.y]));
  assert.equal(await run("return $('selection').value"),door.id);
  await change('gate-name','Loges');await ready();
  assert.equal(await run("return $('selection').selectedOptions[0].textContent"),'Loges');
  const gateBefore=(await plan()).gates[door.id];
  await click('#place-selection');await mouse(await pos([395,462]));
  await wait("$('message').dataset.error==='true'||!$('play').disabled");
  assert.notEqual((await plan()).gates[door.id],gateBefore);
  assert.equal(await run("return $('gate-name').value"),'Loges');
  await click('#undo');await ready();
  assert.equal((await plan()).gates[door.id],gateBefore);
  await click('#edit-annex');assert.equal(await run("return $('zone-gate').selectedOptions[0].textContent"),'Loges');
  await click('#add-room');await mouse(await pos(worldPoint(door,0,-13)));await ready();
  await change('room-name','Vestiaire');await ready();await change('room-theme','snow');await ready();
  const room=(await plan()).level.zones[door.id].nodes.find(n=>n.label==='Vestiaire');assert.equal(room.theme,'snow');
  await mouse(await pos(worldPoint(door,room.x,room.y)),await pos(worldPoint(door,room.x+2,room.y)));
  await ready();const shifted=(await plan()).level.zones[door.id].nodes.find(n=>n.id===room.id);
  assert.ok(Math.abs(shifted.x-room.x-2)<.3);await click('#undo');await ready();
  await background();await click('#back-gate');assert.equal(await run("return $('gate-name').value"),'Loges');
  reports.push('Direct equipment and door selection, panning, named annex and room editing');
  await click('[data-tab=show]');await click('#add-event');await ready();
  await change('ev-action','open');await ready();await change('ev-at',0);await ready();
  const hatch=(await plan()).level.events[0].target;assert.match(hatch,/^pads\//);
  await click('#add-event');await ready();await change('ev-trigger','opened');await ready();
  await change('ev-when',hatch);await ready();await change('ev-at',0);await ready();
  await click('#pick-target');await click('[data-event-target="A"]');await ready();
  assert.equal((await plan()).level.events[1].target,'A');
  assert.doesNotMatch(await run("return $('tracks').textContent"),/pads\/|nord|sites\//i);
  const eventCamera=await box();
  await click('#play');await wait("!$('transport').hidden");await click('#pause');
  for(let i=0;i<6;i++)await click('#step');
  assert.match(await run("return $('event-log').textContent"),/Trappe ouverte/);
  assert.match(await run("return $('trial-state').textContent"),/[1-9] robots/);
  await click('#stop-trial');assert.equal(await box(),eventCamera);
  reports.push('Timed hatch, triggered robot arrival, map targeting, playback and return to editing');
  await click('#file-tools > summary');
  await run("const n=$('level-name');n.value='Atelier du soir';n.dispatchEvent(new Event('input',{bubbles:true}))");
  await click('#save');await wait("$('save-state').textContent==='Enregistré au centre'");
  const saved=await plan();
  await client.send('Page.reload',{ignoreCache:true});await wait("$('level-name')?.value==='Atelier du soir'");await ready();
  assert.deepEqual(await plan(),saved);
  await capture('workspace-desktop');
  await client.send('Emulation.setDeviceMetricsOverride',{width:393,height:852,deviceScaleFactor:1,mobile:true});
  await client.send('Emulation.setTouchEmulationEnabled',{enabled:true,maxTouchPoints:3});
  await background(true);
  for(const tab of ['stage','zone','show']){
    await click('[data-tab='+tab+']');
    const dims=await run("const p=d.querySelector('.panel').getBoundingClientRect(),m=$('map').getBoundingClientRect();return [p.width,p.height,p.top,m.bottom,document.documentElement.scrollWidth,innerWidth]");
    assert.ok(dims[0]>300&&dims[1]>160&&dims[2]>=dims[3]&&dims[4]<=dims[5]+1,JSON.stringify(dims));
    await capture('workspace-mobile-'+tab);
  }
  reports.push('Saved level reopens intact; single-finger pan and all three mobile inspectors');
  assert.deepEqual(client.errors,[]);console.log(JSON.stringify(reports));
}catch(error){console.error(reports,error.message,await run("return [$('message')?.textContent,$('save-state')?.textContent,$('selection')?.value]").catch(()=>''),client.errors);process.exitCode=1;}
finally{await client.close();}
