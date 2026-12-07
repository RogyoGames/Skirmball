import {readFile} from 'node:fs/promises';
import assert from 'node:assert/strict';
import {buildTrace,parsePlan} from '../../viewer/frontend/level/trace-plan.js';
import {validateLevel,generateZone,zoneParts,newEvent,worldPoint} from '../../viewer/frontend/level/level-model.js';
import {followWalls,gateAt,insertAnchor,measureWalls,removeAnchor,sampleTrace} from '../../viewer/frontend/level/trace-path.js';
import {Simulation,tick} from '../../viewer/frontend/level/level-simulation.js';
const read=async n=>JSON.parse(await readFile(new URL(n,import.meta.url),'utf8'));
const template=await read('../../viewer/frontend/level/scene.json'),reference=(await read('../../../levels/iron-live.json')).plan,scene=buildTrace(template,reference).scene;
const make=p=>new Simulation(p,scene,validateLevel(p,scene));
for(const smoothing of [0,25,50,100]){
  const nodes=structuredClone(reference.nodes),border=sampleTrace(nodes,undefined,smoothing),original=structuredClone(nodes);
  const x=insertAnchor(nodes,border[3],smoothing);assert.equal(nodes.length,23);removeAnchor(nodes,x,smoothing);
  for(let i=0;i<nodes.length;i++)for(let k=0;k<nodes[i].length;k++)assert.ok(Math.abs(original[i][k]-nodes[i][k])<.09,'Return to original trace at '+smoothing);
  for(const anchors of [nodes,nodes.map(n=>n.slice(0,2))]){
    const before=measureWalls(anchors,smoothing),wide=structuredClone(anchors);
    wide[11][1]=2495;
    const after=measureWalls(wide,smoothing);
    const gates={...reference.gates,nord:0},updated=followWalls(gates,before,after);
    for(const id of ['B','C','nord']){
      const a=gateAt(before.rim,gates[id],{}),b=gateAt(after.rim,updated[id],{});
      assert.ok(Math.hypot(a.x-b.x,a.y-b.y)<.001,'Station on an untouched wall: '+id);
    }
    const moved={...reference,nodes:wide,gates:updated};
    assert.deepEqual(parsePlan(JSON.stringify(moved),template).nodes,wide);
  }
}
assert.deepEqual(generateZone(541,9),generateZone(541,9));
const p=structuredClone(reference);p.level.zones['nord-est'].locked=false;
const gate=scene.exploration.find(g=>g.id==='nord-est'),z=p.level.zones[gate.id];
const editable=generateZone(541,9);editable.links[1].bend=2.5;
const link=zoneParts(gate,editable).find(v=>v.kind==='link'&&v.id==='1');assert.ok(link.points.length>4);
const sim=make(p);const [sx,sy]=worldPoint(gate,0,1.3);assert.ok(sim.floor(sx,sy));
const at=sim.locations.get('pads/deck');sim.crew[0]={...at,health:100,a:0};
for(let i=0;i<240;i++)sim.step();assert.equal(sim.hatches.get('pads/deck').state,'warning');assert.equal(sim.enemies.length,0);
sim.crew[0]={x:sx,y:sy,health:100,a:0};for(let i=0;i<160;i++)sim.step();
assert.equal(sim.hatches.get('pads/deck').state,'open');assert.equal(sim.enemies.length,2);
for(const cargo of ['pickup','supply','cover']){
  const plan=structuredClone(p);plan.level.events=[{...newEvent(),id:'up',action:'open',at:0,target:'pads/deck'},
    {...newEvent(),id:'load',action:'deliver',target:'pads/deck',cargo,trigger:'opened',when:'pads/deck',at:0}];
  const s=make(plan),dest=s.locations.get('pads/deck');for(let i=0;i<130;i++)s.step();
  if(cargo==='pickup')assert.equal(s.van.x,dest.x);else assert.equal(s.equipment.get('pads/deck'),cargo);
  if(cargo==='cover')assert.ok(!s.free(dest.x,dest.y,2));
  if(cargo==='supply'){Object.assign(s.actor,dest);s.step({take:true});assert.ok(s.loot.has('pads/deck'));}
}
const coop=structuredClone(p);coop.level.objective.players=4;coop.level.objective.cap=3;
coop.level.events=[{...newEvent(),at:0,target:'A',count:2,interval:.1}];
const crew=make(coop);for(let i=0;i<60;i++)crew.step();assert.equal(crew.crew.length,4);assert.equal(crew.enemies.length,3);crew.step({switch:true});assert.equal(crew.pilot,1);
const replay=()=>{const s=make(p);for(let i=0;i<450;i++)s.step({x:i<30?1:0,y:i>=30&&i<60?-1:0,fire:i%3===0});return [s.actor,s.enemies,s.log,s.open,s.time,s.result];};assert.deepEqual(replay(),replay());
const obj=structuredClone(p);obj.level.objective.type='collect';obj.level.events=[{...newEvent(),action:'reward',target:'nord-est/r2',at:0}];const collect=make(obj);
Object.assign(collect.actor,collect.caches.find(c=>c.gate==='nord-est'));collect.step();collect.step({take:true});assert.equal(collect.result,'Victoire');
const timed=structuredClone(p);timed.level.events=[];timed.level.objective.duration=1;const defend=make(timed);for(let i=0;i<32;i++)defend.step();assert.equal(defend.result,'Victoire');
const bad=structuredClone(p);bad.level.events[0].trigger='after';bad.level.events[0].when=bad.level.events[0].id;assert.throws(()=>validateLevel(bad,scene),/cyclique/);
console.log('Smoothing, reversible insertion, curved routes, occupancy, triggers, objectives and replay passed.');
