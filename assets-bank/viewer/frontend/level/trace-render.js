import {paintStadium,placeEquipment} from './stadium-art.js';
import {edgeDistance} from './stadium-layout.js';
import {gateAt} from './trace-path.js';
import {shape} from './level-dom.js';

function addGateMark(sign,id,glyph){
  const mark=shape(sign,'g',{'data-gate-mark':id});
  const number=id.split('-')[1];
  if(number){
    shape(mark,'text',{x:0,y:2.8,'text-anchor':'middle','font-family':'Arial, sans-serif','font-weight':700,'font-size':8,fill:'#f4dfad'},number);
  }else mark.append(glyph);
  return mark;
}
function faceViewer(mark,angle,widthScale){
  // Cancel the door's rotation and lateral stretch about the centre of its plate.
  mark.setAttribute('transform','scale('+1/widthScale+' 1) rotate('+(-angle)+') scale('+Math.min(1,widthScale)+')');
}
function finishGateMarks(svg,doors){
  for(const door of doors){
    const body=svg.querySelector('#portal-'+door.id),sign=body.querySelector('[data-gate-sign]');
    const glyph=sign.querySelector('path');glyph.remove();
    const mark=addGateMark(sign,door.id,glyph);
    const pose=body.transform.baseVal.consolidate().matrix;
    faceViewer(mark,Math.atan2(pose.b,pose.a)*180/Math.PI,Math.hypot(pose.a,pose.b));
  }
}

// Keep the native equipment and doors on the map while a pointer is moving.
// The cheaper tier bands share one path. Individual seats are resolved on release.
export function createTracePreview(art,template){
  const source=new DOMParser().parseFromString(art,'image/svg+xml');
  const group=document.createElementNS(source.documentElement.namespaceURI,'g');
  group.id='trace-preview';
  const defs=source.querySelector('defs');
  group.append(defs);
  const path=shape(defs,'path',{id:'draft-boundary'});
  const tiles=shape(defs,'pattern',{id:'draft-resin',patternUnits:'userSpaceOnUse',width:95,height:122});
  shape(tiles,'rect',{width:95,height:122,fill:'#3c8080'});
  shape(tiles,'path',{d:'M0 0H95M0 61H95M0 122H95M0 0V61M31 61V122',stroke:'#355e61',fill:'none'});
  const parts=new Map(),signs=new Map(),placed=new Map();
  function part(key,node){
    const sign=node.querySelector('[data-gate-sign]');
    if(sign){const glyph=sign.querySelector('path');glyph.remove();signs.set(key,{at:sign.getAttribute('transform'),glyph});}
    node.removeAttribute('transform');node.id='draft-part-'+key.replace('/','-');
    defs.append(node);parts.set(key,'#'+node.id);
  }
  for(const [type,prefix] of [['sites','site-'],['pads','plate-'],['fixed','fixed-']])
    for(const item of template[type])part(type+'/'+item.id,source.getElementById(prefix+item.id));
  part('slow',source.querySelector('#surface > g'));
  for(const g of [...template.doors,...template.exploration])part('door/'+g.id,source.getElementById((g.floors?'annex-door-':'portal-')+g.id));
  const tiers=shape(group,'g',{'stroke-linejoin':'round'});
  shape(group,'use',{href:'#draft-boundary',fill:'url(#draft-resin)',stroke:'#82958a','stroke-width':6});
  const objects=shape(group,'g',{});
  function place(id,key,x,y,a,scale=1){
    let part=placed.get(id);
    if(!part){
      const sign=signs.get(key),href=parts.get(key),node=shape(objects,sign?'g':'use',sign?{}:{href});
      let mark;
      if(sign){
        shape(node,'use',{href});
        mark=addGateMark(shape(node,'g',{transform:sign.at}),id.slice(5),sign.glyph.cloneNode(true));
      }
      part={node,mark};placed.set(id,part);
    }
    part.node.setAttribute('transform','translate('+x+' '+y+') rotate('+a+') scale('+scale+' 1)');
    if(part.mark)faceViewer(part.mark,a,scale);
  }
  return {group,update(border,rim,plan,doors){
    path.setAttribute('d','M'+border.map(p=>p[0]+' '+p[1]).join('L')+'Z');
    const rows=plan.level.settings.rows;
    if(tiers.childElementCount!==rows*2){
      tiers.replaceChildren();
      for(let i=rows-1;i>=0;i--)
        for(const [depth,colour] of [[29+i*15,'#788d88'],[27+i*15,i%2?'#485f63':'#40565b']])
          shape(tiers,'use',{href:'#draft-boundary',fill:'none',stroke:colour,'stroke-width':2*depth});
    }
    const active=new Set();
    if(rim)for(const door of doors){
      const base=(door.floors?template.exploration:template.doors);
      const original=base.find(g=>g.id===door.id)||base[0],p=gateAt(rim,plan.gates[door.id],door);
      const id='door/'+door.id;place(id,'door/'+original.id,p.x,p.y,p.a,door.clear/original.clear);active.add(id);
    }
    for(const [id,pose] of Object.entries(plan.items)){place(id,id,...pose);active.add(id);}
    for(const [id,part] of placed)if(!active.has(id)){part.node.remove();placed.delete(id);}
  }};
}

