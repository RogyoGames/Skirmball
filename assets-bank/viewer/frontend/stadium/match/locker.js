import {CapacityArt} from './challenger/capacity-art.js';
import {TrialSoldier} from './challenger/soldier.js';
import {CapacityPoses} from './challenger/capacity-poses.js';
import {rounded,oval,pathLine} from './court.js';
import {limit} from './athlete.js';

const stock=['turret','pistol','boost','grenade','sniper','heal','rifle'];
const prices={turret:5,pistol:2,boost:3,grenade:4,sniper:5,heal:3,rifle:4};
const trim=['#6ed3d3','#eb8071'];
const svgNS='http://www.w3.org/2000/svg';
function label(c,text,x,y,size,ink){
  c.font='700 '+size+'px "Segoe UI",sans-serif';c.textAlign='center';c.textBaseline='middle';c.fillStyle=ink;c.fillText(text,x,y);
}

export class Locker{
  constructor(team,count){
    this.team=team;this.w=count===4?500:352;this.h=count===4?355:274;
    this.limit={left:21,top:21,right:this.w-21,bottom:this.h-16};
    this.stations=[];this.rotation=0;this.sold=new Set();
    for(let i=0;i<count;i++){
      const side=i%2,left=side===0,x=left?38:this.w-38;
      const centre=count===2?this.h*.45:(i<2?.28:.73)*this.h;
      for(let j=0;j<2;j++)this.stations.push({owner:i+1,index:j,x,y:centre+(j-.5)*53,left});
    }
  }
  async prepare(atlas){
    const doc=new DOMParser().parseFromString(atlas,'image/svg+xml'),root=doc.documentElement;
    // Reuse the neutral room kit's tile pitch, grated drains, wall lamps and enamel.
    const add=(parent,tag,attrs)=>{const n=doc.createElementNS(svgNS,tag);for(const [k,v] of Object.entries(attrs))n.setAttribute(k,v);parent.append(n);return n;};
    const w=this.w,h=this.h,metre=1/.045;
    root.setAttribute('viewBox','-12 -12 '+(w+24)+' '+(h+24));root.setAttribute('width',w+24);root.setAttribute('height',h+24);
    const room=add(root,'g',{transform:'scale('+metre+')'}),rw=w/metre,rh=h/metre;
    const rect=(x,y,width,height,rx,fill,stroke,pen)=>add(room,'rect',{x,y,width,height,rx,fill,stroke,'stroke-width':pen});
    rect(0,0,rw,rh,.85,'url(#ax-tiles)','#162c32',.88);
    rect(.06,.06,rw-.12,rh-.12,.8,'none','#687c7a',.19);
    for(const sy of [.45,rh-.66]){
      rect(.9,sy,rw-1.8,.22,.07,'url(#ax-grate)','#273c41',.08);
      for(const x of [rw*.24,rw*.76])add(room,'use',{href:'#ax-strip',transform:'translate('+x+' '+sy+')'});
    }
    const cx=rw/2;
    rect(cx-1.05,rh-.46,2.1,.64,.12,'#293f43',trim[this.team],.12);
    for(const sy of [rh-1.18,rh-1.58])add(room,'use',{href:'#ax-chevron',color:trim[this.team],transform:'translate('+cx+' '+sy+') rotate(180) scale(.7)'});
    const url=URL.createObjectURL(new Blob([new XMLSerializer().serializeToString(root)],{type:'image/svg+xml'}));
    try{const img=new Image();img.src=url;await img.decode();this.background=img;}finally{URL.revokeObjectURL(url);}
  }
  refresh(){this.rotation++;this.sold.clear();}
  item(s){return stock[(this.rotation*2+(s.owner-1)*2+s.index)%stock.length];}
  near(p){return this.stations.find(s=>Math.hypot(s.x-p.x,s.y-p.y)<41);}
  constrain(body){
    const solids=this.stations.map(s=>({x:s.x,y:s.y,w:15,h:18}));
    for(const s of solids){
      const dx=body.x-s.x,dy=body.y-s.y,ox=s.w+12-Math.abs(dx),oy=s.h+12-Math.abs(dy);
      if(ox<=0||oy<=0)continue;
      if(ox<oy){body.x+=Math.sign(dx||1)*ox;body.vx=0;}else{body.y+=Math.sign(dy||1)*oy;body.vy=0;}
    }
  }
  step(p,input,time,dt){
    const motor=p.motor;
    p.carry.update(Math.hypot(input.x,input.y),dt);p.cache=null;
    motor.update({x:input.x||0,y:input.y||0,constrain:b=>this.constrain(b)},dt,this.limit);
    if(input.kit&&input.kit!==p.roomKit)p.changeKit(input.kit);
    p.roomKit=input.kit;
  }
  buy(p){
    const s=this.near(p);if(!s||s.owner!==p.number||this.sold.has(s))return;
    const id=this.item(s);if(p.items.includes(id)||p.credits<prices[id])return;
    const slot=p.items.indexOf(p.carry.item);
    p.items[slot]=id;p.carry.item=id;p.shot=9;p.cache=null;p.credits-=prices[id];this.sold.add(s);
  }
  prompt(p){
    const s=this.near(p);if(!s)return 'Reviens au seuil pour rejoindre le terrain.';
    if(s.owner!==p.number)return 'Borne réservée à '+(this.team?'B':'A')+s.owner;
    if(this.sold.has(s))return 'Offre achetée';
    const item=this.item(s),name=CapacityPoses.profiles[item].label;
    if(p.items.includes(item))return name+' · déjà équipé';
    if(p.credits<prices[item])return name+' · crédits insuffisants';
    return 'Croix / Entrée · '+name+' · '+prices[item]+' crédits · remplace '+CapacityPoses.profiles[p.carry.item].short;
  }
  icon(c,item){
    c.save();c.rotate(.65);c.scale(.65,.65);
    const paint=(d,fill,edge,width,x=0,y=0,turn=0)=>{
      c.save();c.translate(x,y);c.rotate(turn);const path=new Path2D(d);
      if(fill!=='none'){c.fillStyle=fill;c.fill(path);}
      if(width){c.strokeStyle=edge;c.lineWidth=width;c.stroke(path);}c.restore();
    };
    if(item==='rifle')for(const [d,fill,width] of TrialSoldier.riflePaths)paint(d,fill,'#283d42',width);
    else CapacityArt.draw(item,0,paint);
    c.restore();
  }
  draw(c,p,time){
    c.fillStyle='#192b32';c.fillRect(-2000,-2000,4500,4500);
    if(this.background)c.drawImage(this.background,-12,-12,this.w+24,this.h+24);
    const accent=trim[this.team];
    for(const s of this.stations){
      const active=s.owner===p.number&&!this.sold.has(s),ink=active?accent:'#8b9b99';
      c.save();c.translate(s.x,s.y);
      rounded(c,-17,-17,34,41,7,'#192e33');
      rounded(c,-17,-21,34,40,7,'#53696c','#263b40',2);
      rounded(c,-13,-17,26,22,4,'#19363b','#859b94',1.4);
      const id=this.item(s);
      if(!this.sold.has(s)){c.save();c.translate(0,-5);this.icon(c,id);c.restore();}
      label(c,(this.team?'B':'A')+s.owner+' · '+prices[id],0,11,6.3,'#e1ead9');
      rounded(c,-9,16,18,1.8,.7,ink);
      const n=s.left?1:-1;c.translate(n*23,0);
      pathLine(c,[[0,-9],[n*3,-6],[n*3,6],[0,9]],ink,1.5);
      c.restore();
    }
    const cx=this.w/2,cy=this.h*.49;
    c.save();c.translate(cx,cy);
    for(const side of [-1,1]){
      const x=side*20;pathLine(c,[[x-side*5,-3],[x,0],[x-side*5,3]],'#75918e',1.8);
    }
    c.restore();
    label(c,'VESTIAIRE '+(this.team?'B':'A'),this.w/2,this.h*.14,11,accent);
    label(c,'TERRAIN',this.w/2,this.h-32,8,'#aec1b6');
  }
}
