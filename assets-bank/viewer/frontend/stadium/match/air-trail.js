import {BallFlight} from './flight.js';
const AirTrail=(()=>{
  // Offsets and widths are in court units. Each mark is aligned to the actual
  // screen-space velocity, independently of the shell spinning inside the wake.
  const neutral=[{offset:0,width:.96,length:1,ink:'#f4ead1'}];
  const signatures={
    suture:[{offset:-1.6,width:.77,length:1,ink:'#ffe2a1'},{offset:1.55,width:.55,length:.66,ink:'#f1ba70'}],
    hull:[{offset:0,width:1.18,length:1,ink:'#f7f1cf'},{offset:2,width:.61,length:.40,ink:'#ff9b56'}],
    trilobe:[{offset:-2.1,width:.53,length:.62,ink:'#d9e986'},{offset:0,width:.85,length:1,ink:'#edf3ac'},{offset:2.1,width:.53,length:.62,ink:'#d9e986'}],
    reference:[{offset:-2.1,width:.77,length:1,ink:'#ffdc96'},{offset:2.1,width:.77,length:1,ink:'#ffdc96'}]
  };
  const maxAge=.16;
  let mode='neutral';
  function record(m){
    const b=m.ball;
    if((b.kind!=='flight'&&b.kind!=='loose')||Math.hypot(b.vx,b.vy)<35){m.trail.length=0;return;}
    while(m.trail.length&&m.time-m.trail[0].t>maxAge)m.trail.shift();
    m.trail.push({x:b.x,y:b.y,z:b.z,t:m.time});
  }
  function draw(c,m,b,model){
    if(mode==='off'||m.trail.length<2)return;
    const speed=Math.hypot(b.vx,b.vy);
    const seconds=b.kind==='loose'?.055:b.move==='shot'?.105:b.move==='pass'?.073:.087;
    const reach=Math.min(62,speed*seconds);
    if(reach<4)return;
    const line=mode==='neutral'?neutral:signatures[model.id];
    const spine=[];
    let length=0;
    for(let i=m.trail.length-1;i>=0;i--){
      const v=m.trail[i],x=v.x,y=BallFlight.screenY(v.y,v.z,b.move,b.profile);
      const prev=spine.at(-1);
      if(prev){
        const dx=prev.x-x,dy=prev.y-y,step=Math.hypot(dx,dy);
        if(step<.001)continue;
        length+=step;
        prev.nx=-dy/step;prev.ny=dx/step;
      }
      spine.push({x,y,length,nx:prev?.nx||0,ny:prev?.ny||0});
      if(length>=reach)break;
    }
    const available=Math.min(length,reach);
    if(available<2)return;
    c.save();
    c.globalAlpha=b.kind==='loose'?.34:.86;
    for(const strand of line){
      const tail=Math.min(available,reach*strand.length);
      const points=[];
      for(let i=0;i<spine.length;i++){
        const s=spine[i],p=spine[i-1];
        const at=Math.min(s.length,tail),t=p?(at-p.length)/(s.length-p.length):1;
        const x=p?p.x+(s.x-p.x)*t:s.x,y=p?p.y+(s.y-p.y)*t:s.y;
        const u=at/tail,offset=strand.offset*(.65+.35*u);
        points.push({x:x+s.nx*offset,y:y+s.ny*offset,nx:s.nx,ny:s.ny,w:strand.width*(1-u)*Math.min(1,available/9)});
        if(s.length>=tail)break;
      }
      const head=points[0],tip=points.at(-1);
      const fade=c.createLinearGradient(head.x,head.y,tip.x,tip.y);
      fade.addColorStop(0,strand.ink);fade.addColorStop(.68,strand.ink+'a0');fade.addColorStop(1,strand.ink+'00');
      c.beginPath();
      for(const [i,p] of points.entries()){
        const x=p.x+p.nx*p.w,y=p.y+p.ny*p.w;
        if(i)c.lineTo(x,y);else c.moveTo(x,y);
      }
      for(let i=points.length-1;i>=0;i--){const p=points[i];c.lineTo(p.x-p.nx*p.w,p.y-p.ny*p.w);}
      c.closePath();c.fillStyle=fade;c.fill();
    }
    c.restore();
  }
  return {record,draw,setMode(value){mode=value;}};
})();

export {AirTrail};
