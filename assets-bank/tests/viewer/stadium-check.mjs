import {readFile,writeFile} from 'node:fs/promises';
import {browser,waitFor} from './cdp.mjs';
import assert from 'node:assert/strict';
const id=process.argv[2];if(!/^[a-f0-9-]{36}$/.test(id))throw Error('Temporary space required');
const space=new URL('../../../tmp/'+id+'/',import.meta.url),read=async p=>JSON.parse(await readFile(p,'utf8'));
assert.equal((await read(new URL('space.json',space))).space_id,id);
const client=await browser((await read(new URL('runtime/browser.json',space))).port);
const url=(await read(new URL('runtime/fixture-host.json',space))).url;
const pre="const d=document.querySelector('.level-surface')?.shadowRoot,$=id=>d?.getElementById(id);";
const run=code=>client.evaluate('(()=>{'+pre+code+'})()');
async function ready(){await waitFor(client,'(()=>{'+pre+"return $('play')&&(!$('play').disabled||$('message').dataset.error==='true')})()",45000);
 assert.match(await run("return $('message').textContent"),/réussi/);}
async function click(x,y){for(const [type,buttons] of [['mousePressed',1],['mouseReleased',0]])await client.send('Input.dispatchMouseEvent',{type,button:'left',buttons,clickCount:1,x,y});}
async function checkGateMarks(){
  const marks=await run(`return [...$('trace-drawing').querySelectorAll('[data-gate-mark]')].map(mark=>{
    const m=mark.getScreenCTM(),plate=mark.parentNode.getScreenCTM();
    return {id:mark.dataset.gateMark,numeral:mark.querySelector('text')?.textContent,
      upright:m.a>0&&m.d>0&&Math.max(Math.abs(m.b),Math.abs(m.c),Math.abs(m.a-m.d))<m.a*1e-5,
      centred:Math.hypot(m.e-plate.e,m.f-plate.f)<.001,letter:!!mark.querySelector('path')};
  })`);
  const expected=await run("const p=JSON.parse($('plan-data').value);return Object.keys(p.gates).filter(id=>!p.level.zones[id])");
  assert.deepEqual(marks.map(mark=>mark.id).sort(),expected.sort());
  for(const mark of marks){
    assert.ok(mark.upright&&mark.centred,'Sign orientation or placement '+JSON.stringify(mark));
    if(mark.id.includes('-'))assert.equal(mark.numeral,mark.id.split('-').pop());
    else assert.ok(mark.letter);
  }
}
async function stretchAnchor(index,dx,dy){
  const [start,end]=await run(`const map=$('map'),p=JSON.parse($('plan-data').value).nodes[${index}];
    map.scrollIntoView({block:'center'});
    return [[p[0],p[1]],[p[0]+${dx},p[1]+${dy}]].map(q=>{
      const pt=new DOMPoint(...q).matrixTransform(map.getScreenCTM());return {x:pt.x,y:pt.y};});`);
  await client.send('Input.dispatchMouseEvent',{type:'mousePressed',button:'left',buttons:1,clickCount:1,...start});
  await client.send('Input.dispatchMouseEvent',{type:'mouseMoved',button:'left',buttons:1,...end});
  assert.ok(await run("return !!$('trace-drawing').querySelector('#trace-preview use[href=\"#draft-part-pads-deck\"]')"));
  await checkGateMarks();
  await client.send('Input.dispatchMouseEvent',{type:'mouseReleased',button:'left',buttons:0,clickCount:1,...end});
}
async function checkStretch(reference){
  await run("$('unzoom').click()");
  await stretchAnchor(21,-49,-50);await ready();
  await stretchAnchor(11,9,195);await ready();
  const plan=await run("return JSON.parse($('plan-data').value)");
  assert.ok(Math.abs(plan.nodes[11][1]-630)<2);
  assert.deepEqual(plan.items,reference.items);
  assert.ok(await run("return +$('seats').textContent>700 && $('trace-drawing').querySelectorAll('#ports > g').length===8"));
  const png=await client.send('Page.captureScreenshot',{format:'png'});
  await writeFile(new URL('work/stretched-render.png',space),Buffer.from(png.data,'base64'));
  const invalid=structuredClone(plan);
  invalid.items['pads/deck']=[...plan.items['sites/centre']];
  await run("$('plan-data').value="+JSON.stringify(JSON.stringify(invalid))+";$('apply-data').click()");
  await waitFor(client,'(()=>{'+pre+"return $('message').dataset.error==='true'})()");
  assert.match(await run("return $('message').textContent"),/chevauche/);
  assert.ok(await run("return $('play').disabled && !$('art-view').disabled && $('trace-drawing').querySelectorAll('#audience > [data-row]').length>700"));
  await run("$('undo').click()");await ready();
  await stretchAnchor(11,0,-580);
  await waitFor(client,'(()=>{'+pre+"return $('message').dataset.error==='true'})()");
  assert.match(await run("return $('message').textContent"),/croise/);
  assert.ok(await run("return $('play').disabled && !!$('trace-drawing').querySelector('#trace-preview')"));
  await run("$('undo').click()");await ready();
  assert.deepEqual(await run("return JSON.parse($('plan-data').value)"),plan);
  await run("$('undo').click()");await ready();
  await run("$('undo').click();$('fit').click()");await ready();
  assert.deepEqual(await run("return JSON.parse($('plan-data').value).gates"),reference.gates);
  const legacy=structuredClone(reference);
  legacy.nodes[21].splice(0,2,88,38);legacy.nodes[11].splice(0,2,530,480);
  await run("$('plan-data').value="+JSON.stringify(JSON.stringify(legacy))+";$('apply-data').click()");
  await waitFor(client,'(()=>{'+pre+"return $('message').dataset.error==='true'})()");
  assert.match(await run("return $('message').textContent"),/porte A/);
  assert.ok(await run("return $('play').disabled && !$('art-view').disabled && $('trace-drawing').querySelectorAll('#audience > [data-row]').length>600"));
  await run("$('undo').click()");await ready();
  await run("$('workHeight').value='500';$('workHeight').dispatchEvent(new Event('change'))");await ready();
  await run("$('workspace').click()");await stretchAnchor(11,0,1860);await ready();
  const wide=await run("return JSON.parse($('plan-data').value)");
  assert.ok(wide.nodes[11][1]>2290 && wide.nodes[11][1]<2300);
  await run("$('save').click()");
  await waitFor(client,'(()=>{'+pre+"return $('save-state').textContent==='Enregistré au centre'})()");
  await run("$('new-level').click();$('plan-data').value="+JSON.stringify(JSON.stringify(reference))+";$('apply-data').click();$('fit').click()");await ready();
}
const result=[];
try{
 await client.send('Emulation.setDeviceMetricsOverride',{width:1440,height:940,deviceScaleFactor:1,mobile:false});
 await client.send('Page.navigate',{url});await waitFor(client,'(()=>{'+pre+"return !!$('plan-data')?.value&&$('library')?.options.length>1})()");await run("$('new-level').click()");await ready();
 await run("d.querySelector('[data-mode=gates]').click();$('add-robot').click()");await ready();
 assert.equal(await run("return $('selection').value"),'robot-1');
 await run("$('gate-width').value=3;$('gate-width').dispatchEvent(new Event('change'))");await ready();
 await checkGateMarks();
 await run("$('play').click()");await waitFor(client,'(()=>{'+pre+"return !$('transport').hidden})()");
 await checkGateMarks();await run("$('stop-trial').click();d.querySelector('[data-mode=contour]').click()");
 for(const key of ['iron-live','fer-a-cheval','deux-pistes','brise-glace'].filter(k=>!process.argv[3]||process.argv[3]===k)){
   const doc=await read(new URL('../../../levels/'+key+'.json',import.meta.url));
   await run("$('plan-data').value="+JSON.stringify(JSON.stringify(doc.plan))+";$('apply-data').click();");await ready();
   await checkGateMarks();
   const roof=await run("const svg=$('trace-drawing').firstElementChild,chairs=[...svg.querySelectorAll('#audience > [data-row]')];return [...svg.querySelectorAll('#ports > [id^=annex-door-]')].map(g=>{const inv=g.transform.baseVal.consolidate().matrix.inverse();return chairs.filter(c=>{const t=c.transform.baseVal.getItem(0).matrix,q=new DOMPoint(t.e,t.f).matrixTransform(inv);return Math.abs(q.x)<19&&q.y<=-14&&q.y>=-78}).length})");
   assert.ok(roof.every(n=>n>0),key+' roof '+roof);result.push([key,await run("return +$('seats').textContent"),roof]);
   if(key==='iron-live'){
     await checkStretch(doc.plan);
     const n=await run("return +$('nodes').textContent");
     const hit=await run("const poly=d.querySelector('.trace-edge');for(let len=12;len<poly.getTotalLength();len+=5){const pt=poly.getPointAtLength(len).matrixTransform(poly.getScreenCTM());if(d.elementFromPoint(pt.x,pt.y)===poly)return [pt.x,pt.y];}throw Error('Cannot hit a trace edge');");
     await click(...hit);await ready();assert.equal(await run("return +$('nodes').textContent"),n+1);
     await client.send('Input.dispatchKeyEvent',{type:'keyDown',key:'Delete',windowsVirtualKeyCode:46});await client.send('Input.dispatchKeyEvent',{type:'keyUp',key:'Delete',windowsVirtualKeyCode:46});await ready();
     assert.equal(await run("return +$('nodes').textContent"),n);
     await run("d.querySelector('[data-mode=gates]').click();$('add-custom').click();");await ready();
     assert.equal(await run("return Object.keys(JSON.parse($('plan-data').value).gates).length"),9);
     await run("$('delete-gate').click();");await ready();await run("d.querySelector('[data-mode=contour]').click();");
   }
   await run("$('art-view').click()");
   const png=await client.send('Page.captureScreenshot',{format:'png'});await writeFile(new URL('work/'+key+'-render.png',space),Buffer.from(png.data,'base64'));
 }
 assert.deepEqual(client.errors,[]);console.log(JSON.stringify(result));
}catch(e){console.error(result,e.message,await run("return [$('message')?.textContent,$('data-error')?.textContent]"),client.errors);process.exitCode=1;}finally{await client.close();}
