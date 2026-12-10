import {shape} from '../level/level-dom.js';
import {placePortal} from '../level/stadium-art.js';
import {campPaint,canOpenAnnex,teams} from './plan.js';
import {portalPoint,roomPoint} from '../level/arena-geometry.js';
import {annexLanding,campStripeWidth,courtMarkings,sportPen,sportRailWidth} from './zone-markings.js';
import {StadiumGoalReplay} from './goal-replay.js';

const transform=(p,angle=p.a)=>'translate('+p.x+' '+p.y+') rotate('+angle+')';
const path=points=>'M'+points.map(p=>p.join(' ')).join('L')+'Z';
const liftDuration=1250;
const stroke=(g,d,color,width,extra={})=>shape(g,'path',{d,fill:'none',stroke:color,'stroke-width':width,'stroke-linejoin':'round',...extra});

function rimPoint(rim,s,out){
  const p=rim.at(s,out);
  return p.x.toFixed(2)+' '+p.y.toFixed(2);
}
function rimCurve(rim,a,b,out,first='M'){
  const n=Math.max(1,Math.ceil(Math.abs(b-a)/3));
  let d=first+rimPoint(rim,a,out);
  for(let i=1;i<=n;i++)d+='L'+rimPoint(rim,a+(b-a)*i/n,out);
  return d;
}
// Both long sides follow the wall. Only the four corners of a casting turn
// inward, so a curved run meets the next module with the same seam as a straight.
function armourFace(rim,a,b){
  const pt=(s,out)=>rimPoint(rim,s,out);
  const inner=-6.1,outer=3.35,r=1.15;
  return rimCurve(rim,a+r,b-r,inner)+'Q'+pt(b,inner)+' '+pt(b,inner+r)+
    'L'+pt(b,outer-r)+'Q'+pt(b,outer)+' '+pt(b-r,outer)+
    rimCurve(rim,b-r,a+r,outer,'L')+'Q'+pt(a,outer)+' '+pt(a,outer-r)+
    'L'+pt(a,inner+r)+'Q'+pt(a,inner)+' '+pt(a+r,inner)+'Z';
}
// Read the sill, depth and two sockets from the same casting that is drawn.
function gateMount(model){
  const housing=model.querySelector('clipPath').parentElement,base=housing.firstElementChild;
  const m=housing.transform.baseVal.getItem(0).matrix,depth=base.height.baseVal.value;
  const sill=-(m.f+base.y.baseVal.value+depth/2);
  const sockets=[...model.querySelectorAll('[id^="receiver-"]')].map(node=>node.transform.baseVal.getItem(0).matrix.e);
  return {sill,sockets};
}
function rimBand(rim,left,right,inner,outer){
  return rimCurve(rim,left,right,outer)+rimCurve(rim,right,left,inner,'L')+'Z';
}
function drawPerimeter(frame,{rim,railSpans}){
  const lamps=shape(frame,'g',{'clip-path':'url(#stadium-light-clearance)'});
  const tubes=[],casings=[],metals=['#52777b','#638580','#71908a'];
  for(const {start,end} of railSpans){
    // Run the unbent wall under the receivers. Its opening is cut by the
    // same straight-sided mask as the Level Editor's portal-receivers-cut.
    const left=start-18,right=end+18;
    const rail=rimBand(rim,left,right,-sportRailWidth/2,sportRailWidth/2);
    casings.push(new Path2D(rail));
    shape(frame,'path',{class:'wall-casing',d:rail,fill:'#304b53',stroke:'#213c44','stroke-width':.85,'stroke-linejoin':'round'});
    shape(frame,'path',{d:rimBand(rim,left,right,3.55,7.05),fill:'#304b52',stroke:'#263e46','stroke-width':.55});
    const count=Math.max(1,Math.round((end-start)/29)),pitch=(end-start)/count;
    for(let i=0;i<count;i++){
      const startLight=start+pitch*i,endLight=startLight+pitch,s=(startLight+endLight)/2;
      const a=(i===0?left:startLight)+.48,b=(i===count-1?right:endLight)-.48;
      const terminal=i===0||i===count-1;
      const mid=rim.at(s,5.25);
      const metal=metals[Math.min(2,Math.floor((Math.sin(mid.a*Math.PI/180)+1)*1.5))];
      shape(frame,'path',{d:armourFace(rim,a,b),fill:terminal?'#a47760':metal,stroke:'#263e44','stroke-width':.52});
      stroke(frame,rimCurve(rim,a+1.55,s,2.38),terminal?'#cc9978':'#849b94',.45,{'stroke-linecap':'round'});
      // Leave a dark joint on both sides of each amber tube, including on bends.
      const endInset=Math.min(3.5,pitch*.2);
      const tube=rimCurve(rim,startLight+endInset,endLight-endInset,5.25);
      stroke(lamps,tube,'#edc788',1.5,{'stroke-linecap':'round'});
      const pin=terminal||i%2===0?rim.at(s,-1.55):null;
      if(pin)shape(lamps,'use',{href:'#stadium-wall-lamp',transform:transform(pin)+' scale(.76 .81)'});
      tubes.push({path:new Path2D(tube),mid,pin,station:s%rim.total/rim.total});
    }
  }
  frame.append(lamps);
  return {tubes,casings};
}

