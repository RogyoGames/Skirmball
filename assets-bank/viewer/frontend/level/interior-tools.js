import {by,options,shape,editorRoot} from './level-dom.js';
import {outlineIsSimple} from './trace-path.js';
import {contains} from './arena-geometry.js';

export class InteriorTools {
  constructor(zones){
    this.zones=zones;this.host=zones.host;this.reset();
    by('interior-tools').ontoggle=()=>zones.draw(zones.sim);
    by('interior-object').onchange=()=>{this.object=by('interior-object').value;this.sync(this.route);zones.draw();};
    by('interior-ring').onchange=()=>{this.ring=by('interior-ring').value;this.point=-1;this.sync(this.route);zones.draw();};
    by('edit-ring').onchange=()=>{this.point=-1;this.sync(this.route);zones.draw();};
    for(const [id,axis] of [['interior-x',0],['interior-y',1]])by(id).onchange=()=>{if(by(id).reportValidity())this.edit(r=>{const p=this.at(r);p[axis]=+by(id).value;this.set(r,p);});};
    by('crate-stock').onchange=()=>this.edit(r=>{const list=by('crate-stock').value.split(',').map(s=>s.trim()).filter(Boolean);if(!list.length)throw Error('Ajoute un équipement dans la caisse.');r.crates[+this.object.split(':')[1]].items=list;});
    for(const [btn,kind] of [['add-cabinet','cabinet'],['add-spool','spool']])by(btn).onclick=()=>this.edit(r=>{const room=zones.zone.nodes.find(n=>n.id===zones.room);
      this.object='prop:'+r.furniture.length;r.furniture.push([kind,room.x,room.y]);});
    by('delete-prop').onclick=()=>this.edit(r=>{if(this.object.startsWith('prop:'))r.furniture.splice(+this.object.split(':')[1],1);this.object='';});
    by('remove-vertex').onclick=()=>this.remove();
    editorRoot.addEventListener('keydown',e=>{if(e.key==='Delete'&&this.zones.tab&&by('interior-tools').open&&by('edit-ring').checked&&!e.target.closest?.('input,textarea,select')&&this.point>=0){this.remove();e.preventDefault();}});
  }
  reset(){this.object='';this.ring='outer';this.point=-1;this.drag=null;}
  get route(){return this.zones.zone?.interior;}
  ringPoints(r){return this.ring==='outer'?r.outline:r.islands[+this.ring];}
  edit(fn){this.host.mutate(p=>fn(p.level.zones[this.zones.gate].interior));}
  at(r){const [kind,i]=this.object.split(':');return kind==='prop'?r.furniture[i]?.slice(1):kind==='crate'?[...r.crates[i].at]:kind==='boss'?[...r.boss]:null;}
  set(r,point){if(!contains(...point,r.outline)||r.islands.some(h=>contains(...point,h)))throw Error('Place cet élément sur le sol du parcours.');
    const [kind,i]=this.object.split(':');if(kind==='prop')r.furniture[i]=[r.furniture[i][0],...point];else if(kind==='crate')r.crates[i].at=point;else r.boss=point;}
  sync(r){
    by('interior-tools').hidden=!r;if(!r)return;
    const items=r.crates.map((c,i)=>['crate:'+i,'Caisse · '+c.items.join(' / ')]);
    items.push(...r.furniture.map(([kind],i)=>['prop:'+i,(kind==='cabinet'?'Armoire ':'Bobine ')+(i+1)]));if(r.boss)items.push(['boss','Boss']);
    this.object=options(by('interior-object'),items,this.object);
    const pt=this.at(r);for(const [id,i] of [['interior-x',0],['interior-y',1]]){by(id).value=pt?.[i]??0;by(id).disabled=!pt;}
    by('delete-prop').disabled=!this.object.startsWith('prop:');const crate=this.object.startsWith('crate:')?r.crates[+this.object.split(':')[1]]:null;
    by('stock-label').hidden=!crate;by('crate-stock').value=crate?.items.join(', ')||'';
    this.ring=options(by('interior-ring'),[['outer','Mur extérieur'],...r.islands.map((_,i)=>[String(i),'Îlot '+(i+1)])],this.ring);
    by('remove-vertex').disabled=!by('edit-ring').checked||this.point<0||this.ringPoints(r).length<=3;
  }
  remove(){if(!this.route||this.point<0)return;this.edit(r=>{const points=this.ringPoints(r);if(points.length<=3||points[this.point][1]>-2.4)throw Error('Le seuil reste raccordé à la porte.');
    points.splice(this.point,1);if(!outlineIsSimple(points))throw Error('Le mur se croise.');this.point=-1;});}
  tapWall(target,q){
    const tag=target.closest('[data-wall]');
    if(this.route&&by('interior-tools').open&&by('edit-ring').checked&&tag?.dataset.gate===this.zones.gate){
      this.edit(r=>{const ring=this.ringPoints(r);if(q[1]>-2.4)throw Error('Le seuil reste raccordé à la porte.');
        let best=Infinity,at=-1;ring.forEach((v,i)=>{const b=ring[(i+1)%ring.length],dx=b[0]-v[0],dy=b[1]-v[1],t=Math.max(0,Math.min(1,((q[0]-v[0])*dx+(q[1]-v[1])*dy)/(dx*dx+dy*dy||1))),dist=Math.hypot(q[0]-v[0]-t*dx,q[1]-v[1]-t*dy);if(dist<best){at=i+1;best=dist;}});
        ring.splice(at,0,q);if(!outlineIsSimple(ring))throw Error('Le mur se croise.');this.point=at;});return true;
    }
    return false;
  }
  down(e,q){
    if(!this.route)return false;
    const tag=e.target.closest('[data-vertex],[data-object],[data-furniture],[data-crate]');
    if(!tag||tag.dataset.gate!==this.zones.gate)return false;
    by('interior-tools').open=true;
    const vertex=tag.hasAttribute('data-vertex');
    if(vertex){this.point=+tag.dataset.vertex;if(this.ringPoints(this.route)[this.point][1]>-2.4)return true;}
    else{this.object=tag.dataset.object||(tag.hasAttribute('data-furniture')?'prop:'+tag.dataset.furniture:'crate:'+this.route.crates.findIndex(c=>c.id===tag.dataset.crate));}
    this.drag={id:e.pointerId,vertex,before:structuredClone(this.host.plan()),start:q,screen:[e.clientX,e.clientY],slop:e.pointerType==='touch'?7:3,
      initial:vertex?[...this.ringPoints(this.route)[this.point]]:this.at(this.route),moved:false};
    this.sync(this.route);this.zones.draw();return true;
  }
  move(e,q){const d=this.drag;if(!d||d.id!==e.pointerId)return;
    if(!d.moved&&Math.hypot(e.clientX-d.screen[0],e.clientY-d.screen[1])<=d.slop)return;
    const pos=d.initial.map((v,i)=>Math.round((v+q[i]-d.start[i])*100)/100);
    if(d.vertex){if(pos[1]>-.65)return;this.ringPoints(this.route)[this.point]=pos;}
    else{try{this.set(this.route,pos);}catch{return;}}d.moved=true;this.sync(this.route);this.zones.draw();}
  up(cancel){const d=this.drag;this.drag=null;if(!d?.moved)return;
    if(d.vertex&&!outlineIsSimple(this.ringPoints(this.route)))cancel=true;this.host.finishDrag(d.before,cancel);}
  draw(layer,g){
    if(!by('interior-tools').open)return;const r=this.route,group=shape(layer,'g',{transform:'translate('+g.x+' '+g.y+') rotate('+g.a+') scale(9)'});
    if(by('edit-ring').checked){const pts=this.ringPoints(r);shape(group,'polygon',{points:pts.map(p=>p.join(',')).join(' '),fill:'none',stroke:'#c7f1df','stroke-width':.35,'data-wall':1,'data-gate':g.id,'pointer-events':'stroke'});
      pts.forEach(([cx,cy],i)=>shape(group,'circle',{cx,cy,r:i===this.point?.45:.24,fill:i===this.point?'#ffcd79':'#9ee3c9','data-vertex':i,'data-gate':g.id}));}
    const p=this.at(r);if(p)shape(group,'circle',{cx:p[0],cy:p[1],r:1.55,fill:'transparent',stroke:'#ffcf7e','stroke-width':.14,'data-object':this.object,'data-gate':g.id});
  }
}
