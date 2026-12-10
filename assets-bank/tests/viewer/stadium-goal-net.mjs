import assert from 'node:assert/strict';
import {createGoalNet} from '../../viewer/frontend/stadium/goal-net-model.js';
import {prepareNetPulse} from '../../viewer/frontend/stadium/goal-net-energy.js';

for(const opening of [5,6,6.5,7,8,9]){
  const net=createGoalNet(opening);
  for(const [mode,power] of [['centre',65],['haut',90],['oblique',84],['bas',90]]){
    const shot=net.simulate(mode,power),pulse=prepareNetPulse(net,shot);
    const {samples,events}=shot;
    assert.ok(events.line>0&&events.contact>=events.line,opening+' m '+mode);
    assert.equal(pulse.emission(-.001,0,0,true),0);
    assert.ok(pulse.emission(0,0,0,true)>.9);
    assert.equal(pulse.emission(0,Math.max(...pulse.distances)),0);
    assert.ok(pulse.railParts.every(p=>Number.isFinite(p.distance)&&p.distance>0));
    const open=samples.findIndex(f=>f.hatch>.001),below=samples.findIndex(f=>f.z<net.radiusZ-.01);
    const collected=samples.findIndex(f=>f.collected);
    assert.ok(open>events.contact*net.hz&&below>open&&collected>below);
    assert.ok(samples[open-1].z===net.radiusZ&&samples[below].hatch>.99);
    assert.ok(samples.slice(collected).every(f=>f.hatch===0&&f.collected));
    assert.ok(samples.slice(Math.ceil(events.line*net.hz)).every(f=>f.x>0));
    const rest=samples[0].points,pinned=net.mesh.nodes.flatMap((p,i)=>p.pin?[3*i]:[]);
    let excursion=0;
    for(const frame of samples){
      for(const i of pinned)for(let k=i;k<i+3;k++)assert.equal(frame.points[k],rest[k]);
      for(let i=0;i<rest.length;i++)excursion=Math.max(excursion,Math.abs(frame.points[i]-rest[i]));
    }
    assert.ok(Number.isFinite(excursion)&&excursion>2);
  }
}
// A nose-first live shot used to pass through the middle of a diamond and
// leave the next ball trapped below the pitch. Check both post approaches.
for(const side of [-1,1]){
  const net=createGoalNet(7);
  const arrival={target:side*19.2273,slope:side*.00716,speed:527.4,yaw:side*.04374};
  const shot=net.simulate('match',75,arrival);
  assert.ok(shot.impact&&prepareNetPulse(net,shot).parts.length>0);
  assert.ok(shot.samples.at(-1).collected);
}
console.log('24 rehearsal shots and two narrow live strikes verified.');
