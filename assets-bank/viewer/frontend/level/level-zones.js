import {drawInterior,paintEncounter} from './annex-interior.js';
import {InteriorTools} from './interior-tools.js';
import {contains} from './arena-geometry.js';
import {generateZone,routeZone,routeNames,kinds,roomLabel,themes,worldPoint,localPoint,zoneParts} from './level-model.js';
import {by,options,shape} from './level-dom.js';
export class ZoneEditor {
  constructor(host){
    this.host=host;this.art=false;
    Promise.all(['room-sets.svg','annex-art.svg'].map(async file=>{const response=await fetch(new URL(file,import.meta.url));if(!response.ok)throw Error('Décor indisponible.');
      const doc=new DOMParser().parseFromString(await response.text(),'image/svg+xml'),defs=document.importNode(doc.querySelector('defs'),true);
      for(const pattern of [...defs.querySelectorAll('pattern')]){const scaled=pattern.cloneNode(true);scaled.id='editor-'+pattern.id;scaled.setAttribute('patternTransform','scale(9)');defs.append(scaled);}
      by('map').prepend(defs);})).then(()=>{this.art=true;this.draw(this.sim);}).catch(e=>host.notice(e.message));
    this.gate='nord-est';this.room='entry';this.link=0;this.tool='move';this.sketch=[];this.visible=false;this.tab=false;
    this.interior=new InteriorTools(this);this.layout=null;
    options(by('zone-layout'),Object.entries(routeNames));by('zone-layout').onchange=()=>{this.layout=by('zone-layout').value;this.sync();};
    by('whole-zone').onclick=()=>host.frameZone(this.gate);by('focus-room').onclick=()=>host.frameRoom(this.gate,this.room);by('try-zone').onclick=()=>host.tryZone(this.gate);
    const change=(id,fn)=>by(id).onchange=fn;
    options(by('room-kind'),Object.entries(kinds));for(const id of ['room-theme','link-theme'])options(by(id),Object.entries(themes).map(([k,v])=>[k,v[0]]));
    change('zone-gate',()=>{this.gate=by('zone-gate').value;this.layout=null;this.room='entry';this.tool='move';this.sketch=[];this.interior.reset();this.sync();this.draw();host.frameZone(this.gate);});
    change('room',()=>{this.room=by('room').value;this.sync();this.draw();});
    change('link',()=>{this.link=+by('link').value;this.sync();this.draw();});
    const mod=(fn)=>host.mutate(p=>fn(p.level.zones[this.gate]));
    change('room-name',()=>mod(z=>{const n=z.nodes.find(r=>r.id===this.room),label=by('room-name').value.trim();if(label)n.label=label;else delete n.label;}));
    for(const [id,k] of [['room-kind','kind'],['room-theme','theme'],['room-w','w'],['room-h','h']])change(id,()=>mod(z=>{
      const n=z.nodes.find(r=>r.id===this.room),v=by(id).value;
      if(k==='w'||k==='h'){
        const next=+v;if(!by(id).reportValidity())throw Error('Dimension invalide.');
        if(n.outline){const axis=k==='w'?0:1;for(const pt of n.outline)pt[axis]*=next/n[k];}n[k]=next;
      }else n[k]=v;
    }));
    change('link-width',()=>{if(by('link-width').reportValidity())mod(z=>z.links[this.link].width=+by('link-width').value);});
    change('link-bend',()=>{if(by('link-bend').reportValidity())mod(z=>z.links[this.link].bend=+by('link-bend').value);});
    change('link-theme',()=>mod(z=>z.links[this.link].theme=by('link-theme').value));
    for(const [id,k] of [['room-count','count'],['zone-seed','seed']])change(id,()=>{
      if(by(id).reportValidity())mod(z=>{z.recipe??={seed:2048,count:Math.max(1,Math.min(18,z.nodes.length-1))};z.recipe[k]=+by(id).value;});
    });
    change('pin-zone',()=>mod(z=>z.pinned=by('pin-zone').checked));change('closed-zone',()=>mod(z=>z.locked=by('closed-zone').checked));
    by('generate-zone').onclick=()=>{const layout=by('zone-layout').value,seed=+by('zone-seed').value;
      if(!by('zone-seed').reportValidity()||(layout==='free'&&!by('room-count').reportValidity()))return;
      this.room='entry';this.layout=null;this.interior.reset();
      host.mutate(p=>{const z=p.level.zones[this.gate],next=layout==='free'?generateZone(seed,+by('room-count').value):routeZone(layout,host.routes(),seed);
        p.level.zones[this.gate]={...next,locked:z.locked};});host.frameZone(this.gate);};
    by('add-room').onclick=()=>{this.tool=this.tool==='place'?'move':'place';this.sync();};
    by('draw-room').onclick=()=>{this.tool=this.tool==='draw'?'move':'draw';this.sketch=[];this.sync();this.draw();};
    by('end-room').onclick=()=>{if(this.sketch.length<3)return;const ps=this.sketch;
      const xs=ps.map(p=>p[0]),ys=ps.map(p=>p[1]),w=Math.max(...xs)-Math.min(...xs),h=Math.max(...ys)-Math.min(...ys);
      const x=Math.min(...xs)+w/2,y=Math.min(...ys)+h/2;
      if(w<2||h<2||w>45||h>45){host.notice('Dimensions de salle : 2 à 45 m.');return;}
      this.add(x,y,w,h,ps.map(p=>[p[0]-x,p[1]-y]));
    };
    by('remove-room').onclick=()=>{if(this.room==='entry')return;const id=this.room;this.room='entry';
      mod(z=>{z.nodes=z.nodes.filter(n=>n.id!==id);z.links=z.links.filter(l=>l.a!==id&&l.b!==id);});};
    by('connect').onclick=()=>mod(z=>{const a=this.room,b=by('connect-room').value;
      if(!b||z.links.some(l=>[l.a,l.b].includes(a)&&[l.a,l.b].includes(b)))throw Error('Ces salles sont déjà reliées.');
      z.links.push({a,b,width:3,theme:'metal'});this.link=z.links.length-1;});
    by('disconnect').onclick=()=>mod(z=>z.links.splice(this.link,1));
  }
  get zone(){return this.host.plan().level.zones[this.gate];}
  frame(){return this.host.gates().find(g=>g.id===this.gate);}
  sync(){
    const gates=this.host.gates();if(!gates.length)return;
    this.gate=options(by('zone-gate'),gates.map(g=>[g.id,g.name||g.id]),this.gate);
    const z=this.zone;if(!z)return;
    const layout=this.layout||z.interior?.kind||'free';by('zone-layout').value=layout;by('count-label').hidden=layout!=='free';by('zone-seed').closest('label').hidden=!['free','numbered'].includes(layout);
    this.interior.sync(z.interior);
    this.room=options(by('room'),z.nodes.map(n=>[n.id,roomLabel(n)]),this.room);
    const obj=z.nodes.find(n=>n.id===this.room);
    if(this.tab)by('map-context').textContent=this.host.label(this.gate)+' / '+roomLabel(obj);
    by('room-name').value=roomLabel(obj);
    by('room-kind').value=obj.kind;by('room-theme').value=obj.theme;by('room-w').value=obj.w;by('room-h').value=obj.h;
    by('zone-seed').value=z.recipe?.seed??2048;by('room-count').value=z.recipe?.count??Math.max(1,Math.min(18,z.nodes.length-1));
    by('pin-zone').checked=z.pinned;by('closed-zone').checked=z.locked;by('generate-zone').disabled=z.pinned;
    by('remove-room').disabled=obj.id==='entry'||obj.anchor;
    for(const id of ['room-w','room-h','room-kind','room-theme'])by(id).closest('label').hidden=!!obj.anchor;
    const connected=new Set(z.links.flatMap(e=>e.a===obj.id?[e.b]:e.b===obj.id?[e.a]:[]));
    const available=z.nodes.filter(n=>n!==obj&&!connected.has(n.id));
    options(by('connect-room'),available.map(n=>[n.id,roomLabel(n)]),by('connect-room').value);by('connect').disabled=!available.length;by('connect-room').disabled=!available.length;
    const roomName=id=>roomLabel(z.nodes.find(n=>n.id===id));
    this.link=+options(by('link'),z.links.flatMap((e,i)=>e.guide?[]:[[String(i),roomName(e.a)+' → '+roomName(e.b)]]),String(this.link));
    const link=by('link').value?z.links[this.link]:null;by('link-bend').value=link?.bend??0;by('link-width').value=link?.width??3;by('link-theme').value=link?.theme??'metal';
    by('passage-settings').hidden=!link;
    for(const id of ['link-width','link-bend','link-theme','disconnect'])by(id).disabled=!link;
    by('end-room').hidden=this.tool!=='draw';by('end-room').disabled=this.sketch.length<3;
    by('draw-room').setAttribute('aria-pressed',this.tool==='draw');by('add-room').setAttribute('aria-pressed',this.tool==='place');
    by('zone-hint').textContent=this.tool==='draw'?'Touche chaque sommet sur la carte, puis ferme la salle.':this.tool==='place'?'Touche la carte pour placer une salle reliée à '+roomLabel(obj)+'.':
      obj.anchor?'Ce repère appartient au parcours. Ouvre « Décor, caisses et murs » pour le retoucher.':'Glisse une salle sur la carte pour la déplacer avec ses passages.';
  }
  add(x,y,w=8,h=6,outline){
    const from=this.room;let i=1;while(this.zone.nodes.some(n=>n.id==='r'+i))i++;
    const id='r'+i;this.room=id;this.tool='move';this.sketch=[];
    this.host.mutate(p=>{const z=p.level.zones[this.gate];z.nodes.push({id,x,y,w,h,kind:'room',theme:'metal',...(outline?{outline}:{})});z.links.push({a:from,b:id,width:2.5,theme:'metal'});});
  }
  down(e,p){
    if(this.tool!=='move')return false;
    const prop=e.target.closest('[data-object],[data-furniture],[data-crate]');
    if(prop&&prop.dataset.gate!==this.gate&&this.host.plan().level.zones[prop.dataset.gate]){
      this.gate=prop.dataset.gate;this.layout=null;this.room='entry';this.interior.reset();this.sync();
    }
    const gate=this.frame();if(!gate)return false;
    if(this.interior.down(e,localPoint(gate,p)))return true;
    const tag=e.target.closest('[data-room]');
    const obj=tag&&this.host.plan().level.zones[tag.dataset.gate]?.nodes.find(n=>n.id===tag.dataset.room);
    if(!obj||obj.id==='entry'||obj.anchor)return false;
    this.gate=tag.dataset.gate;this.room=obj.id;
    this.drag={id:e.pointerId,x:obj.x,y:obj.y,start:localPoint(this.frame(),p),screen:[e.clientX,e.clientY],slop:e.pointerType==='touch'?7:3,before:structuredClone(this.host.plan())};
    this.sync();this.draw();return true;
  }
  tap(target,p){
    const hit=target.closest('[data-gate]');
    if(this.tool==='move'&&hit&&this.gate!==hit.dataset.gate){this.gate=hit.dataset.gate;this.room='entry';this.layout=null;this.interior.reset();this.sync();this.draw();}
    const gate=this.frame();if(!gate)return;
    const q=localPoint(gate,p);
    if(this.tool==='place'){this.add(...q);return;}
    if(this.tool==='draw'){if(this.sketch.length<64)this.sketch.push(q);this.sync();this.draw();return;}
    if(this.interior.tapWall(target,q))return;
    const passage=target.closest('[data-link]');
    if(passage){this.link=+passage.dataset.link;this.sync();this.draw();by('passage-settings').closest('details').open=true;by('link').focus({preventScroll:true});by('link').scrollIntoView({block:'nearest'});return;}
    const tag=target.closest('[data-room]');if(!tag){
      if(this.zone.interior){const n=this.zone.nodes.filter(n=>n.anchor).sort((a,b)=>Math.hypot(a.x-q[0],a.y-q[1])-Math.hypot(b.x-q[0],b.y-q[1]))[0];
        if(n&&Math.hypot(n.x-q[0],n.y-q[1])<6){this.room=n.id;this.sync();this.draw();}}
      return;}
    this.gate=tag.dataset.gate;this.room=tag.dataset.room;
    this.sync();this.draw();
  }
  move(e,p){if(!this.drag||e.pointerId!==this.drag.id)return false;
    if(!this.drag.moved&&Math.hypot(e.clientX-this.drag.screen[0],e.clientY-this.drag.screen[1])<=this.drag.slop)return true;
    const q=localPoint(this.frame(),p),n=this.zone.nodes.find(n=>n.id===this.room);
    n.x=Math.round((this.drag.x+q[0]-this.drag.start[0])*100)/100;n.y=Math.round((this.drag.y+q[1]-this.drag.start[1])*100)/100;this.drag.moved=true;this.draw();return true;
  }
  up(cancel=false){const drag=this.drag;this.drag=null;if(drag?.moved)this.host.finishDrag(drag.before,cancel);}
  paint(sim){for(const {view,trial,eyes} of this.encounters||[]){
    if(trial.boss)paintEncounter(view,trial);
    eyes.forEach((eye,i)=>{const a=sim.crew[i],q=localPoint(trial.gate,[a.x,a.y]),radius=q[1]>=0?Math.max(0,12-1.6*Math.hypot(q[0],q[1])):12+Math.min(3,-q[1]);
      eye.setAttribute('cx',a.x);eye.setAttribute('cy',a.y);eye.setAttribute('r',radius*9);});
  }}
  near(g,sim){
    const q=localPoint(g,[sim.actor.x,sim.actor.y]);return q[1]<4&&Math.abs(q[0])<7||sim.parts.some(p=>p.gate===g.id&&contains(sim.actor.x,sim.actor.y,p.points));
  }
  draw(sim){
    this.sim=sim;this.encounters=[];
    const textures={metal:'ax-tiles',glass:'set-pavers',snow:'set-frost',sand:'set-sand',western:'set-timber'};
    const props={metal:'ax-cabinet',glass:'set-glass-bench',snow:'set-pine',sand:'set-wheel',western:'set-saloon-front'};
    const group=by('zone-layer');group.replaceChildren();if(sim)group.setAttribute('clip-path','url(#annex-exterior)');else group.removeAttribute('clip-path');if(!this.visible&&!this.tab&&!sim)return;
    for(const g of this.host.gates()){
      const z=this.host.plan().level.zones[g.id];if(!z)continue;
      if(sim&&(!sim.open.has(g.id)||!this.near(g,sim)))continue;
      if(z.interior){
        const route=z.interior,crates=route.crates.map(c=>({...c,taken:sim?.loot.has(key(g.id,c.id)),pending:sim&&!sim.cacheAvailable({site:key(g.id,c.room)})})),state=sim?.bosses?.get(g.id);
        const boss=route.boss?(state||{phase:'idle',age:0,hp:7}):null;
        const trial={gate:g,scene:{unit:9},route,kind:route.kind,crates,boss};
        let base=group,eyes=[];
        if(sim){
          const maskId='annex-sight-'+g.id,mask=shape(group,'clipPath',{id:maskId,clipPathUnits:'userSpaceOnUse'});
          eyes=sim.crew.map(()=>shape(mask,'circle',{r:0}));base=shape(group,'g',{'clip-path':'url(#'+maskId+')'});
        }
        const view=drawInterior(base,trial);paintEncounter(view,trial);this.encounters.push({view,trial,eyes});
      }
      const pieces=zoneParts(g,z).filter(p=>!['landmark','interior'].includes(p.kind));
      const extension=pieces.filter(p=>p.kind!=='threshold');
      if(extension.length){for(const [stroke,width] of [['#172c32',7],['#849392',3]])for(const p of extension)
        shape(group,'polygon',{points:p.points.map(q=>q.join(',')).join(' '),fill:'#3c5156',stroke,'stroke-width':width,'stroke-linejoin':'round','pointer-events':'none'});}
      for(const part of pieces){
        if(['interior','landmark'].includes(part.kind)||(part.kind==='threshold'&&(!sim||z.interior)))continue;
        const chosen=!sim&&this.tab&&g.id===this.gate&&(part.kind==='link'?+part.id===this.link:part.id===this.room);
        const pts=part.kind==='threshold'?[[-1.9,-1.7],[1.9,-1.7],[1.9,0],[-1.9,0]].map(v=>worldPoint(g,...v)):part.points;
        const attrs={points:pts.map(p=>p.join(',')).join(' '),fill:this.art?'url(#editor-'+textures[part.theme]+')':themes[part.theme][1],stroke:chosen?'#f4cb83':'none','stroke-width':chosen?2:0,'stroke-linejoin':'round'};
        if(part.kind!=='link'&&part.kind!=='threshold')Object.assign(attrs,{'data-room':part.id,'data-gate':g.id});
        if(part.kind==='link')Object.assign(attrs,{'data-link':part.id,'data-gate':g.id});
        shape(group,'polygon',attrs);
        if(this.art&&!['link','junction','threshold'].includes(part.kind)){
          const n=z.nodes.find(r=>r.id===part.id),[x,y]=worldPoint(g,n.x,n.y),clip='room-clip-'+g.id+'-'+part.id;
          const cp=shape(group,'clipPath',{id:clip});shape(cp,'polygon',{points:attrs.points});
          const dressing=shape(group,'g',{'pointer-events':'none','clip-path':'url(#'+clip+')'});
          const scale=part.theme==='metal'?0.55:Math.min(7,n.w*.8);
          const [px,py]=worldPoint(g,n.x,n.y-n.h*.32);
          shape(dressing,'use',{href:'#'+props[part.theme],transform:'translate('+px+' '+py+') rotate('+g.a+') scale('+scale+')'});
          if(part.theme==='glass'||part.theme==='snow'){const [qx,qy]=worldPoint(g,n.x+n.w*.32,n.y+n.h*.26);
            shape(dressing,'use',{href:part.theme==='glass'?'#set-rosette':'#set-skis',transform:'translate('+qx+' '+qy+') rotate('+g.a+') scale(5.5)'});}
        }
      }
      if(this.tab&&!sim&&g.id===this.gate&&z.interior)this.interior.draw(group,g);
      for(const n of z.nodes){const [x,y]=worldPoint(g,n.x,n.y);
        if(this.tab&&!sim&&!n.anchor){shape(group,'text',{x,y,'text-anchor':'middle'},roomLabel(n));}
        if(sim&&!n.anchor&&sim.rewards.has(key(g.id,n.id))&&!sim.loot.has(key(g.id,n.id)))shape(group,'rect',{x:x-5,y:y-4,width:10,height:8,fill:'#f2c776',stroke:'#83522d'});
      }
    }
    if(this.tab&&this.sketch.length&&this.frame())shape(group,'polyline',{points:this.sketch.map(q=>worldPoint(this.frame(),...q).join(',')).join(' '),stroke:'#ffcf7e',fill:'none','stroke-width':3});
  }
}
const key=(a,b)=>a+'/'+b;
