import {arenaEffects} from './effects.js';
import {createDrawing} from './ink.js';
import {colors, teamColors, teams, items, regions} from './catalog.js';
const url=name=>new URL('./media/'+name,import.meta.url);
const colorCache=new Map(), pathCache=new Map();
function cssColor(n){
  if(!colorCache.has(n))colorCache.set(n,'#'+((n>>>0)&0xffffff).toString(16).padStart(6,'0')+(n>>>24).toString(16).padStart(2,'0'));
  return colorCache.get(n);
}
export class Arena {
  constructor(canvas){this.canvas=canvas;this.ctx=canvas.getContext('2d');}
  async load(){
    const load=async name=>{const img=new Image();img.src=url(name+'.png');await img.decode();return img;};
    const [court,ball,geo,consoleArt,icons,roomA,roomB]=await Promise.all([load('Court'),load('Ball'),fetch(url('Court.json')).then(r=>r.json()),load('Console'),load('CapacityIcons'),load('Locker20'),load('Locker21')]);
    this.consoleArt=consoleArt;this.icons=icons;
    this.ball=ball;this.geo=geo;
    const bg=document.createElement('canvas');bg.width=1900;bg.height=Math.round(bg.width*geo.height/geo.width);
    const c=bg.getContext('2d');c.drawImage(court,0,0,bg.width,bg.height);
    const k=bg.width/geo.width;
    for(const s of geo.seats){
      const x=bg.width/2+s.x*k,y=bg.height/2-s.y*k;
      c.beginPath();c.arc(x,y,k*.37,0,Math.PI*2);c.fillStyle=['#564947','#435158','#5c544d','#444952'][Math.abs(s.fan)%4];c.fill();
    }
    for(const sign of [-1,1]){
      c.save();c.translate(bg.width/2+sign*geo.goal*k,bg.height/2);c.scale(sign*k,-k);
      c.lineWidth=.07;c.strokeStyle='#c2dfd5';c.beginPath();
      for(let i=0;i<geo.netEdges.length;i+=2){
        const a=geo.netNodes[geo.netEdges[i]],b=geo.netNodes[geo.netEdges[i+1]];
        if(a&&b){c.moveTo(a.x,a.y);c.lineTo(b.x,b.y);}
      }
      c.stroke();c.restore();
    }
    for(let team=0;team<2;team++){
      const d=geo.doors[4+team],r=geo.rooms.find(r=>r.team===team&&r.count===2);
      if(!r)continue;
      c.save();c.translate(bg.width/2+d.x*k,bg.height/2-d.y*k);
      c.rotate(-d.angle*Math.PI/180);
      c.drawImage(team?roomB:roomA,-r.width*k/2,-(r.height/2+r.centre)*k,r.width*k,r.height*k);
      c.restore();
    }
    this.court=bg;this.reset();
  }
  reset(){
    this.rigs=Array.from({length:4},()=>{
      const frame=new Float32Array(41),c=this.ctx;
      const draw=createDrawing(frame.buffer,(yaw)=>c.rotate(yaw),(d,fill,edge,width,x,y,angle,scale,breadth,dynamic)=>{
        let path=dynamic?null:pathCache.get(d);
        if(!path){path=new Path2D(d);if(!dynamic)pathCache.set(d,path);}
        c.save();c.translate(x,y);c.rotate(angle);c.scale(scale*breadth,scale);
        if(fill){c.fillStyle=cssColor(fill);c.fill(path);}
        if(edge&&width>0){c.strokeStyle=cssColor(edge);c.lineWidth=width;c.stroke(path);}
        c.restore();
      });
      return {draw,frame};
    });
  }
  label(text,x,y,size,color,align='center'){
    const c=this.ctx;c.font='bold '+size+'px BarlowLab, sans-serif';c.fillStyle=color;c.textAlign=align;c.textBaseline='middle';c.fillText(text,x,y);
  }
  ring(x,y,r,color,width=1,dash=[]){
    const c=this.ctx;c.beginPath();c.strokeStyle=color;c.lineWidth=width;c.setLineDash(dash);c.arc(x,y,Math.max(.5,r),0,Math.PI*2);c.stroke();c.setLineDash([]);
  }
  reticle(x,y,r,color,time){
    const c=this.ctx;c.lineWidth=Math.max(1,r*.07);c.strokeStyle=color;
    for(let i=0;i<4;i++){const angle=i*Math.PI/2+time*2;c.beginPath();c.arc(x,y,r,angle+.17,angle+Math.PI/2-.17);c.stroke();}
  }
  soldier(i,p,x,y,unit,room=false){
    const rig=this.rigs[i],c=this.ctx;rig.frame.set(p.subarray(0,32));
    if(room){rig.frame[1]=p[34];rig.frame[2]=p[35];rig.frame[5]=rig.frame[7]=p[36];rig.frame[6]=rig.frame[8]=p[37];}
    c.save();c.translate(x,y);c.scale(unit*.0369,unit*.0369);c.lineJoin='round';c.lineCap='round';rig.draw();c.restore();
  }
  draw(game){
    const c=this.ctx,canvas=this.canvas,W=canvas.clientWidth,H=canvas.clientHeight;if(!W||!H)return;
    const dpr=Math.min(devicePixelRatio||1,2),pw=Math.round(W*dpr),ph=Math.round(H*dpr);
    if(canvas.width!==pw||canvas.height!==ph){canvas.width=pw;canvas.height=ph;}
    c.setTransform(pw/W,0,0,ph/H,0,0);c.fillStyle='#0a181d';c.fillRect(0,0,W,H);
    const open=[0,1].map(t=>game.players.some(p=>p[10]===t&&p[33]));
    const panel=Math.min(W*.135,158),left=open[0]?panel:0,right=open[1]?panel:0;
    const k=Math.min((W-left-right)/100,H/62),cx=left+(W-left-right)/2,cy=H/2;
    this.roomHits=[];this.toField=(x,y)=>[(x-cx)/k,(cy-y)/k];
    const xy=(x,y)=>[cx+x*k,cy-y*k];const b=game.board;
    c.save();c.beginPath();c.rect(left,0,W-left-right,H);c.clip();
    c.drawImage(this.court,cx-50.6667*k,cy-32.6667*k,101.3333*k,65.3333*k);
    for(let t=0;t<2;t++){
      const [x,y]=xy(...game.gates[t]);const col=teamColors[t];
      c.save();c.translate(x,y);c.rotate(-this.geo.doors[t+4].angle*Math.PI/180);c.fillStyle='#182a30';c.strokeStyle=col;c.lineWidth=1.5;
      c.fillRect(-2*k,-.6*k,4*k,1.2*k);c.strokeRect(-2*k,-.6*k,4*k,1.2*k);c.restore();
      this.label('V',x,y,Math.max(8,k),col);
    }
    for(const p of game.players){
      if(!p[33]&&p[43]){const [x,y]=xy(p[44],p[45]);this.reticle(x,y,k*(p[9]===1?3.8:p[9]===2?.88:.72),colors[game.players.indexOf(p)],b[0]);}
      if(!p[33]&&p[46]){const [x,y]=xy(p[47],p[48]);this.ring(x,y,k*.38,'#f1deb3',1.5);c.fillStyle='#fff0c1';c.fillRect(x-1,y-1,2,2);}
      for(const [idx,col] of [[p[49],colors[game.players.indexOf(p)]],[p[15]?p[50]:-1,'#ffda79']]){
        const target=game.players[idx];if(target&&!p[33]){const [x,y]=xy(target[1],target[2]);this.reticle(x,y,1.12*k,col,b[0]);}
      }
    }
    for(const [x,y,r] of game.objects[3])this.ring(...xy(x,y),k*r,'#fc9269',1.6,[4,3]);
    for(const [x,y,hx,hy,mobile,owner,age,cooldown,offensive,released] of game.objects[2]){
      if(!released)continue;
      const [px,py]=xy(x,y),angle=Math.atan2(hx,hy),unit=k*.0369/.82;
      this.ring(px,py,.8*k,colors[owner],1);c.save();c.translate(px,py);c.scale(unit,unit);
      const drawing={x:0,y:0,age,angle,hullYaw:angle,flash:Math.max(0,(cooldown-.58)/.12)};
      if(mobile)arenaEffects.drone(c,drawing,offensive?'attack':'defend');else arenaEffects.turret(c,drawing);
      c.restore();
    }
    game.players.forEach((p,i)=>{
      if(p[33])return;
      const [x,y]=xy(p[1],p[2]);this.ring(x,y,k*.94,colors[i],i===game.pilot?2:1);
      this.soldier(i,p,x,y,k);
      if(p[51]||p[52]){
        c.save();c.translate(x,y);c.scale(k*.0369/.82,k*.0369/.82);
        const field={open:1,kick:p[54],impact:p[54]},origin={x:0,y:0};
        if(p[51])arenaEffects.shield(c,field,origin);
        if(p[52])arenaEffects.reflector(c,field,origin,Math.atan2(p[7],p[8]));
        c.restore();
      }
      this.label('J'+(i+1),x,y-k*1.6,Math.max(9,k*.83),colors[i]);
      if(p[32]<150){c.fillStyle='#16272c';c.fillRect(x-k,y+1.25*k,k*2,2);c.fillStyle=colors[i];c.fillRect(x-k,y+1.25*k,k*2*p[32]/150,2);}
    });
    for(const [x,y,vx,vy,style,team] of game.objects[0]){
      const [px,py]=xy(x,y),d=Math.hypot(vx,vy)||1;c.lineWidth=Math.max(2,k*.22);c.strokeStyle=style===1?'#ffc478':teamColors[team];c.beginPath();c.moveTo(px-vx/d*k*.8,py+vy/d*k*.8);c.lineTo(px,py);c.stroke();
    }
    for(const [x,y,r,t,kind,duration] of game.objects[1]){
      const a=Math.max(0,1-t/duration);c.globalAlpha=a;this.ring(...xy(x,y),Math.max(.4,r)*(1-a*.65)*k,kind===1?'#ffd18a':'#d7f0eb',2);c.globalAlpha=1;
    }
    const [bx,by]=xy(b[3],b[4]);c.save();c.translate(bx,by-b[5]*k*.38);c.rotate(-b[6]);c.drawImage(this.ball,-k*.7,-k*.52,k*1.4,k*1.04);c.restore();c.restore();
    for(let t=0;t<2;t++)if(open[t])this.drawRoom(game,t,t?W-panel:0,panel,H);
  }
  drawRoom(game,team,start,width,H){
    const c=this.ctx,tc=teamColors[team];c.fillStyle='#12292e';c.fillRect(start,0,width,H);c.fillStyle=tc;c.fillRect(team?start:start+width-2,0,2,H);
    this.label('VESTIAIRE',start+width/2,17,Math.min(11,width/8),tc);
    this.label(teams[team].toUpperCase(),start+width/2,35,Math.min(17,width/6),'#fff2d6');
    const k=Math.min((width-10)/6,(H-90)/13),cx=start+width/2,base=(H+50+12*k)/2;
    const xy=(x,y)=>[cx+x*k,base-y*k];c.fillStyle='#233d42';c.fillRect(cx-2.8*k,base-12.4*k,5.6*k,12.4*k);
    c.strokeStyle='#38545a';c.lineWidth=1;for(let i=0;i<=12;i++){c.beginPath();c.moveTo(cx-2.8*k,base-i*k);c.lineTo(cx+2.8*k,base-i*k);c.stroke();}
    for(let j=0;j<4;j++){
      const seat=team*2+(j>>1),p=game.players[seat],[x,y]=xy(...game.stations[team][j]),id=game.setup.seats[seat].offers[j%2];
      const active=p[33]&&p[42]===j;c.fillStyle=active?'#3a5454':'#152b30';c.strokeStyle=active?colors[seat]:'#5b7474';c.lineWidth=active?2:1;
      const w=k*1.82,h=k*1.74;c.fillRect(x-w/2,y-h/2,w,h);c.strokeRect(x-w/2,y-h/2,w,h);
      c.drawImage(this.consoleArt,x-w/2,y-h/2,w,h);
      const [u,v,u2,v2]=regions[id],scale=Math.min(w*.62/(u2-u),h*.51/(v2-v));
      c.drawImage(this.icons,u,v,u2-u,v2-v,x-(u2-u)*scale/2,y-h*.34,(u2-u)*scale,(v2-v)*scale);
      this.label(game.sold[seat][j%2]?'✓':'J'+(seat+1)+' · '+String.fromCharCode(65+j%2),x,y+h*.26,Math.max(8,k*.41),colors[seat]);
      this.roomHits.push({x:x-w/2,y:y-h/2,w,h,seat,station:j,title:items[id].name});
    }
    game.players.forEach((p,i)=>{if(p[33]&&p[10]===team){const [x,y]=xy(p[34],p[35]);this.ring(x,y,k*.62,colors[i],1.5);this.soldier(i,p,x,y,k*.86,true);}});
    this.label('↓  TERRAIN',cx,Math.min(H-10,base+k*.64),Math.max(8,Math.min(11,width/9)),tc);
    this.roomHits.push({x:start,y:base-2,w:width,h:H-base+2,team,station:-1,title:'Terrain'});
  }
}