export function renderTrace(svg,stadium,source){
  const scene=stadium.scene,all=scene.doors.concat(scene.exploration),original=source.doors.concat(source.exploration);
  // The reviewed vector stadium is the baked finish for this physical rim and these eight openings.
  // Reuse it for an equipment-only revision. Every other shell is swept along the supplied trace.
  const openings=new Map(original.map(gate=>[gate.id,gate]));
  const native=stadium.rows===5&&stadium.attendance===100&&all.length===original.length&&all.every(gate=>{
    const reviewed=openings.get(gate.id);
    return reviewed&&gate.clear===reviewed.clear&&Math.hypot(gate.x-reviewed.x,gate.y-reviewed.y)<.12;
  })
    && scene.boundary.every(p=>edgeDistance(p,source.boundary)<.30)
    && source.boundary.every(p=>edgeDistance(p,scene.boundary)<.09);
  if(!native){paintStadium(svg,stadium);svg.querySelector('#ports').after(svg.querySelector('#audience'));finishGateMarks(svg,scene.doors);return;}
  scene.bounds=[...source.bounds];scene.footlights=source.footlights;scene.heads=source.heads;scene.sections=source.sections;
  for(const g of scene.exploration)g.seatExclusionDepth=12;
  stadium.stands=Array.from(svg.querySelectorAll('#audience > [data-row]'),node=>{
    const transform=node.transform.baseVal.getItem(0).matrix;
    return {x:transform.e,y:transform.f};
  });
  const sameSurface=Math.hypot(scene.slow.x-source.slow.x,scene.slow.y-source.slow.y)<.01&&Math.abs(scene.slow.a-source.slow.a)<.01;
  const sameFixtures=sameSurface&&['sites','fixed','pads'].every(k=>scene[k].length===source[k].length&&scene[k].every(o=>{
    const v=source[k].find(item=>item.id===o.id);
    return v&&Math.hypot(o.x-v.x,o.y-v.y)<.01&&Math.abs((o.a||0)-(v.a||0))<.01;
  }));
  if(sameFixtures)scene.sites.forEach(site=>{site.segments=source.sites.find(s=>s.id===site.id).segments;});
  scene.actors=source.actors;
  placeEquipment(svg,scene,sameFixtures);
  const border='M'+scene.boundary.map(p=>p.join(' ')).join('L')+'Z';
  svg.querySelector('#Sol_jouable').setAttribute('d',border);
  svg.querySelector('#stageCut path').setAttribute('d',border);
  svg.querySelector('#Marque_parquet').setAttribute('transform',`translate(${scene.ink.x} ${scene.ink.y}) scale(.68)`);
  finishGateMarks(svg,scene.doors);
}