const rect=(g,x,y,width,height,rx,fill,attrs={})=>shape(g,'rect',{x,y,width,height,rx,fill,...attrs});
const circle=(g,cx,cy,r,fill,attrs={})=>shape(g,'circle',{cx,cy,r,fill,...attrs});
const mint='#d8e6c6';
function label(parent,x,y,value,size,color,attrs={}){
  return shape(parent,'text',{x,y,'text-anchor':'middle','dominant-baseline':'central',fill:color,
    'font-family':'Segoe UI, sans-serif','font-size':size,'font-weight':750,...attrs},value);
}
function fixture(parent,kind,name,p){
  const node=shape(parent,'g',{'data-fixture':kind,transform:transform(p,p.a||0)});
  shape(node,'title',{},name);
  return node;
}
function paintMark(parent,kind,d,colour=mint){
  return stroke(parent,d,colour,sportPen,{'data-mark':kind,'stroke-linecap':'round',
    opacity:kind==='goalLine' ? 1 : .76});
}
function paintRing(parent,mark,inks){
  for(const [i,ink] of inks.entries()){
    stroke(parent,mark.d,ink.colour,ink.width,{'stroke-linecap':'round',...(i===inks.length-1?{'data-mark':mark.kind}:{})});
  }
}
function drawGoal(parent,plan,goal,marks,ringInks){
  const {team}=goal,col=teams[team], half=plan.goal*4.5;
  const cage=shape(parent,'g',{'data-fixture':'goals'});
  shape(cage,'title',{},'Cage '+team.toUpperCase());
  const span=half/31.5,shoulder=27.5*span;
  const mesh=shape(cage,'g',{transform:transform(goal)});
  const frame='M0 '+(-half)+' Q5 '+(-half)+' 15 '+(-shoulder)+' Q19 '+(-26.5*span)+' 19 '+(-22.5*span)+
    ' Q24 0 19 '+(22.5*span)+' Q19 '+(26.5*span)+' 15 '+shoulder+' Q5 '+half+' 0 '+half;
  stroke(mesh,frame,'#1a333a',5,{transform:'translate(1 2)',opacity:.8});
  shape(mesh,'path',{d:frame+'Z',fill:'#29434a'});
  stroke(mesh,frame,'#20383e',4.4);stroke(mesh,frame,'#98aaa1',2.45);
  stroke(mesh,'M20 '+(-shoulder*.48)+'Q22 0 20 '+(shoulder*.48),col,1.3,{'stroke-linecap':'round'});
  for(const mark of marks){
    if(mark.kind==='goalArc')paintRing(cage,mark,ringInks);
    else paintMark(cage,mark.kind,mark.d);
  }
  for(const s of [-1,1]){
    const shoe=shape(cage,'g',{transform:transform(goal)+' translate(0 '+(s*half)+') rotate('+(s*-12)+')'});
    rect(shoe,-2.8,-3.3,13.8,6.6,3,'#334c51',{stroke:'#20383e','stroke-width':1.4});
    rect(shoe,3,-1.45,5.4,2.9,1.3,col);
    circle(shoe,0,0,3.2,'#efe6cb',{stroke:'#30464a','stroke-width':1.25});
  }
  return cage;
}
function finishAnnexDoor(art){
  const housing=art.firstElementChild;
  for(const leaf of housing.querySelectorAll('[data-shutter]')){
    // Keep the sliding shoe and lamp of the bank shutter. Stamp a handed,
    // recessed enamel panel into the door skin above them.
    const originalInset=leaf.children[1];
    for(const rib of leaf.querySelectorAll(':scope > path'))rib.remove();
    const panel=shape(leaf,'g',{transform:'scale('+leaf.dataset.shutter+' 1)'});
    originalInset.replaceWith(panel);
    const face='M1.65 2.2Q1.65 1.8 2.2 1.8H17.2Q18.8 1.8 18.8 3.35V7.45Q18.8 8.6 17.45 8.6H6.1Q5.4 8.6 4.85 8.05L2.15 5.8Q1.65 5.35 1.65 4.7Z';
    shape(panel,'path',{d:face,fill:'var(--gate-paint)',stroke:'#344e52','stroke-width':.62});
    stroke(panel,'M2.6 2.65H16.8Q17.85 2.65 17.85 3.55','var(--gate-edge)',.68,{'stroke-linecap':'round'});
    stroke(panel,'M7.1 7.65H16.95','var(--gate-shade)',.74,{'stroke-linecap':'round'});
    // The short pressed ribs run into the outside edge, clear of the closure seam.
    for(const x of [13.1,15.8])stroke(panel,'M'+x+' 4.1l-.95 1.75','var(--gate-shade)',.72,{'stroke-linecap':'round'});
    shape(panel,'path',{d:'M.65 6.35L3.55 8.7Q3.95 9.05 3.95 9.5V10.1H.65Z',fill:'#889990',stroke:'#32494c','stroke-width':.45});
  }
  for(const socket of art.querySelectorAll('[id^="receiver-"]')){
    const lens=socket.querySelector('[data-gate-lamp]');
    // The small retaining pin sits in the tapered foot of the original shoe.
    circle(socket,0,9.3,1.9,'#354e53',{stroke:'#95a69e','stroke-width':.46});
    circle(socket,-.1,9.1,.95,'#81928b');
    const light=lens.cloneNode(true);
    light.removeAttribute('data-gate-lamp');light.setAttribute('class','gate-emission');
    light.setAttribute('fill','var(--gate-light)');socket.append(light);
  }
  // The return lamps sit in the throat, behind the sliding panels.
  const well=housing.querySelector('[clip-path]');
  const lights=shape(well,'g',{class:'gate-emission'});
  well.insertBefore(lights,well.querySelector('[data-shutter]'));
  for(const side of [-1,1]){
    const half=shape(lights,'g',{transform:'scale('+side+' 1)'});
    stroke(half,'M3.3 10.8H15.2Q16 10.8 16.3 10.1L17.4 7.6','var(--gate-light)',1.15,{'stroke-linecap':'round'});
  }
}

