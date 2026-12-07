import {readFile,mkdir,writeFile} from 'node:fs/promises';
import {browser,waitFor} from './cdp.mjs';
import assert from 'node:assert/strict';
const id=process.argv[2];if(!/^[a-f0-9-]{36}$/.test(id))throw Error('Owned space required');
const base=new URL('../../../tmp/'+id+'/',import.meta.url),read=async n=>JSON.parse(await readFile(new URL(n,base),'utf8'));
assert.equal((await read('space.json')).space_id,id);const client=await browser((await read('runtime/browser.json')).port);
const url=(await read('runtime/fixture-host.json')).url,report=[];
const pre="const d=document.querySelector('.level-surface')?.shadowRoot,$=id=>d?.getElementById(id),p=()=>JSON.parse($('plan-data').value);";
const run=c=>client.evaluate('(async()=>{'+pre+c+'})()'),wait=c=>waitFor(client,'(()=>{'+pre+'return '+c+'})()',45000);
const click=id=>run("$("+JSON.stringify(id)+").click()"),set=(id,v)=>run("const n=$("+JSON.stringify(id)+");n.value="+JSON.stringify(v)+";n.dispatchEvent(new Event('change'));");
async function ready(){await wait("$('play')&&(!$('play').disabled||$('message').dataset.error==='true')");assert.match(await run("return $('message').textContent"),/réussi/);}
async function capture(name){const {data}=await client.send('Page.captureScreenshot',{format:'png'});await writeFile(new URL('work/'+name+'.png',base),Buffer.from(data,'base64'));}
try{
 await client.send('Emulation.setDeviceMetricsOverride',{width:1440,height:940,deviceScaleFactor:1,mobile:false});await client.send('Page.navigate',{url:url+'#levels/iron-live/zones/nord-est/r2'});
 await wait("$('zone-gate')?.value==='nord-est'&&!$('tab-zone').hidden&&$('room').value==='r2'");await ready();
 assert.equal(await run("return d.querySelector('#zone-layer use[href=\"#set-maze-details\"]')!==null"),true);
 for(const [gate,kind,vertices] of [['nord','service',38],['sud-ouest','fork',49],['nord-est','maze',163]]){
  await set('zone-gate',gate);
  assert.deepEqual(await run("const z=p().level.zones[$('zone-gate').value];return [z.interior.kind,z.interior.outline.length,!!d.querySelector('#zone-layer use[href=\"#set-'+z.interior.kind+'-floor\"]')]"),[kind,vertices,true]);report.push(kind);
 }
 await click('whole-zone');await capture('annex-original-map');await set('room','r2');await click('focus-room');await capture('annex-original-glass');
 const original=await run("return p().level.zones['nord-est'].interior.crates[0].at");
 await run("$('interior-tools').open=true");await set('interior-object','crate:0');await set('interior-x',original[0]+.2);await ready();
 assert.equal(await run("return p().level.zones['nord-est'].interior.crates[0].at[0]"),original[0]+.2);await click('undo');await ready();await run("$('interior-tools').open=false");
 await click('try-zone');await wait("!$('transport').hidden");await click('pause');await capture('annex-original-threshold');
 assert.ok(await run("return !!d.querySelector('#zone-layer #annex-sight-nord-est circle')"));await click('stop-trial');
 await set('zone-layout','numbered');await set('zone-seed',10234);await click('generate-zone');await ready();
 assert.equal(await run("return p().level.zones['nord-est'].interior.number"),10234);await capture('annex-numbered');
 await click('undo');await ready();report.push('Exact artwork, camera, prop editing, playable entrance and numbered maze');
 assert.deepEqual(client.errors,[]);console.log(JSON.stringify(report));
}catch(e){console.error(report,e.message,await run("return [$('message')?.textContent,$('data-error')?.textContent,$('zone-gate')?.value,$('room')?.value]"),client.errors);process.exitCode=1;}finally{await client.close();}
