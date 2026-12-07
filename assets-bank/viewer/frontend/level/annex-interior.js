const ns='http://www.w3.org/2000/svg';
export function svgNode(parent,tag,attributes={}) {
  const item=document.createElementNS(ns,tag);
  for (const [key,value] of Object.entries(attributes)) item.setAttribute(key,value);
  parent.append(item);
  return item;
}

export const pathFor=points=>'M'+points.map(pair=>pair.join(' ')).join('L')+'Z';
const transform=point=>'translate('+point.join(' ')+')';

const finishes={
  glass:{floor:'set-pavers',approach:'set-pavers',trim:'#91b89a',prop:'set-rosette'},
  saloon:{floor:'set-timber',approach:'set-sand',trim:'#e2b474',prop:'set-wheel'},
  ice:{floor:'set-frost',approach:'set-frost',trim:'#d8e6e2',prop:'set-snowbank'}
};
function sprite(layer,id,x,y,scale=1,angle=0){
  return svgNode(layer,'use',{href:'#'+id,transform:'translate('+x+' '+y+') rotate('+angle+') scale('+scale+')'});
}
function generatedScenery(outer,route,gateAngle,walkClip){
  const layer=svgNode(outer,'g',{'clip-path':'url(#'+walkClip+')','fill-rule':'nonzero'});
  const roomAt=([x,y])=>route.rooms.find(r=>r.x===x && r.y===y);
  for(const p of route.passages){
    const [x,y]=p.from,dx=p.to[0]-x,dy=p.to[1]-y;
    const a=roomAt(p.from),b=roomAt(p.to);
    const halfRoom=r=>r?(dx?r.width:r.height)/2:0;
    const start=halfRoom(a),end=Math.hypot(dx,dy)-halfRoom(b),mid=(start+end)/2;
    const strip=svgNode(layer,'g',{transform:transform(p.from)+' rotate('+Math.atan2(dy,dx)*180/Math.PI+')'});
    const side=p.width/2;
    svgNode(strip,'path',{d:'M'+start+' '+(.36-side)+'H'+end,stroke:'#b4b5a0','stroke-width':.12,'stroke-dasharray':'.85 .52'});
    if(p.width>=4){
      svgNode(strip,'path',{d:'M'+start+' '+(side-.49)+'H'+end,stroke:'url(#ax-grate)','stroke-width':.34});
      svgNode(strip,'path',{d:'M'+mid+' '+(.18-side)+'v'+(p.width-.36),stroke:'#738481','stroke-width':.12});
    }
    sprite(strip,'ax-strip',mid,.35-side,p.width>=4?.86:.5);
    for(const [room,edge,angle] of [[a,start,0],[b,end,180]]){
      if(!room)continue;
      const fade=Math.min(6,(end-start-2.5)/(a&&b?2:1));
      const approach=svgNode(strip,'g',{class:'mixed-scenery',transform:'translate('+edge+' 0) rotate('+angle+')'});
      const style=finishes[room.id];
      svgNode(approach,'rect',{x:-.03,y:-side,width:fade+.03,height:p.width,fill:'url(#'+style.approach+')',mask:'url(#set-passage-fade)'});
      sprite(approach,style.prop,fade*.33,side-.32,.29,-24);
      if(fade>4)sprite(approach,style.prop,fade*.66,.32-side,.18,60);
    }
  }
  for(const room of route.rooms){
    const {x,y,width,height,id}=room,style=finishes[id],hw=width/2,hh=height/2;
    const roomArt=svgNode(layer,'g',{class:'mixed-scenery',transform:transform([x,y])});
    svgNode(roomArt,'rect',{x:-hw,y:-hh,width,height,fill:'url(#'+style.floor+')'});
    const [nx,ny]=room.wall,angle=Math.atan2(nx,-ny)*180/Math.PI;
    const depth=nx?hw:hh,span=nx?height:width;
    const wall=svgNode(roomArt,'g',{transform:'translate('+nx*(depth-1.3)+' '+ny*(depth-1.3)+') rotate('+angle+')'});
    svgNode(wall,'path',{d:'M'+(.38-span/2)+' .2V-.75H'+(span/2-.38)+'V.2',fill:'none',stroke:style.trim,'stroke-width':.16});
    if(id==='saloon'){
      const upsideDown=Math.cos((angle+gateAngle)*Math.PI/180)<0;
      sprite(wall,'set-saloon-front',0,.38,Math.min(.9,(span-1)/7.6),upsideDown?180:0);
      sprite(roomArt,'set-wheel',hw-.8,hh-.8,.46);
    }else if(id==='glass'){
      sprite(wall,'set-glass',0,0,Math.min(.92,(span-1)/5.6));
      sprite(roomArt,'set-rosette',hw-.85,hh-.82,.58,27);sprite(roomArt,'set-flower',hw-.8,hh-.91,.46);
      sprite(roomArt,'set-vine',.72-hw,1.12-hh,.52,104);
    }else{
      sprite(wall,'set-snowbank',0,0,Math.min(1,(span-1)/4.6));
      sprite(wall,'set-hall-rib',.55-span/2,1.7,.54);
      const reverse=svgNode(wall,'g',{transform:'scale(-1 1)'});
      sprite(reverse,'set-hall-rib',.55-span/2,1.7,.54);
      sprite(roomArt,'set-pine',hw-1,hh-1,.69);sprite(roomArt,'set-skis',hw-1.48,1-hh,.63,38);
    }
  }
}

