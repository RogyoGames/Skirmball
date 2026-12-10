import {radians} from './arena-geometry.js';

const ns='http://www.w3.org/2000/svg';
function draw(parent,tag,attributes){
  const node=document.createElementNS(ns,tag);
  for(const [k,v] of Object.entries(attributes))node.setAttribute(k,v);
  parent.append(node);return node;
}
const xy=(x,y)=>x.toFixed(2)+' '+y.toFixed(2);
const tr=p=>'translate('+xy(p.x,p.y)+') rotate('+p.a.toFixed(2)+')';
const outline=points=>'M'+points.map(p=>xy(...p)).join('L')+'Z';
const pose=(node,p)=>node.setAttribute('transform',tr(p));
// A change of clear opening affects the width only. The sill stays as deep as the wall.
export function placePortal(node,p,widthScale){
  node.setAttribute('transform',tr(p)+(widthScale===1?'':' scale('+widthScale+' 1)'));
}
const materials=[['#3c8080','#c6ab72'],['#577882','#e4a77d'],['#467764','#d4b77a'],['#646d8a','#c8ae81']];

function structure(svg,stadium){
  const {scene,rim,rows,stands,hue}=stadium;
  const by=id=>svg.querySelector('#'+id),border=outline(scene.boundary),[x,y,w,h]=scene.bounds;
  const [tile,brass]=materials[hue];
  const base=by('base');base.replaceChildren();draw(base,'rect',{x,y,width:w,height:h,fill:'#24363e'});
  const studio=by('studio');studio.replaceChildren();by('tierFaces').replaceChildren();
  const stroke=(parent,d,colour,width,extra={})=>draw(parent,'path',{d,fill:'none',stroke:colour,'stroke-width':width,'stroke-linejoin':'round',...extra});
  // Strokes sweep the complete tread around inner and outer corners. The court covers their inside half.
  stroke(studio,border,'#172a32',2*(rows*15+14));
  stroke(studio,border,'#526765',2*(rows*15+10));
  for(let i=rows-1;i>=0;i--){
    stroke(studio,border,i%2?'#4b6264':'#3e565c',2*(28+i*15));
    stroke(studio,border,'#78908a',2*(15+i*15));
  }
  by('Sol_jouable').setAttribute('d',border);by('Sol_jouable').setAttribute('fill',tile);
  by('stageCut').firstElementChild.setAttribute('d',border);
  by('field-sightline').firstElementChild.setAttribute('d',border);
  by('houseLevel').setAttribute('d',`M${x} ${y}h${w}v${h}h${-w}Z`+border);
  const slabs=by('Resin_slabs');slabs.replaceChildren();
  const originX=scene.objective.x%95,originY=scene.objective.y%61;
  for(let j=Math.floor((y-originY)/61);j<(y+h-originY)/61+1;j++){
    const top=originY+j*61;
    for(let i=Math.floor((x-originX)/95)-1;i<(x+w-originX)/95+1;i++){
      const left=originX+i*95+(j%2)*30;
      draw(slabs,'rect',{x:left+.35,y:top+.35,width:94.3,height:60.3,rx:1.75,fill:tile,stroke:'#374f53','stroke-width':.45});
    }
  }
  pose(by('Marque_parquet'),scene.ink);
  by('Marque_parquet').setAttribute('transform',by('Marque_parquet').getAttribute('transform')+' scale(.68)');
  const flood=by('floorFlood');for(const node of [...flood.children]){if(node.tagName==='path')node.setAttribute('d',border);else node.remove();}
  const wall=by('wall'),apron=by('apron'),ribbons=by('ribbons'),edges=by('redEdges');
  const lamp=edges.firstElementChild.cloneNode(true);
  for(const node of [wall,apron,ribbons,edges]){node.replaceChildren();node.removeAttribute('clip-path');}
  const doors=[...scene.doors,...scene.exploration].sort((a,b)=>a.s-b.s);
  const curve=(a,b,out)=>{
    const count=Math.ceil((b-a)/3);let d='';
    for(let i=0;i<=count;i++){const p=rim.at(a+(b-a)*i/count,out);d+=(i?'L':'M')+xy(p.x,p.y);}
    return d;
  };
  doors.forEach((g,i)=>{
    const next=doors[(i+1)%doors.length],start=g.s+g.clear/2+3,end=next.s-next.clear/2-3+(i===doors.length-1?rim.total:0);
    if(end<=start)return;
    const run=curve(start,end,4);
    stroke(wall,run,'#20343b',12);stroke(wall,run,'#77918a',9.4);
    const n=Math.max(1,Math.ceil((end-start)/25));
    for(let k=0;k<n;k++){
      const a=start+k*(end-start)/n+.8,b=start+(k+1)*(end-start)/n-.8;
      if(b<=a)continue;
      stroke(wall,curve(a,b,3),k===0||k===n-1?'#a57f63':'#4d6c6d',7.4);
      const mid=rim.at((a+b)/2,8);
      stroke(ribbons,curve(a+.4,b-.4,7.4),brass,1.35,{class:'ribbon','data-xy':[mid.x,mid.y].join(',')});
      if(k%2===0){const led=lamp.cloneNode(true),foot=rim.at((a+b)/2,3.8);pose(led,foot);led.dataset.xy=[foot.x,foot.y].join(',');edges.append(led);}
    }
  });
  const audience=by('audience'),seat=audience.querySelector('.person').closest('[data-row]').cloneNode(true);
  audience.replaceChildren();
  for(const spot of stands){
    const node=seat.cloneNode(true);pose(node,spot);node.dataset.row=spot.row;
    const person=node.querySelector('.person');
    if(spot.full){
      person.setAttribute('href','#fan'+spot.fan);
      person.dataset.seat=[spot.x.toFixed(2),spot.y.toFixed(2),Math.floor(spot.s/rim.total*3)].join(',');
    }else person.parentElement.remove();
    audience.append(node);
  }
  svg.setAttribute('viewBox',scene.bounds.join(' '));
}
export function placeEquipment(svg,scene,keepRings=false){
  const by=id=>svg.querySelector('#'+id);
  for(const [id,items,prefix] of [['platforms',scene.pads,'plate-'],['furniture',scene.fixed,'fixed-']]){
    for(const node of [...by(id).children]){
      const item=items.find(v=>node.id===prefix+v.id);if(item)pose(node,item);else node.remove();
    }
  }
  pose(by('surface').firstElementChild,scene.slow);
  for(const site of scene.sites){
    let socket=by('site-'+site.id);
    if(!socket){
      socket=by('site-nord-est').cloneNode(true);socket.id='site-'+site.id;
      socket.querySelector('#machine-nord-est').id='machine-'+site.id;by('beacons').append(socket);
    }
    pose(socket,{...site,a:site.a||0});
    if(keepRings)continue;
    for(const radius of [9,12]){
      let ring=by('ring-'+site.id+'-'+radius);
      if(!ring){ring=by('ring-nord-est-'+radius).cloneNode(true);ring.id='ring-'+site.id+'-'+radius;by('beacons').prepend(ring);}
      const d=site.segments[radius].map(([x,y,a])=>{
        const dx=Math.cos(radians(a))*4,dy=Math.sin(radians(a))*4;
        return 'M'+xy(x-dx,y-dy)+'L'+xy(x+dx,y+dy);
      }).join('');
      for(const path of ring.children)path.setAttribute('d',d);
    }
  }
  scene.actors.forEach((actor,i)=>pose(by('actor'+i),{x:actor.position[0],y:actor.position[1],a:actor.angle}));
}
function apparatus(svg,stadium){
  const {scene,anchors}=stadium,by=id=>svg.querySelector('#'+id);
  function clonePart(sourceId,id){
    const original=by(sourceId),clone=original.cloneNode(true);clone.id=id;
    for(const el of clone.querySelectorAll('[id]'))el.id=id+'-'+el.id;
    original.parentNode.append(clone);return clone;
  }
  for(const d of scene.exploration)if(!by('annex-door-'+d.id))clonePart('annex-door-nord','annex-door-'+d.id);
  for(const d of scene.doors)if(!by('portal-'+d.id)){clonePart('portal-A','portal-'+d.id);clonePart('approach-A','approach-'+d.id);}
  const openIds=new Set([...scene.doors.map(d=>'portal-'+d.id),...scene.exploration.map(d=>'annex-door-'+d.id)]);
  for(const child of [...by('ports').children])if(!openIds.has(child.id))child.remove();
  for(const d of [...scene.doors,...scene.exploration]){
    const robot=!d.floors;
    const node=by((robot?'portal-':'annex-door-')+d.id);
    const authored=robot?(['B','D'].includes(d.id)?72:54):42;
    placePortal(node,d,d.clear/authored);
  }
  const lamps=by('groundLamps'),washer=by('flush-0').cloneNode(true);
  for(const node of [...lamps.children]){
    const d=scene.doors.find(g=>node.id==='approach-'+g.id);
    if(d){
      pose(node,d);
      const original='BD'.includes(d.id)?72:54;
      if(original!==d.clear)for(const lamp of node.querySelectorAll('.floorLamp')){
        const t=lamp.transform.baseVal.getItem(0).matrix;
        lamp.setAttribute('transform','translate('+xy(t.e*d.clear/original,t.f)+')');
      }
    }else node.remove();
  }
  scene.footlights.forEach((p,i)=>{
    const node=washer.cloneNode(true);node.id='flush-'+i;pose(node,p);node.querySelector('[data-washer]').dataset.washer=i;lamps.append(node);
  });
  placeEquipment(svg,scene);
  const engineering=by('engineering');
  for(const node of [...engineering.children])if(!['screen-bay','commentary','live-south','live-north'].includes(node.id))node.remove();
  pose(by('screen-bay'),anchors[0]);pose(by('commentary'),anchors[1]);
  ['live-south','live-north'].forEach((id,i)=>pose(by(id),stadium.rim.at(anchors[i].s,7)));
  scene.heads.forEach(([x,y],i)=>{
    const dx=scene.objective.x+(i?56:-60),dy=scene.objective.y;
    const a=Math.atan2(dy-y,dx-x)*180/Math.PI-90,l=Math.hypot(dx-x,dy-y);
    by('movingHead'+i).setAttribute('transform','translate('+xy(x,y)+')');
    by('headAngle'+i).setAttribute('transform','rotate('+a+')');
    by('cone'+i).setAttribute('d',`M-2 0L-35 ${l}Q0 ${l+10} 35 ${l}L2 0Z`);
    pose(by('cone'+i),{x,y,a});pose(by('pool'+i),{x:dx,y:dy,a:0});
  });
}
export function paintStadium(svg,stadium){
  structure(svg,stadium);
  apparatus(svg,stadium);
  return svg;
}
