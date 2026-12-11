// Bake the approved Stadium artwork and its colliders from the same resolved plan.
import {mkdir,readFile,writeFile} from 'node:fs/promises';
import {resolve} from 'node:path';
import {browser} from '../../assets-bank/tests/viewer/cdp.mjs';
const id=process.argv[2];
if(!/^[a-f0-9-]{36}$/.test(id))throw Error('Expected the active verification space');
const motionOnly=process.argv.includes('--motion');
const hatchesOnly=process.argv.includes('--hatches');
const output=process.argv.find(arg=>arg.startsWith('--output='))?.slice('--output='.length);
const space=resolve('tmp',id);
const runtime=async name=>JSON.parse(await readFile(resolve(space,'runtime',name+'.json'),'utf8'));
const c=await browser((await runtime('browser')).port);
const dest=resolve(output ?? 'unreal/Content/StadiumMedia');
await mkdir(dest,{recursive:true});
try{
 const url=(await runtime('fixture-host')).url;
 await c.send('Page.navigate',{url:url+'stadium/stadium.html'});
 for(let attempt=0;attempt<80&&!await c.evaluate('!!document.querySelector("#map")');attempt++)await new Promise(r=>setTimeout(r,100));
 await c.evaluate('void (('+bake.toString()+')('+JSON.stringify(motionOnly)+','+JSON.stringify(hatchesOnly)+').then(result => { window.stadiumExport = result; }, error => { window.stadiumExportError = String(error.stack || error); }))');
 const deadline=Date.now()+600000;
 while(!await c.evaluate('Boolean(window.stadiumExport || window.stadiumExportError)')){
  if(Date.now()>deadline)throw Error('Stadium export exceeded ten minutes');
  await new Promise(resolve=>setTimeout(resolve,300));
 }
 const failure=await c.evaluate('window.stadiumExportError');
 if(failure)throw Error(failure);
 const names=await c.evaluate('Object.keys(window.stadiumExport.pictures)');
 for(const name of names){
  const encoded=await c.evaluate('window.stadiumExport.pictures['+JSON.stringify(name)+']');
  await writeFile(resolve(dest,name+'.png'),Buffer.from(encoded.split(',')[1],'base64'));
 }
 const layout=await c.evaluate('window.stadiumExport.layout');
 if(layout)await writeFile(resolve(dest,'Court.json'),JSON.stringify(layout));
 console.log(names.length+' stadium textures exported');
}finally{await c.close();}