export function drawInterior(layer,trial) {
  const g=trial.gate, route=trial.route,walkClip='annex-floor-'+g.id,sillClip='annex-sill-'+g.id;
  const frame=svgNode(layer,'g',{'data-gate':g.id,transform:'translate('+g.x+' '+g.y+') rotate('+g.a+') scale('+trial.scene.unit+')'});
  const left=Math.min(route.mapBox[0],...route.outline.map(p=>p[0])),top=Math.min(route.mapBox[1],...route.outline.map(p=>p[1])),width=Math.max(route.mapBox[0]+route.mapBox[2],...route.outline.map(p=>p[0]))-left;
  const doorway=svgNode(frame,'clipPath',{id:sillClip,clipPathUnits:'userSpaceOnUse'});
  svgNode(doorway,'rect',{x:left-1,y:top-1,width:width+2,height:route.sillY-top+1});
  const outer=svgNode(frame,'g',{'clip-path':'url(#'+sillClip+')'});
  const floor=[route.outline,...(route.islands||[])].map(pathFor).join(' ');
  outer.setAttribute('fill-rule','evenodd');
  const clip=svgNode(outer,'clipPath',{id:walkClip});
  svgNode(clip,'path',{d:floor,'clip-rule':'evenodd'});
  function scenery(part) {
    const clipped=svgNode(outer,'g',{'clip-path':'url(#'+walkClip+')',class:'mixed-scenery','fill-rule':'nonzero'});
    svgNode(clipped,'use',{href:'#set-'+trial.kind+'-'+part});
  }
  svgNode(outer,'path',{d:floor,fill:'#2b363d',stroke:'#182c34','stroke-width':.96,'stroke-linejoin':'round'});
  svgNode(outer,'path',{d:floor,fill:'url(#ax-tiles)',stroke:'#829394','stroke-width':.32,'stroke-linejoin':'round'});
  if(route.number)generatedScenery(outer,route,g.a,walkClip);else scenery('floor');
  svgNode(outer,'path',{d:floor,fill:'none',stroke:'#d2b58a','stroke-width':.09,'stroke-linejoin':'round'});
  svgNode(outer,'use',{href:'#ax-common'});
  if(route.number)svgNode(outer,'path',{d:'M-1-11.18H1',stroke:'url(#ax-hazard)','stroke-width':.4});
  else svgNode(outer,'use',{href:'#ax-'+trial.kind});
  for(const [i,[shape,x,y]] of route.furniture.entries()) svgNode(outer,'use',{href:'#ax-'+shape,x,y,'data-furniture':i,'data-gate':g.id});
  if(route.number){
    const props=svgNode(outer,'g',{class:'mixed-scenery','clip-path':'url(#'+walkClip+')'});
    for(const [,x,y] of route.furniture){
      const room=route.rooms.find(r=>Math.abs(x-r.x)<r.width/2 && Math.abs(y-r.y)<r.height/2);
      if(room)sprite(props,{saloon:'set-barrel',glass:'set-glass-bench',ice:'set-snowbank'}[room.id],x,y,room.id==='ice'?.65:.93);
    }
  }else scenery('details');
  const caches=trial.crates.map(crate=>{
    const group=svgNode(outer,'g',{transform:transform(crate.at),'data-crate':crate.id,'data-gate':g.id});
    svgNode(group,'rect',{x:-1.12,y:-.88,width:2.24,height:1.76,rx:.24,stroke:'#e9cd8c','stroke-width':.08,fill:'#344347'});
    svgNode(group,'use',{href:'#annex-crate',transform:'scale(.13)'});
    const indicator=svgNode(group,'circle',{cx:.76,cy:-.56,r:.13,fill:'#a2f3be'});
    return {group,indicator};
  });
  let boss=null;
  if (trial.boss) {
    const group=svgNode(outer,'g',{transform:transform(route.boss)});
    const warning=svgNode(group,'circle',{r:4.5,stroke:'#ff795a','stroke-width':.18,'stroke-dasharray':'.5 .18',fill:'#dd5d46','fill-opacity':.14});
    const wave=svgNode(group,'circle',{r:.01,stroke:'#ffe1a0','stroke-width':.34,fill:'none'});
    const body=svgNode(group,'use',{href:'#bot-heavy',transform:'scale(.19)','data-object':'boss','data-gate':g.id});
    svgNode(group,'rect',{x:-1.6,y:-2.05,width:3.2,height:.25,rx:.08,fill:'#28383c'});
    const hp=svgNode(group,'rect',{x:-1.6,y:-2.05,width:3.2,height:.25,rx:.08,fill:'#ffaf86'});
    boss={warning,wave,body,hp};
  }
  return {caches,boss};
}

export function paintEncounter(view,trial) {
  const state=trial.boss;
  view.caches.forEach(({group,indicator},i)=>{
    const crate=trial.crates[i];
    group.style.display=crate.pending?'none':'';
    group.style.opacity=crate.taken?'.49':'1';
    indicator.style.fill=crate.taken?'#576d6e':crate.guarded && state?.hp?'#ff8b76':'#b0ffd1';
  });
  if (!state) return;
  const {warning,wave,hp,body}=view.boss;
  warning.style.display=state.phase==='warning'?'':'none';
  wave.style.display=state.phase==='impact'?'':'none';
  if (state.phase==='warning') warning.setAttribute('fill-opacity',(.1+.32*Math.min(1,state.age/1.15)).toFixed(2));
  if (state.phase==='impact') wave.setAttribute('r',Math.max(.05,4.5*Math.min(1,state.age/.32)).toFixed(2));
  hp.setAttribute('width',(3.2*state.hp/7).toFixed(2));
  body.style.opacity=state.hp?'1':'.32';
}