// The room lighting boundary passes through the rail. Light each whole casting
// as one piece, using its actual silhouette instead of a rectangle over the bay.
function gateAmbientCasings(art,gate){
  const pose=new DOMMatrix().translate(gate.x,gate.y).rotate(gate.a);
  const model=pose.multiply(art.transform.baseVal.consolidate().matrix);
  const outlines=[];
  function add(part,matrix){
    let outline;
    if(part.localName==='path')outline=new Path2D(part.getAttribute('d'));
    else{
      outline=new Path2D();
      outline.roundRect(part.x.baseVal.value,part.y.baseVal.value,part.width.baseVal.value,part.height.baseVal.value,part.rx.baseVal.value);
    }
    const world=new Path2D();world.addPath(outline,matrix);outlines.push(world);
  }
  const clipped=art.querySelector('[clip-path]'),housing=clipped.parentElement;
  const frame=model.multiply(housing.transform.baseVal.consolidate().matrix);
  add(housing.firstElementChild,frame);add(clipped.nextElementSibling,frame);
  for(const socket of art.querySelectorAll('.gate-socket')){
    add(socket.firstElementChild,model.multiply(socket.transform.baseVal.consolidate().matrix));
  }
  return outlines;
}

// Work in the door's local coordinates. The two sockets can sit at different depths on a bend.
function mountedClearance(art){
  const model=art.transform.baseVal.consolidate().matrix;
  const housing=art.querySelector('clipPath').parentElement;
  const points=[];
  for(const part of [housing,...art.querySelectorAll('.gate-socket')]){
    const box=part.firstElementChild.getBBox(),m=model.multiply(part.transform.baseVal.consolidate().matrix);
    for(const x of [box.x,box.x+box.width])for(const y of [box.y,box.y+box.height])
      points.push(new DOMPoint(x,y).matrixTransform(m));
  }
  const margin=1.35;
  return {left:Math.min(...points.map(p=>p.x))-margin,right:Math.max(...points.map(p=>p.x))+margin,
    back:Math.min(...points.map(p=>p.y))-margin,front:Math.max(...points.map(p=>p.y))+margin};
}

function drawAnnexApproach(node,depth,front){
  const start=front+2.8,scale=(depth-start)/(annexLanding.depth-6);
  const ground=shape(node,'g',{class:'annex-approach','pointer-events':'none',
    transform:'translate(0 '+(start-6*scale)+') scale(1 '+scale+')'});
  const w=annexLanding.halfWidth-1,end=annexLanding.depth-1;
  const sides='M-14 6 L-'+w+' '+(end-5)+' Q-'+(w+.3)+' '+(end-3)+' -'+(w-2)+' '+(end-2)+' L-'+(w-7)+' '+end+
    ' M14 6 L'+w+' '+(end-5)+' Q'+(w+.3)+' '+(end-3)+' '+(w-2)+' '+(end-2)+' L'+(w-7)+' '+end;
  const signal=shape(ground,'g',{class:'annex-signal'});
  const tube=(d,width,section,delay=0)=>{
    // The robot approach lamps have a bronze rim and a smoked lens even when unpowered.
    stroke(ground,d,'#526a61',width+1.35,{'stroke-linecap':'round'});
    stroke(ground,d,'#a79d7e',width+.48,{'stroke-linecap':'round'});
    stroke(ground,d,'#655e51',width*.66,{'stroke-linecap':'round'});
    stroke(signal,d,'var(--gate-paint)',width,{'stroke-linecap':'round',class:'floor-neon '+section,style:'--delay:'+delay+'s'});
  };
  tube(sides,1.55,'approach-edge');
  for(const [i,y] of [15,22,29].entries()){
    const reach=7.5+i*1.35;
    tube('M-'+reach+' '+y+' L-1 '+(y-3.85)+' Q0 '+(y-4.35)+' 1 '+(y-3.85)+' L'+reach+' '+y,2.1,'approach-chevron',(2-i)*.16);
  }
  ground.append(signal);
}
function drawCamp(layer,g,goal,stripe){
  const camp=fixture(layer,'camps','Camp '+goal.team.toUpperCase(),goal);
  const back='M'+stripe.map(([x,y])=>(x-g.goalLine).toFixed(2)+' '+y.toFixed(2)).join('L');
  stroke(camp,back,campPaint[goal.team],campStripeWidth,{'stroke-linecap':'round','pointer-events':'none'});
}
function drawRecovery(parent,s){
  const ink=s.team?'#e98a79':'#68c9ce',g=shape(parent,'g',{transform:'translate('+s.x+' '+s.y+') scale('+s.half/10.6+')','data-fixture':'recovery','data-team':s.team?'b':'a'});
  shape(g,'title',{},'Station de soin · équipe '+(s.team?'B':'A'));
  const box=(x,y,w,h,r,fill,edge,pen)=>shape(g,'rect',{x,y,width:w,height:h,rx:r,fill,stroke:edge||'none','stroke-width':pen||0});
  box(-11,-9,22,22,3.8,'#1b353b');box(-10.6,-10.6,21.2,21.2,3.4,'#405d63','#22383e',1.25);
  box(-8.1,-8.1,16.2,16.2,2.4,'#536e70','#91a79b',.65);
  box(-6.5,-6.5,13,13,2.2,'#203d40');
  shape(g,'path',{d:'M-3.6 0H3.6M0-3.6V3.6',fill:'none',stroke:'#9fe2b9','stroke-linecap':'round','stroke-width':1.9});
  for(const angle of [0,90,180,270]){
    const face=shape(g,'g',{transform:'rotate('+angle+')'});
    shape(face,'rect',{x:-4.3,y:-11.1,width:8.6,height:1.75,rx:.7,fill:ink});
    shape(face,'path',{d:'M-3.8 -13.1H3.8',fill:'none',stroke:'#829e90','stroke-width':.85,'stroke-linecap':'round'});
  }
}

