import assert from 'node:assert/strict';
import {geometry,initialPlan,partitionZones,readPlan} from '../../viewer/frontend/stadium/plan.js';
import {zoneMarkings} from '../../viewer/frontend/stadium/zone-markings.js';

// Independently clip the floor to each painted vertical band, then measure its area.
function clip(points,x,toRight){
  const polygon=[];
  let a=points.at(-1),insideA=toRight?a[0]>=x:a[0]<=x;
  for(const b of points){
    const insideB=toRight?b[0]>=x:b[0]<=x;
    if(insideA!==insideB)polygon.push([x,a[1]+(b[1]-a[1])*(x-a[0])/(b[0]-a[0])]);
    if(insideB)polygon.push(b);
    a=b;insideA=insideB;
  }
  return polygon;
}
function area(points){
  let sum=0,a=points.at(-1);
  for(const b of points){sum+=a[0]*b[1]-a[1]*b[0];a=b;}
  return Math.abs(sum)/2;
}
function near(a,b){assert.ok(Math.abs(a-b)<1e-6,'Area mismatch: '+a+' vs '+b);}
const legacy=readPlan({...initialPlan(),version:1,length:82,shoulder:72,end:20,middle:23,outposts:undefined});
assert.deepEqual(legacy.outposts,[1/3,1/3]);assert.equal(legacy.shoulder,72);
let cases=0;
const example=geometry(legacy);
for(const shape of [legacy,initialPlan(),{...legacy,length:60,depth:70,rounding:85,shoulder:32},{...legacy,length:106,depth:38,rounding:10}]){
  const g=geometry(shape);
  for(let camp=11;camp<=23;camp++)for(const outposts of [[1/3,1/3],[.21,.45],[.01,.01],[.01,.98],[.98,.01]]){
    const layout=partitionZones({...shape,camp,outposts},g.w,g.floor);
    const {cuts,areas,campArea}=layout;
    const measured=cuts.slice(1).map((right,i)=>area(clip(clip(g.border,cuts[i],true),right,false)));
    measured.forEach((value,i)=>near(value,[campArea,...areas,campArea][i]));
    const markings=zoneMarkings(g.border,cuts);
    const clearGaps=[];
    let previousEdge=-g.w+9;
    for(let i=0;i<5;i++){
      const {parts,pen}=markings[i];
      assert.ok(pen>0&&pen<=2.7);
      if(i===0||i===4){
        assert.equal(parts.length,1);
        const [{d,dash}]=parts;
        assert.ok(d.endsWith('Z')&&dash===undefined&&!/NaN|Infinity/.test(d));
        const arcs=[...d.matchAll(/A([^ ]+) ([^ ]+) 0 0 1 /g)];
        assert.ok(arcs.length>=4&&arcs.every(a=>Number(a[1])===9&&Number(a[2])===9));
        const xs=[...d.matchAll(/[ML](-?[.\d]+) /g)].map(m=>Number(m[1]));
        clearGaps.push(Math.min(...xs)-pen/2-previousEdge);previousEdge=Math.max(...xs)+pen/2;
        continue;
      }
      assert.ok(parts.length>=2&&parts.some(p=>p.mirror&&p.d.includes('A')));
      const upper=parts.find(p=>p.d.includes('A')).d;
      const left=Number(upper.slice(1).split(' ')[0]),right=Number(upper.split('L').at(-1).split(' ')[0]);
      clearGaps.push(left-pen/2-previousEdge);previousEdge=right+pen/2;
      for(const {dash,gap,d} of parts){
        assert.ok(dash>0&&gap>pen&&!/NaN|Infinity/.test(d));
        if(d.includes('V')){
          const [x,y,end]=d.slice(1).split(/[ V]/).map(Number);
          assert.ok(x-pen/2>cuts[i]&&x+pen/2<cuts[i+1]);
          near(y,-end);near(end/(dash+gap),Math.round(end/(dash+gap)));
        }
      }
    }
    clearGaps.push(g.w-9-previousEdge);
    assert.ok(clearGaps.every(gap=>gap>0&&Math.abs(gap-clearGaps[0])<.00002));
    if(outposts.every(share=>share>=.2)&&outposts[0]+outposts[1]<=.8)near(clearGaps[0],7.2);
    near(measured.reduce((sum,n)=>sum+n,0),area(g.border));
    if(outposts[0]===1/3){near(measured[1],measured[2]);near(measured[1],measured[3]);}
    cases++;
  }
}
console.log(cases+' contour, camp and distribution combinations passed. Current 82 × 54 m example: '+(example.areas[1]/81).toFixed(4)+' m² per combat zone.');
