export function goalPainter(net) {
  const {mesh,half}=net, span=half/31.5;
  const still=new Float32Array(mesh.nodes.flatMap(n=>[n.x,n.y,n.z]));
  const lengths=mesh.edges.map(([a,b])=>Math.hypot(...[0,1,2].map(k=>still[3*a+k]-still[3*b+k])));
  const shell=new Path2D('M-9.55 0C-9.55-2.8-4.85-5.85.05-5.85C4.95-5.85 9.55-2.7 9.55 0C9.55 2.9 4.85 5.85-.05 5.85C-5.05 5.85-9.55 2.9-9.55 0Z');
  const panel=new Path2D('M-8.474-2.419C-4.1-2.55-.95 2.65 6.147 4.269C4.416 5.226 2.204 5.85-.05 5.85C-5.05 5.85-9.55 2.9-9.55 0C-9.55-.812-9.155-1.645-8.474-2.419Z');
  const shade=new Path2D('M-8.65.75C-5.6 3.65-1.8 4.15 1.4 3.76C4.78 3.35 7.2 1.96 8.6.57C6.85 3.8 3.5 5.3-.2 5.24C-4.6 5.2-7.45 3.1-8.65.75Z');
  function stroke(c,x,y,u,v,ink,pen){
    c.strokeStyle=ink;c.lineWidth=pen;c.beginPath();c.moveTo(x,y);c.lineTo(u,v);c.stroke();
  }
  function shellArt(c,frame,depth=0){
    const scale=net.shellScale*(1-.28*depth);
    c.save();c.translate(frame.x,frame.y);c.rotate(frame.yaw);c.scale(scale,scale);
    c.fillStyle='#edb951';c.fill(shell);c.fillStyle='#24474c';c.fill(panel);c.fillStyle='#182c3422';c.fill(shade);
    c.strokeStyle='#243537';c.lineWidth=.98;c.stroke(shell);
    if(depth>0){c.fillStyle='rgba(12,27,half+1,'+(.40*depth)+')';c.fill(shell);}
    c.restore();
  }
  const tray=new Path2D();
  net.rail.forEach(([x,y],i)=>{
    const px=1.35+.86*x,py=.91*y;
    if(i===0)tray.moveTo(px,py);else tray.lineTo(px,py);
  });
  tray.closePath();
  function floorTray(c,opening,frame){
    c.save();c.clip(tray);
    if(opening>0){
      const well=c.createLinearGradient(1,0,20,0);
      well.addColorStop(0,'#1d3036');well.addColorStop(.28,'#101e23');well.addColorStop(.78,'#112228');well.addColorStop(1,'#21363b');
      c.fillStyle=well;c.fillRect(0,-half-1,22,2*half+2);
      if(frame && frame.z<net.radiusZ && !frame.collected){
        const depth=Math.min(1,(net.radiusZ-frame.z)/17);
        shellArt(c,frame,depth);
      }
    }
    const left=net.trayX-10.6*opening,right=net.trayX+10.6*opening;
    c.fillStyle='#2c474c';c.fillRect(-12,-half-1,left+12,2*half+2);
    c.fillStyle='#2a4349';c.fillRect(right,-half-1,32-right,2*half+2);
    stroke(c,left-.30,-half-1,left-.30,half+1,'#476165',.31);
    stroke(c,right+.10,-half-1,right+.10,half+1,'#213940',.50);
    c.restore();c.strokeStyle='#233c42';c.lineWidth=.40;c.stroke(tray);
    c.strokeStyle='#819e9c';c.lineWidth=.95;
    for(const side of [-1,1]){
      c.beginPath();c.moveTo(1,side*29.5*span);c.quadraticCurveTo(11,side*19.5*span,20,side*17.01*span);c.stroke();
    }
  }
  // Draw only the portions visible above the oval on the foreground pass. The
  // same depth and elliptical footprint are used by the collision solver.
  function aboveBall(x,y,z,f,c,s) {
    const dx=x-f.x,dy=y-f.y,u=(c*dx+s*dy)/net.radiusX,v=(-s*dx+c*dy)/net.radiusY;
    const r=1-u*u-v*v;
    return r>=0 && z>=f.z+net.radiusY*.89*Math.sqrt(r)-.55;
  }
  function cords(c,points,f,front,detail) {
    const cs=f?Math.cos(f.yaw):0,sn=f?Math.sin(f.yaw):0;
    for(let i=0;i<mesh.edges.length;i++){
      const [a,b]=mesh.edges[i],j=a*3,k=b*3,x=points[j],y=points[j+1],z=points[j+2];
      const dx=points[k]-x,dy=points[k+1]-y,dz=points[k+2]-z;
      const ink='#86a9a7';
      const pen=detail?.70:.80;
      if(!front){
        if(detail)stroke(c,x+.2,y+.46,x+dx+.2,y+dy+.46,'#172d33aa',1.0);
        stroke(c,x,y,x+dx,y+dy,ink,pen);
      }else if(Math.min(x,x+dx)<f.x+8 && Math.max(x,x+dx)>f.x-8 && Math.min(y,y+dy)<f.y+8 && Math.max(y,y+dy)>f.y-8){
        const steps=16;
        let start=-1;
        for(let n=0;n<=steps;n++){
          const t=(n+.5)/steps,visible=n<steps && aboveBall(x+dx*t,y+dy*t,z+dz*t,f,cs,sn);
          if(visible && start<0)start=n/steps;
          if(!visible && start>=0){
            const end=n/steps;
            stroke(c,x+dx*start,y+dy*start,x+dx*end,y+dy*end,ink,pen);
            start=-1;
          }
        }
      }
    }
  }
  function energyLight(c,pulse,time,f,scale,front){
    const age=time-pulse.contact;
    if(age<0||age>1.3)return;
    const points=f.points,groups=new Array(13),cs=Math.cos(f.yaw),sn=Math.sin(f.yaw);
    const stretch=mesh.edges.map(([a,b],i)=>Math.max(0,Math.hypot(points[3*a]-points[3*b],points[3*a+1]-points[3*b+1],points[3*a+2]-points[3*b+2])/lengths[i]-1));
    function segment(intensity,x,y,u,v){
      const bucket=Math.min(12,Math.round(intensity*12));
      if(bucket<1)return;
      const path=groups[bucket]??=new Path2D();
      path.moveTo(x,y);path.lineTo(u,v);
    }
    for(const p of pulse.parts){
      const light=pulse.emission(age,p.distance,stretch[p.i],p.source);
      if(light<1/24)continue;
      const x=points[p.a],y=points[p.a+1],dx=points[p.b]-x,dy=points[p.b+1]-y;
      if(front){
        const px=x+p.mid*dx,py=y+p.mid*dy,z=points[p.a+2]+p.mid*(points[p.b+2]-points[p.a+2]);
        const bx=px-f.x,by=py-f.y;
        const onShell=((bx*cs+by*sn)/net.radiusX)**2+((-bx*sn+by*cs)/net.radiusY)**2<=1.05;
        if(!onShell||!(aboveBall(px,py,z,f,cs,sn)||(p.source&&p.distance<1.6&&age<.048)))continue;
      }
      segment(light,x+dx*p.start,y+dy*p.start,x+dx*p.end,y+dy*p.end);
    }
    if(!front)for(const p of pulse.railParts){
      const light=pulse.emission(age,p.distance)*.7;
      if(light>.045)segment(light,p.p[0],p.p[1],p.q[0],p.q[1]);
    }
    c.save();c.lineCap='round';c.lineJoin='round';
    const layers=[
      [4.1,2.4,'#16d9ed',.15],[2.25,1.5,'#24eaf3',.41],
      [1.01,.92,'#43fbfc',.90],[.45,.47,'#d7ffff',1]
    ];
    const bloom=.4+.6*Math.min(1,age/.035);
    for(const [pen,minPx,ink,alpha] of layers){
      c.strokeStyle=ink;c.lineWidth=Math.max(pen>1.1?pen*bloom:pen,minPx/scale);
      for(let i=1;i<groups.length;i++)if(groups[i]){
        c.globalAlpha=alpha*i/12;c.stroke(groups[i]);
      }
    }
    c.restore();
  }
  function paint(c,shot,time,k,sign){
    const {pulse}=shot, f=shot.at(time),detail=k>2;
    floorTray(c,f.hatch,f);
    const aboveFloor=f.z>=net.radiusZ;
    if(aboveFloor){
      const altitude=f.z-net.radiusZ;
      c.save();c.translate(f.x+sign*(.45+altitude*.16),f.y+.8+altitude*.32);c.rotate(f.yaw);
      c.globalAlpha=1-f.hatch;
      c.beginPath();c.ellipse(0,0,net.radiusX*.96,net.radiusY*.92,0,0,Math.PI*2);
      c.fillStyle='#142e34a8';c.fill();c.restore();
    }
    if(time<shot.events.contact && time>.012){
      const length=Math.min(15,4+f.v*.047),yaw=Math.atan2(f.y-shot.at(time-.012).y,f.x-shot.at(time-.012).x);
      c.save();c.translate(f.x,f.y);c.rotate(yaw);
      const grad=c.createLinearGradient(-length-5,0,-3,0);grad.addColorStop(0,'#e6e9d700');grad.addColorStop(1,'#e6e9d794');
      c.beginPath();c.moveTo(-length-5,0);c.quadraticCurveTo(-10,-.7,-3,-1.15);c.lineTo(-3,1.15);c.closePath();c.fillStyle=grad;c.fill();c.restore();
    }
    cords(c,f.points,f,false,detail);
    energyLight(c,pulse,time,f,k,false);
    if(aboveFloor){
      shellArt(c,f);cords(c,f.points,f,true,detail);
      energyLight(c,pulse,time,f,k,true);
    }
  }
  function rest(c,k){
    floorTray(c,0,null);cords(c,still,null,false,k>2);
  }
  return {paint,rest};
}
