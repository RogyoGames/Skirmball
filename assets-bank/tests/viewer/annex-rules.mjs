import {readFile} from 'node:fs/promises';
import assert from 'node:assert/strict';
import {Simulation} from '../../viewer/frontend/level/level-simulation.js';
import {buildTrace} from '../../viewer/frontend/level/trace-plan.js';
import {validateLevel,routeZone,worldPoint} from '../../viewer/frontend/level/level-model.js';
const read=async n=>JSON.parse(await readFile(new URL(n,import.meta.url),'utf8'));
const plan=(await read('../../../levels/iron-live.json')).plan,scene=buildTrace(await read('../../viewer/frontend/level/scene.json'),plan).scene,parts=validateLevel(plan,scene);
const original=await read('../../viewer/frontend/level/annex-routes.json'),results=[];
for(const g of scene.exploration){
 const route=plan.level.zones[g.id].interior;assert.deepEqual(route.outline,original[route.kind].outline);assert.deepEqual(route.islands,original[route.kind].islands||[]);
 const sim=new Simulation(plan,scene,parts);sim.visit(g.id);
 const allowed=new Map(),index=(x,y)=>x+','+y,scale=.65;
 const free=(x,y)=>{const k=index(x,y);if(!allowed.has(k)){const p=worldPoint(g,x*scale,y*scale);allowed.set(k,sim.free(...p,2.6));}return allowed.get(k);};
 const reached=new Set(['0,1']),queue=[[0,1]];
 for(let i=0;i<queue.length;i++){const [x,y]=queue[i];for(const [u,v] of [[x+1,y],[x-1,y],[x,y+1],[x,y-1]]){
   const key=index(u,v);if(reached.has(key)||Math.abs(u*scale)>55||v*scale>2||v*scale< -85||!free(u,v))continue;
   queue.push([u,v]);reached.add(key);
 }}
 for(const c of route.crates){assert.ok(queue.some(([x,y])=>Math.hypot(x*scale-c.at[0],y*scale-c.at[1])<1.6),'Unreachable crate '+route.kind+'/'+c.id);}
 if(route.kind==='maze'){const [x,y]=worldPoint(g,0,-12.1);assert.ok(sim.free(x,y,2.6));assert.equal(sim.floor(x,y,true),false);}
 for(const c of sim.caches.filter(v=>v.gate===g.id)){
   Object.assign(sim.actor,{x:c.x,y:c.y});
   if(c.guarded){sim.step({take:true});assert.ok(!sim.loot.has(c.key));const b=sim.bosses.get(g.id);b.hp=0;}
   sim.step({take:true,item:c.items.at(-1)});assert.ok(sim.loot.has(c.key));assert.equal(sim.stock.at(-1),c.items.at(-1));
 }
 const [x,y]=worldPoint(g,0,2);Object.assign(sim.actor,{x,y});sim.step();assert.equal(sim.result,'Parcours terminé');
 results.push([route.kind,route.crates.length,queue.length]);
}
for(const seed of [1,37,10234,999999]){const a=routeZone('numbered',original,seed);assert.deepEqual(a,routeZone('numbered',original,seed));assert.ok(a.interior.passages.some(s=>s.width>=5));assert.equal(a.interior.rooms.length,3);}
console.log(JSON.stringify(results));