function drawKickoff(parent,radius,hatch){
  const centre=shape(parent,'g',{'aria-label':'Skirmball · ballon posé sur la trappe d’engagement','pointer-events':'none'});
  const scale=radius*1.14/1000;
  // Reserve 0.6 m between the hatch and the top of the outlined letters.
  const hatchRadius=hatch.querySelector('circle').r.baseVal.value;
  const textY=Math.max(radius*.46,hatchRadius+5.4+91*scale);
  // The outlined italic already leans seven degrees.
  shape(centre,'use',{href:'#stadium-skirmball','aria-label':'SKIRMBALL',
    transform:'translate(0 '+textY+') scale('+scale+') skewX(-6)'});
  const pad=shape(centre,'g',{'aria-label':'Trappe d’engagement'});
  pad.append(hatch.cloneNode(true));
  const rail=shape(pad,'g',{'stroke-linecap':'round','stroke-dasharray':'7 5.5',transform:'rotate(-12)'});
  for(const [width,ink] of [[2.1,'#213d44'],[1.25,'var(--hatch-led, #607c7b)']]){
    circle(rail,0,0,hatchRadius-1.05,'none',{pathLength:100,stroke:ink,'stroke-width':width});
  }
  const lift=shape(centre,'g',{class:'kickoff-ball'});
  const shellArt=shape(lift,'g',{id:'stadium-match-ball'});
  shape(shellArt,'ellipse',{cx:.3,cy:.65,rx:3.1,ry:1.72,transform:'rotate(-17)',fill:'#203c40',opacity:.8});
  // The competition shell uses the approved amber/petrol curves from the ball study.
  const ball=shape(shellArt,'g',{transform:'rotate(-17) scale(.3321)'});
  const shell='M-9.55 0C-9.55-2.8-4.85-5.85.05-5.85C4.95-5.85 9.55-2.7 9.55 0C9.55 2.9 4.85 5.85-.05 5.85C-5.05 5.85-9.55 2.9-9.55 0Z';
  shape(ball,'path',{d:shell,fill:'#edb951'});
  shape(ball,'path',{d:'M-8.474-2.419C-4.1-2.55-.95 2.65 6.147 4.269C4.416 5.226 2.204 5.85-.05 5.85C-5.05 5.85-9.55 2.9-9.55 0C-9.55-.812-9.155-1.645-8.474-2.419Z',fill:'#24474c'});
  shape(ball,'path',{d:'M-8.65.75C-5.6 3.65-1.8 4.15 1.4 3.76C4.78 3.35 7.2 1.96 8.6.57C6.85 3.8 3.5 5.3-.2 5.24C-4.6 5.2-7.45 3.1-8.65.75Z',fill:'#182c34',opacity:.133});
  stroke(ball,shell,'#243537',.98);
  const rising=shape(pad.querySelector('[data-carriage]'),'use',{href:'#stadium-match-ball',opacity:0});
  return {ball:lift,rising,leaves:[...pad.querySelectorAll('[data-leaf]')]};
}
// Each cover has a continuous, rounded outside face. Panel seams describe a
// single built wall, so both sides and the two ends read clearly from above.
function coverWall(layer,wall){
  const {width,points}=wall;
  const node=shape(layer,'g',{'data-fixture':'covers','data-wall':wall.kind});
  shape(node,'title',{},'Couvert d’aile');
  const d='M'+points.map(p=>p.join(' ')).join('L');
  const rounded={'stroke-linecap':'round','stroke-linejoin':'round'};
  stroke(node,d,'#183b40',width+4,{...rounded,transform:'translate(1.4 3.2)',opacity:.78});
  stroke(node,d,'#1c323a',width+2.6,rounded);stroke(node,d,'#9bada4',width,rounded);
  stroke(node,d,'#374f57',width-2.5,rounded);
  stroke(node,d,'#65817d',width-4,{...rounded,pathLength:100,'stroke-dasharray':'18 3 17 3 18 3 17 3 18'});
  for(const i of [4,12]){
    const [x,y]=points[i],[nx,ny]=points[i+1];
    const panel=shape(node,'g',{transform:'translate('+x+' '+y+') rotate('+Math.atan2(ny-y,nx-x)*180/Math.PI+')'});
    rect(panel,-3,-1.2,6,2.4,1,'#29474d');rect(panel,-2.3,-.65,4.6,1.3,.55,'#e1ba7d');
  }
  for(const [x,y] of [points[0],points.at(-1)]){
    circle(node,x,y,width*.32,'#2d4950',{stroke:'#98aaa0','stroke-width':.9});
    circle(node,x,y,width*.17,'#728c85');circle(node,x,y,width*.068,'#354f56');
  }
}

