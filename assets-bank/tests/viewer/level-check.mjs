import {readFile,writeFile,mkdir} from 'node:fs/promises';
import {browser,waitFor} from './cdp.mjs';
import assert from 'node:assert/strict';

const id=process.argv[2];if(!/^[a-f0-9-]{36}$/.test(id))throw Error('Temporary space required');
const base=new URL('../../../tmp/'+id+'/',import.meta.url);
const read=async n=>JSON.parse(await readFile(new URL(n,base),'utf8'));
const context=await read('space.json');assert.equal(context.space_id,id);assert.equal(context.state,'active');
const client=await browser((await read('runtime/browser.json')).port);
const url=(await read('runtime/fixture-host.json')).url;
const pre="const f=document.querySelector('.level-surface'),d=f?.shadowRoot,w=window,$=id=>d?.getElementById(id),p=()=>JSON.parse($('plan-data').value);";
const run=code=>client.evaluate('(async()=>{'+pre+code+'})()');
const wait=async(fn,ms=20000)=>waitFor(client,'(()=>{'+pre+'return !!d&&('+fn+')})()',ms);
const set=async(id,value)=>run("const n=$("+JSON.stringify(id)+");n.value="+JSON.stringify(value)+";n.dispatchEvent(new Event('change'));");
const click=id=>run("$("+JSON.stringify(id)+").click()");
const ready=async()=>{await wait("$('play')&&!$('play').disabled||$('message')?.dataset.error==='true'");const msg=await run("return $('message').textContent");assert.match(msg,/réussi/);return msg;};
const report={checks:[],captures:[]};
async function capture(name){const {data}=await client.send('Page.captureScreenshot',{format:'png'});await writeFile(new URL('work/'+name+'.png',base),Buffer.from(data,'base64'));report.captures.push(name);}
try{
 await client.send('Emulation.setDeviceMetricsOverride',{width:1440,height:940,deviceScaleFactor:1,mobile:false});
 await client.send('Page.navigate',{url});await waitFor(client,"document.documentElement?.dataset.ready==='true'&&!!document.querySelector('.level-surface')",60000);
 await wait("$('plan-data')?.value?.startsWith('{')");await wait("$('library').querySelector('option[value=\"iron-live\"]')");
 await set('library','iron-live');await ready();await click('duplicate');report.checks.push(await ready());
 await capture('stadium-reference');await click('save');await wait("$('save-state').textContent.includes('Enregistré au centre')");

 const conflict=await run("const api=d.levelServices.api,s=(await api.json('/api/levels')).levels[0],x=await api.json('/api/levels/'+s.id);try{await api.write('/api/levels',{level:{...x,name:'Concurrent'},expected:'stale'});}catch(e){return e.status;}");
 assert.equal(conflict,409);report.checks.push('Save, read and stale write');
 await run("d.querySelector('[data-tab=zone]').click();");await set('zone-layout','free');await click('generate-zone');await ready();await set('room','r2');await set('room-theme','snow');await ready();
 assert.equal(await run("return p().level.zones['nord-est'].nodes.find(n=>n.id==='r2').theme"),'snow');
 await set('room-count','6');await click('generate-zone');await ready();assert.equal(await run("return p().level.zones['nord-est'].nodes.length"),7);
 await click('undo');await ready();await click('redo');await ready();await capture('zone-graph');report.checks.push('Room generation, retouch, undo and redo');
 await run("d.querySelector('[data-tab=show]').click()");await click('add-event');await set('ev-action','light');await set('ev-target','ambre');await set('ev-at','1');await ready();
 await click('play');await wait("!$('transport').hidden");assert.equal(await run("return $('zone-layer').getAttribute('clip-path')"),'url(#annex-exterior)');
 const alpha=await run("const svg='<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"-100 -100 1000 700\"><defs>'+new XMLSerializer().serializeToString($('annex-exterior'))+'</defs><rect x=\"-100\" y=\"-100\" width=\"1000\" height=\"700\" clip-path=\"url(#annex-exterior)\"/></svg>';const url=URL.createObjectURL(new Blob([svg],{type:'image/svg+xml'}));try{const img=new Image();img.src=url;await img.decode();const c=document.createElement('canvas');c.width=1000;c.height=700;const ctx=c.getContext('2d');ctx.drawImage(img,0,0,1000,700);return [ctx.getImageData(495,345,1,1).data[3],ctx.getImageData(5,5,1,1).data[3]];}finally{URL.revokeObjectURL(url);}");
 assert.deepEqual(alpha,[0,255]);report.checks.push('Annex floor clip clears the court in the actual raster');
 await click('pause');for(let i=0;i<8;i++)await click('step');
 assert.match(await run("return $('event-log').textContent"),/Trappe ouverte/);
 assert.match(await run("return $('trial-state').textContent"),/[12] robots/);
 await run("$('seek').value=0;$('seek').dispatchEvent(new Event('input'));");assert.match(await run("return $('clock').value"),/^0.0/);
 await click('stop-trial');report.checks.push('Timeline, hatch, spawn and rewind');
 await run("d.querySelector('[data-tab=stage]').click()");await set('points',14);await set('seed',721);await click('generate');report.checks.push(await ready());
 assert.equal(await run('return p().nodes.length'),14);await capture('stadium-generated');
 await click('save');await wait("$('save-state').textContent==='Enregistré au centre'");
 await client.evaluate("document.querySelector('.level-workspace [data-medium=wiki]').click()");
 await waitFor(client,"document.querySelector('.wiki-article h2')?.textContent.length>0");
 await client.evaluate("document.querySelector('.wiki-workspace [data-medium=levels]').click()");
 assert.equal(await run('return p().nodes.length'),14);
 await client.send('Page.reload',{ignoreCache:true});await waitFor(client,"document.documentElement?.dataset.ready==='true'&&!!document.querySelector('.level-surface')");
 await wait("$('plan-data')?.value?.includes('721')");await ready();assert.equal(await run('return p().nodes.length'),14);
 await client.evaluate("document.querySelector('.level-workspace [data-medium=sprites]').click()");
 await waitFor(client,"!!document.querySelector('.model-cell canvas')");
 await client.evaluate("document.querySelector('.model-cell .ellipse-mode').click()");
 const rect=await client.evaluate("(()=>{const c=document.querySelector('.model-cell canvas');c.scrollIntoView({block:'center'});const r=c.getBoundingClientRect();return [r.x+r.width*.45,r.y+r.height*.46,r.width*.08,r.height*.08]})()");
 await client.send('Input.dispatchMouseEvent',{type:'mousePressed',x:rect[0],y:rect[1],button:'left',buttons:1,clickCount:1});
 await client.send('Input.dispatchMouseEvent',{type:'mouseMoved',x:rect[0]+rect[2],y:rect[1]+rect[3],button:'left',buttons:1});
 await client.send('Input.dispatchMouseEvent',{type:'mouseReleased',x:rect[0]+rect[2],y:rect[1]+rect[3],button:'left',buttons:0});
 await waitFor(client,"!!document.querySelector('.remark-text textarea')");
 await client.evaluate("(()=>{const t=document.querySelector('.remark-text textarea');t.value='ILS fixture review';t.dispatchEvent(new Event('input'));document.querySelector('.save-note').click()})()");
 await waitFor(client,"!!document.querySelector('.remark-item')");report.checks.push('Sprite annotation saved in the isolated review database');
 await client.evaluate("document.querySelector('.review-workspace [data-medium=audio]').click()");
 await waitFor(client,"!!document.querySelector('.audio-workspace .audio-sides')");
 await client.evaluate("document.querySelector('.audio-workspace [data-medium=levels]').click()");
 report.checks.push('Library reload and tool switch');
 for(const [width,height] of [[393,852],[844,390]]){await client.send('Emulation.setDeviceMetricsOverride',{width,height,deviceScaleFactor:1,mobile:false});await new Promise(r=>setTimeout(r,250));
 const dims=await run("return [f.scrollWidth,f.clientWidth,$('map').getBoundingClientRect().width,document.documentElement.scrollWidth,innerWidth]");assert.ok(dims[0]<=dims[1]+1&&dims[2]>200&&dims[3]<=dims[4]+1,String(dims));await capture('editor-'+width);}
 report.checks.push('Mobile portrait and landscape fit');assert.deepEqual(client.errors,[]);console.log(JSON.stringify(report));
} catch(e){console.error(e.message,report.checks);console.error(await client.evaluate("({href:location.pathname,title:document.title,state:document.documentElement?.dataset.ready,error:document.querySelector('#notice')?.textContent})").catch(()=>''));console.error(await run("return {message:$('message')?.textContent,save:$('save-state')?.textContent,error:document.querySelector('#notice')?.textContent,mounted:!!d}").catch(()=>''));console.error(client.errors);process.exitCode=1;}
finally{await client.close();}