async function bake(motionOnly,hatchesOnly){
 const [{ballGeometry,ballPlan},{StadiumDrawing},{Locker},{createGoalNet},{Handling}]=await Promise.all([
 import('./plan.js'),import('./drawing.js'),import('./match/locker.js'),import('./goal-net-model.js'),import('./match/handling.js')]);
 const read=async n=>(await fetch(n)).text();
 const source=new DOMParser().parseFromString(await read('../level/arena.svg'),'image/svg+xml');
 const svg=document.querySelector('#map'),plan=ballPlan(),g=ballGeometry(plan);
 const art=new StadiumDrawing(svg,source);art.rebuild(g,plan);
 const xml=n=>new XMLSerializer().serializeToString(n);
 const pic=async markup=>{const image=new Image();const url=URL.createObjectURL(new Blob([markup],{type:'image/svg+xml'}));try{image.src=url;await image.decode();return image;}finally{URL.revokeObjectURL(url);}};
 const resin=await read('./resin-floor.svg');
 svg.querySelector('#stadium-resin').setAttribute('href','data:image/svg+xml;charset=utf-8,'+encodeURIComponent(resin));
 const lift=art.kickoffMount.ball.cloneNode(true),pad=art.kickoffMount.rising.closest('[aria-label]').cloneNode(true);
 art.handles.remove();art.kickoffMount.ball.remove();art.kickoffMount.rising.remove();
 svg.querySelectorAll('foreignObject').forEach(n=>n.remove());
 const ns='http://www.w3.org/2000/svg',style=document.createElementNS(ns,'style');
 style.textContent='.apron-slabs{filter:brightness(.7)}.floor-neon,.gate-emission{opacity:0}';svg.append(style);
 const seats=document.createElementNS(ns,'g');
 for(const s of art.seats){const n=document.createElementNS(ns,'use');n.setAttribute('href','#stadium-chair');n.setAttribute('transform','translate('+s.x+' '+s.y+') rotate('+s.a+')');seats.append(n);}
 svg.insertBefore(seats,art.ports);
 const v=svg.viewBox.baseVal,W=v.width,H=v.height;
 const canvas=(w,h)=>{const a=document.createElement('canvas');a.width=w;a.height=h;return a;};
 const pictures={};
 const wrap=(viewBox,width,height,inner)=>'<svg xmlns="'+ns+'" viewBox="'+viewBox+'" width="'+width+'" height="'+height+'">'+inner+'</svg>';
 const slice=async (name,box,inner)=>{const [x,y,w,h]=box,scale=3,a=canvas(w*scale,h*scale);a.getContext('2d').drawImage(await pic(wrap(box.join(' '),a.width,a.height,inner)),0,0);pictures[name]=a.toDataURL();};
 const defs=[...svg.querySelectorAll(':scope > defs')].map(xml).join('');
 const cell=256,columns=8;
 const kickoff=canvas(columns*cell,4*cell),kickoffContext=kickoff.getContext('2d');
 const under=pad.querySelector('[data-carriage] use:last-child');
 const shell=lift.querySelector('[id]').cloneNode(true);
 shell.id='delivered-shell';
 const shellDefs='<defs>'+xml(shell)+'</defs>';
 under?.setAttribute('href','#delivered-shell');
 for(let frame=0;frame<32;frame++){
  const t=frame/31,opening=Math.min(1,t/.29,(1-t)/.34),rise=Math.min(1,t/.54);
  for(const leaf of pad.querySelectorAll('[data-leaf]'))leaf.setAttribute('transform','translate(0 '+(Number(leaf.dataset.leaf)*15*opening)+')');
  under?.setAttribute('opacity',t<.54?1:0);
  under?.setAttribute('transform','scale('+(.66+.34*rise)+')');
  lift.setAttribute('opacity',t>=.54?1:0);
  const image=await pic(wrap('-18 -18 36 36',cell,cell,defs+shellDefs+xml(pad)+xml(lift)));
  kickoffContext.drawImage(image,(frame%columns)*cell,Math.floor(frame/columns)*cell);
 }
 pictures.Kickoff=kickoff.toDataURL();
 // The sheet also ships for courts that place equipment lifts.
 {
  const hatch=art.hatch.cloneNode(true),sheet=canvas(columns*cell,2*cell),context=sheet.getContext('2d');
  for(let frame=0;frame<16;frame++){
   for(const leaf of hatch.querySelectorAll('[data-leaf]'))leaf.setAttribute('transform','translate(0 '+(Number(leaf.dataset.leaf)*15*(frame/15))+')');
   const image=await pic(wrap('-18 -18 36 36',cell,cell,defs+xml(hatch)));
   context.drawImage(image,(frame%columns)*cell,Math.floor(frame/columns)*cell);
  }
  pictures.EquipmentLift=sheet.toDataURL();
 }
 if(hatchesOnly)return {pictures};
 const doors=[];
 for(const {node,gate} of art.gateViews){
  const copy=node.cloneNode(true);copy.removeAttribute('transform');node.remove();
  const i=doors.length,box=[-34,-86,68,130],size=2,fw=box[2]*size,fh=box[3]*size,frames=40,columns=8;
  const atlas=canvas(fw*columns,fh*(frames/columns)*2),context=atlas.getContext('2d');
  for(let pulse=0;pulse<2;pulse++)for(let f=0;f<frames;f++){
   for(const leaf of copy.querySelectorAll('.gate-leaf')){
    const travel=parseFloat(leaf.style.getPropertyValue('--travel'));
    leaf.style.transform='translateX('+(travel*f/(frames-1))+'px)';
   }
   for(const led of copy.querySelectorAll('.gate-emission'))led.style.opacity=f/(frames-1);
   for(const led of copy.querySelectorAll('.floor-neon'))led.style.opacity=pulse;
   context.drawImage(await pic(wrap(box.join(' '),fw,fh,xml(copy))),(f%columns)*fw,(pulse*(frames/columns)+Math.floor(f/columns))*fh);
  }
  pictures['Door'+i]=atlas.toDataURL();
  doors.push({x:gate.x/9,y:-gate.y/9,angle:-gate.a,team:gate.kind==='robot'?-1:Number(gate.team==='b')});
 }
 for(const mount of svg.querySelectorAll('[aria-label^="Trappe polyvalente"]'))mount.remove();
 if(!motionOnly)await slice('Court',[v.x,v.y,W,H],xml(svg).replace(/^[\s\S]*?<svg[^>]*>/,'').replace(/<\/svg>$/,''));
 const net=createGoalNet(plan.goal);
 const [{goalPainter},{prepareNetPulse}]=await Promise.all([import('./goal-net-paint.js'),import('./goal-net-energy.js')]);
 const painter=goalPainter(net);
 for(let lane=0;lane<9;lane++){
  const shot=net.simulate('match',75,{target:(lane-4)*6,slope:0,speed:225,yaw:-.38});
  if(!Number.isFinite(shot.events.line)||!Number.isFinite(shot.events.contact)||!shot.samples.at(-1).collected)throw Error('Incomplete net collection in lane '+lane);
  shot.at=t=>shot.samples[Math.max(0,Math.min(shot.samples.length-1,Math.round(t*net.hz)))];
  shot.pulse=prepareNetPulse(net,shot);
  const a=canvas(16*88,16*152),p=a.getContext('2d');
  for(let f=0;f<253;f++){
   if(f%16===0)await new Promise(resolve=>setTimeout(resolve,0));
   p.save();p.translate((f%16)*88,Math.floor(f/16)*152);p.beginPath();p.rect(0,0,88,152);p.clip();p.scale(2,2);p.translate(7,38);p.lineJoin=p.lineCap='round';
   if(f===0)painter.rest(p,2);else painter.paint(p,shot,shot.events.line+(f-1)/120,2,1);p.restore();}
  pictures['Goal'+lane]=a.toDataURL();
 }
 if(motionOnly)return {pictures};
 // Use one white mask for both orientations and both light states.
 const chevrons = canvas(48, 28);
 const lens = chevrons.getContext('2d');
 lens.translate(24, 14);
 lens.scale(2, 2);
 lens.strokeStyle = 'white';
 lens.lineJoin = lens.lineCap = 'round';
 lens.lineWidth = 2.15;
 lens.stroke(new Path2D('M-6.7 -3L-3.5 0 -6.7 3M-.5 -3L2.7 0 -.5 3'));
 pictures.ReturnChevrons = chevrons.toDataURL();
 const point=([x,y])=>({x:x/9,y:-y/9});
 const marks=canvas(Math.round(W*2),Math.round(H*2)),ink=marks.getContext('2d');ink.scale(2,2);ink.translate(-v.x,-v.y);ink.lineWidth=1.8;ink.strokeStyle='white';ink.lineCap='round';for(const led of art.scoreLeds)ink.stroke(led.path);
 pictures.Markings=marks.toDataURL();
 const orb=canvas(128,96),pen=orb.getContext('2d');pen.translate(64,48);pen.scale(5,5);Handling.drawBall(pen,0,0,0);pictures.Ball=orb.toDataURL();
 const rooms=[];
 for(const count of [2,4])for(const team of [0,1]){
  const room=new Locker(team,count);await room.prepare(await read('../level/annex-art.svg'));
  const a=canvas((room.w+24)*2,(room.h+24)*2),p=a.getContext('2d');p.scale(2,2);p.translate(12,12);
  const stations=room.stations;room.stations=[];room.draw(p,{number:0},0);room.stations=stations;
  pictures['Locker'+count+team]=a.toDataURL();rooms.push({team,count,width:room.w*.045,height:room.h*.045,stations:stations.map(s=>({x:(s.x-room.w/2)*.045,y:(room.h/2-s.y)*.045,owner:s.owner-1,offer:s.index}))});
 }
 return {pictures,layout:{width:W/9,height:H/9,goal:g.goalLine/9,halfMouth:plan.goal/2,doors,rooms,
 border:g.border.map(point),walls:g.covers.map(wall=>({radius:(wall.width+2.6)/18,points:wall.points.map(point)})),
 hatches:g.fieldHatches.map(h=>point([h.x,h.y])),stations:g.recovery.map(s=>({...point([s.x,s.y]),team:s.team})),
 seats:g.stands.filter(s=>s.full).map(s=>({...point([s.x,s.y]),angle:-s.a,scale:1.58,fan:s.fan})),
 netNodes:net.mesh.nodes.map(p=>({x:p.x/9,y:-p.y/9,z:p.z/9})),netEdges:net.mesh.edges.flat()}};
}