export class StadiumDrawing {
  constructor(svg,source) {
    this.svg=svg;
    const defs=shape(svg,'defs',{});this.defs=defs;
    for(const id of ['lip-iris','half-iris--1','half-iris-1','inset-iris','footlight','redSpill']){
      defs.append(document.importNode(source.getElementById(id),true));
    }
    this.hatch=document.importNode(source.getElementById('plate-iris'),true);
    this.hatch.removeAttribute('id');this.hatch.removeAttribute('transform');
    const carriage=this.hatch.querySelector('[data-carriage]');
    circle(carriage,0,0,6.6,'#233c42',{stroke:'#436267','stroke-width':.85});
    for(const angle of [0,120,240]){
      rect(carriage,-1.7,-8.2,3.4,1.3,.55,'#8a9e90',{transform:'rotate('+angle+')'});
    }
    this.restartPhase='idle';this.restartTeam=null;
    this.deliveryAnimations=[];
    this.goalReplay=new StadiumGoalReplay(svg,side=>this.releaseNextBall(side));
    this.ringInks=[...source.getElementById('ring-centre-9').children].map(p=>({
      colour:p.getAttribute('stroke'),width:Number(p.getAttribute('stroke-width'))
    }));
    for(const node of source.querySelectorAll('defs [id^="fan"]')) {
      if(/^fan\d+(-lean|-stand|-cheer)?$/.test(node.id)) defs.append(document.importNode(node,true));
    }
    const chair=document.importNode(source.querySelector('#audience > [data-row]'),true);
    chair.querySelector('.person').parentElement.remove();chair.id='stadium-chair';chair.removeAttribute('transform');defs.append(chair);
    const head=document.importNode(source.querySelector('#movingHead0'),true);
    head.id='stadium-head';head.removeAttribute('transform');head.lastElementChild.removeAttribute('transform');defs.append(head);
    for(const key of ['fill','stroke']) for(const el of defs.querySelectorAll('[data-house-'+key+']')) el.setAttribute(key,el.getAttribute('data-house-'+key));
    this.gateModels={robot:source.getElementById('portal-A'),annex:source.getElementById('annex-door-nord')};
    this.gateProfiles={robot:gateMount(this.gateModels.robot),annex:gateMount(this.gateModels.annex)};
    this.robotApproach=source.getElementById('approach-A');
    const lamp=document.importNode(source.querySelector('#redEdges .edgeLamp'),true);
    lamp.id='stadium-wall-lamp';lamp.removeAttribute('transform');defs.append(lamp);
    this.openRobotGates=new Set();
    this.testPlayers=new Map();
    this.annexAvailable=false;
    this.clip=shape(shape(defs,'clipPath',{id:'stadium-bounds'}),'path',{});
    this.pitchClip=shape(shape(defs,'clipPath',{id:'stadium-pitch'}),'path',{});
    this.lightClip=shape(shape(defs,'clipPath',{id:'stadium-light-clearance'}),'path',{'clip-rule':'evenodd'});
    this.wallClip=shape(shape(defs,'clipPath',{id:'stadium-door-cuts'}),'path',{'clip-rule':'evenodd'});
    shape(defs,'image',{id:'stadium-resin',href:new URL('./resin-floor.svg',import.meta.url).href,x:-540,y:-360,width:1080,height:720});
    this.shell=shape(svg,'g',{});this.floor=shape(svg,'g',{'clip-path':'url(#stadium-bounds)'});
    shape(this.floor,'use',{href:'#stadium-resin',class:'apron-slabs'});
    shape(this.floor,'use',{href:'#stadium-resin','clip-path':'url(#stadium-pitch)'});
    this.markings=shape(this.floor,'g',{});this.frame=shape(svg,'g',{});this.ports=shape(svg,'g',{});this.handles=shape(svg,'g',{});
  }
  rebuild(g,plan) {
    this.g=g;this.plan=plan;
    const {w,h,rim,border,stands}=g, d=path(border), depth=21+15*(plan.rows-1);
    const margin=depth+30;
    this.svg.setAttribute('viewBox',[-w-margin,-g.outerHeight-margin,2*(w+margin),2*(g.outerHeight+margin)].join(' '));
    this.clip.setAttribute('d',d);
    for(const layer of [this.shell,this.frame]) layer.replaceChildren();
    stroke(this.shell,d,'#14262d',2*(depth+13));
    stroke(this.shell,d,'#6c827f',2*(depth+10));
    for(let i=plan.rows-1;i>=0;i--){
      stroke(this.shell,d,'#3b5058',2*(29+i*15));stroke(this.shell,d,'#617574',2*(27+i*15));
      stroke(this.shell,d,'#30464e',2*(15+i*15));
    }
    this.seats=stands.map((s,i)=>({...s,cos:Math.cos(s.a*Math.PI/180),sin:Math.sin(s.a*Math.PI/180),phase:i*1.61%9,pose:''}));
    this.people=this.seats.filter(s=>s.full);
    const holes=[...g.robotGates,...g.annexes].map(gate=>{
      const [left,right]=this.gateProfiles[gate.kind].sockets.map(x=>x*gate.scale);
      return path([[left,-36],[right,-36],[right,36],[left,36]].map(([x,y])=>{
        const p=portalPoint(gate,x,y);return [p.x,p.y];
      }));
    });
    const cuts='M'+(-w-margin)+' '+(-h-margin)+'h'+2*(w+margin)+'v'+2*(h+margin)+'h'+(-2*(w+margin))+'Z'+holes.join('');
    this.wallClip.setAttribute('d',cuts);this.wallMask=new Path2D(cuts);
    const rail=drawPerimeter(shape(this.frame,'g',{'clip-path':'url(#stadium-door-cuts)'}),g);
    this.tubes=rail.tubes;this.wallCasings=rail.casings;
    this.heads=[rim.at(.88*rim.total,depth+9),rim.at(.38*rim.total,depth+9)].map(p=>{
      const el=shape(this.frame,'use',{href:'#stadium-head',transform:transform(p,0)});
      return {x:p.x,y:p.y,el,aim:null};
    });
    this.drawFloor();this.drawPorts();this.drawHandles();
  }
  drawFloor(){
    const {goals,covers}=this.g,p=this.plan,layer=this.markings;
    layer.replaceChildren();
    const {parts,radius,surface,campStripe,approachDepth,innerWall}=courtMarkings(this.g,p);
    const pitch=path(surface);
    this.approachDepth=approachDepth;
    this.pitchClip.setAttribute('d',pitch);
    this.playingSurface=new Path2D(pitch);
    this.markingClip=new Path2D(path(innerWall));
    this.markLights=parts.map(mark=>({...mark,path:new Path2D(mark.d)}));
    this.centreLight=this.markLights.find(mark=>mark.kind==='centre').path;
    this.allMarkLights=new Path2D();
    this.outerMarkLights=new Path2D();
    for(const mark of this.markLights){
      this.allMarkLights.addPath(mark.path);
      if(mark.kind!=='centre')this.outerMarkLights.addPath(mark.path);
    }
    for(const goal of goals)drawCamp(layer,this.g,goal,campStripe);
    const field=shape(layer,'g',{'aria-label':'Marquages sportifs','pointer-events':'none'});
    paintMark(field,'halfway',parts.filter(p=>p.kind==='halfway').map(p=>p.d).join(''));
    const circleMark=parts.find(p=>p.kind==='centre');
    paintRing(field,circleMark,this.ringInks);
    this.goalReplay.configure(p.goal);
    for(const goal of goals){
      const local=parts.filter(mark=>mark.team===goal.team);
      paintMark(field,'endLine',local.filter(mark=>mark.kind==='endLine').map(mark=>mark.d).join(''));
      drawGoal(layer,p,goal,local.filter(mark=>mark.kind!=='endLine'),this.ringInks);
      this.goalReplay.mount(layer,goal);
    }
    this.scoreStrips=shape(layer,'g',{'clip-path':'url(#stadium-light-clearance)','stroke-linecap':'round','pointer-events':'none',opacity:0,class:'score-strips'});
    stroke(this.scoreStrips,parts.filter(m=>m!==circleMark).map(m=>m.d).join(''),'inherit',sportPen);
    stroke(this.scoreStrips,circleMark.d,'inherit',sportPen,{class:'goal-circle'});
    const ring=shape(layer,'g',{class:'restart-circle','stroke-linecap':'round','pointer-events':'none'});
    stroke(ring,circleMark.d,'var(--hatch-led)',3.2);
    stroke(ring,circleMark.d,'var(--restart-core)',1.15);
    this.scoreLeds=parts.flatMap(mark=>mark.leds.map(led=>({
      kind:mark.kind,team:mark.team,position:led.position,path:new Path2D(led.d)
    })));
    for(const station of this.g.recovery)drawRecovery(layer,station);
    for(const wall of covers)coverWall(layer,wall);
    this.kickoffMount=drawKickoff(layer,radius,this.hatch);
    this.goalReplay.resize();
    this.animateBallDelivery();
  }
  setRestartPhase(phase,team=this.restartTeam){
    this.restartPhase=phase;this.restartTeam=team;
    this.markings.dataset.restart=phase;
    if(team){
      this.markings.style.setProperty('--hatch-led',campPaint[team]);
      this.markings.style.setProperty('--restart-core',team==='a'?'#bcfbfa':'#ffcebb');
    }else{
      this.markings.style.removeProperty('--hatch-led');
      this.markings.style.removeProperty('--restart-core');
    }
  }
  releaseNextBall(side){
    this.setRestartPhase('rising',side);
    this.deliveryStart=performance.now();
    this.liftElapsed=0;
    this.animateBallDelivery();
    if(!this.livePlayers){
      this.liftTimer=setTimeout(()=>this.finishLift(),liftDuration);
    }
  }
  // Play advances the shutters and the exclusion zone on the same match tick.
  advanceLift(dt){
    this.liftElapsed=Math.min(liftDuration,this.liftElapsed+dt*1000);
    for(const animation of this.deliveryAnimations)animation.currentTime=this.liftElapsed;
    if(this.liftElapsed<liftDuration)return false;
    this.finishLift();return true;
  }
  finishLift(){
    this.setRestartPhase('ready');
    this.animateBallDelivery();
  }
  clearDelivery(){
    clearTimeout(this.liftTimer);
    this.setRestartPhase('idle',null);
    this.deliveryStart=null;
  }
  resetDelivery(){
    this.goalReplay.reset();
    this.clearDelivery();
  }
  animateBallDelivery(){
    for(const animation of this.deliveryAnimations)animation.cancel();
    this.deliveryAnimations=[];
    const risingNow=this.restartPhase==='rising';
    this.kickoffMount.ball.style.visibility=this.goalReplay.playing||this.livePlayers&&!risingNow?'hidden':'visible';
    if(!risingNow||matchMedia('(prefers-reduced-motion: reduce)').matches)return;
    const duration=liftDuration,elapsed=this.livePlayers?this.liftElapsed:performance.now()-this.deliveryStart;
    if(elapsed>=duration)return;
    const {ball,rising,leaves}=this.kickoffMount;
    for(const leaf of leaves){
      const open='translateY('+(Number(leaf.dataset.leaf)*15)+'px)';
      this.deliveryAnimations.push(leaf.animate([
        {transform:'none',offset:0},{transform:open,offset:.29},
        {transform:open,offset:.66},{transform:'none',offset:1}
      ],{duration,easing:'ease-in-out'}));
    }
    // The shell is already in the well. Only the opening between the shutters
    // reveals it. At floor height the identical artwork moves above the leaves.
    const handoff=.54, timing={duration,easing:'ease-in-out'};
    this.deliveryAnimations.push(rising.animate([
      {opacity:1,transform:'translateY(1px) scale(.66)',filter:'brightness(.72)',offset:0},
      {opacity:1,transform:'none',filter:'brightness(1)',offset:handoff-.02,easing:'steps(1,end)'},
      {opacity:0,transform:'none',filter:'brightness(1)',offset:handoff},
      {opacity:0,offset:1}
    ],timing));
    this.deliveryAnimations.push(ball.animate([
      {opacity:0,offset:0,easing:'steps(1,end)'},{opacity:1,offset:handoff},{opacity:1,offset:1}
    ],timing));
    for(const animation of this.deliveryAnimations){
      if(this.livePlayers)animation.pause();
      animation.currentTime=elapsed;
    }
  }
  drawPorts(){
    const layer=this.ports;
    layer.replaceChildren();this.gateViews=[];this.gateCasings=[];this.approachLights=[];
    for(const gate of [...this.g.robotGates,...this.g.annexes]){
      const robot=gate.kind==='robot',team=gate.team;
      const name=robot?'Porte robots '+gate.number:'Accès de l’équipe '+team.toUpperCase();
      const node=fixture(layer,robot?'robots':'annexes',name,gate);
      node.dataset.number=gate.number;
      node.style.setProperty('--gate-paint',robot?'#b89361':campPaint[team]);
      node.style.setProperty('--gate-light',robot?'#ffcd81':(team==='a'?'#9dfbff':'#ffb3a5'));
      const profile=this.gateProfiles[gate.kind];
      const [left,right]=profile.sockets.map(x=>roomPoint(gate,this.g.rim.at(gate.s+x*gate.scale)).y);
      const sill=profile.sill+(left+right)/2;
      if(robot){
        const approach=document.importNode(this.robotApproach,true);
        approach.removeAttribute('id');
        approach.setAttribute('transform','translate(0 '+sill+')');
        node.append(approach);
        for(const lamp of approach.querySelectorAll('.floorLamp')){
          const pos=lamp.transform.baseVal.getItem(0).matrix;
          const x=pos.e*gate.scale,y=pos.f;
          lamp.setAttribute('transform','translate('+x+' '+y+')');
          lamp.dataset.channel=String(gate.number);
          const centre=portalPoint(gate,x,sill+y-.07),lens=new Path2D();
          lens.ellipse(centre.x,centre.y,.93,.62,gate.a*Math.PI/180,0,Math.PI*2);
          this.approachLights.push({lens,step:Number(lamp.dataset.step),gate:gate.number});
        }
      }else{
        node.dataset.team=team;

      }
      const art=document.importNode(this.gateModels[gate.kind],true);
      art.removeAttribute('id');
      placePortal(art,{x:0,y:sill,a:0},gate.scale);
      for(const socket of art.querySelectorAll('[id^="receiver-"]'))socket.classList.add('gate-socket');
      if(!robot)finishAnnexDoor(art);
      // Keep each pair of moving leaves inside its own stationary mouth.
      const clip=art.querySelector('clipPath'),clipped=art.querySelector('[clip-path]');
      for(const part of art.querySelectorAll('[id]'))part.removeAttribute('id');
      clip.id='mouth-'+gate.kind+'-'+gate.number;
      clipped.setAttribute('clip-path','url(#'+clip.id+')');
      if(robot){
        // Stretch the approach behind the lintel to the back of the last row.
        const tunnel=shape(art,'g',{transform:'translate(0 -11) scale(1 '+((gate.tunnel+sill-11)/78)+') translate(0 11)'});
        for(const panel of [...art.children].filter(n=>n.localName==='rect'))tunnel.append(panel);
        art.prepend(tunnel);
      }
      node.append(art);
      this.gateCasings.push(...gateAmbientCasings(art,gate));
      for(const leaf of art.querySelectorAll(robot?'[data-gate][data-side]':'[data-shutter]')){
        const side=Number(leaf.dataset.side||leaf.dataset.shutter);
        leaf.classList.add('gate-leaf');
        leaf.style.setProperty('--travel',side*(robot?27:21)+'px');
      }
      if(robot){
        const plate=art.querySelector('[data-gate-sign]');
        plate.setAttribute('transform','translate(0 -31) scale('+1/gate.scale+' 1) rotate('+(-gate.a)+')');
        plate.querySelector('path').remove();
        label(plate,0,0,String(gate.number),8,'#f4dfad');
      }
      const clearance=mountedClearance(art);
      const defs=shape(node,'defs',{class:'approach-masks'});
      const clipId='approach-threshold-'+gate.kind+'-'+gate.number;
      const threshold=shape(defs,'clipPath',{id:clipId});
      rect(threshold,-64,clearance.front,128,100,0,'white');
      const apron=shape(node,'g',{class:'approach-apron','clip-path':'url(#'+clipId+')'});
      if(robot)apron.append(node.querySelector('.floorLamp').parentElement);
      else drawAnnexApproach(apron,this.approachDepth,clearance.front);
      node.insertBefore(apron,art);
      this.gateViews.push({gate,node,clearance});
    }
    const view=this.svg.viewBox.baseVal;
    const frame=path([[view.x,view.y],[view.x+view.width,view.y],[view.x+view.width,view.y+view.height],[view.x,view.y+view.height]]);
    const holes=this.gateViews.map(({gate,clearance:c})=>path([[c.left,c.back],[c.right,c.back],[c.right,c.front],[c.left,c.front]].map(([x,y])=>{
      const p=portalPoint(gate,x,y);return [p.x,p.y];
    })));
    this.lightClip.setAttribute('d',frame+holes.join(''));
    this.lightMask=new Path2D(this.lightClip.getAttribute('d'));
    this.playerLayer=shape(layer,'g',{'pointer-events':'none'});
    this.updateGates();this.drawTestPlayers();
  }
  updateGates(){
    const players=this.livePlayers??[...this.testPlayers.values()];
    for(const {node,gate} of this.gateViews){
      const robot=gate.kind==='robot';
      node.dataset.open=String(robot?this.openRobotGates.has(gate.number):canOpenAnnex(gate,players));
      if(!robot)node.dataset.available=String(this.annexAvailable);
    }
  }
  drawTestPlayers(){
    this.playerLayer.replaceChildren();
    for(const {x,y,team} of this.testPlayers.values()){
      const marker=shape(this.playerLayer,'g',{transform:'translate('+x+' '+y+')'});
      circle(marker,0,0,4.5,'#21363c',{stroke:campPaint[team],'stroke-width':1.6});
      label(marker,0,0,team.toUpperCase(),5.3,'#fff2dc');
    }
  }
  focus(kind){
    if(kind)this.svg.setAttribute('data-focus',kind);else this.svg.removeAttribute('data-focus');
  }
  drawHandles(){
    this.handles.replaceChildren();if(!this.editing)return;
    for(const [key,x,y] of [['shoulder',this.g.shoulder,-this.g.h],['end',this.g.w,-this.g.end],['camp',-this.g.goalLine,-this.g.h*.3]]){
      const n=shape(this.handles,'g',{'data-handle':key,transform:'translate('+x+' '+y+')',class:'handle'});
      circle(n,0,0,11,'transparent');circle(n,0,0,4.5,'#1c373b',{stroke:'#ffda96','stroke-width':2});
    }
  }
}
