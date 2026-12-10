// The Stadium drawing uses nine units per metre. The projected knots follow the
// 7.6 by 9.2 diamond repeat. Depth makes the mouth open to an incoming shot.
export function createGoalNet(opening) {
  const hz = 240, dt = 1 / (hz * 2);
  const shellScale = .3321;
  const span = opening / 7, half = 31.5 * span, radiusX = shellScale * (9.55 + .49), radiusY = shellScale * (5.85 + .49), radiusZ = 1.98;
  const halfFrame = [[0,half]];
  function curve(cx, cy, x, y) {
    cy*=span;y*=span;
    const [sx,sy]=halfFrame.at(-1);
    for(let i=1;i<=32;i++) {
      const t=i/32,s=1-t;
      halfFrame.push([s*s*sx+2*s*t*cx+t*t*x,s*s*sy+2*s*t*cy+t*t*y]);
    }
  }
  curve(5,31.5,15,27.5);
  curve(19,26.5,19,22.5);
  // Upper half of Q24 0 19 -22.5, split at the midpoint.
  curve(21.5,11.25,21.5,0);
  function depth(y) {
    y=Math.abs(y);
    if(y>=half) return 0;
    const i=halfFrame.findIndex(p=>p[1]<=y),a=halfFrame[i-1],b=halfFrame[i];
    return a[0]+(b[0]-a[0])*(y-a[1])/(b[1]-a[1]);
  }
  function inside(x,y) {return x>=0 && Math.abs(y)<half && x<=depth(y);}
  function geometry() {
    const nodes=[], edges=[], springs=[], keys=new Map();
    function node(x,y,pin) {
      const key=x.toFixed(5)+','+y.toFixed(5);
      if(keys.has(key)) return keys.get(key);
      const u=x/Math.max(.0001,depth(y));
      const z=1+21*(1-u**3),index=nodes.length;
      nodes.push({x,y,z,pin:pin||x===0});keys.set(key,index);return index;
    }
    function spring(a,b,k,damping) {
      const p=nodes[a],q=nodes[b];
      springs.push({a,b,k,damping,rest:Math.hypot(p.x-q.x,p.y-q.y,p.z-q.z)});
    }
    for(let column=0;column<6;column++) {
      const x=column*3.8,nx=(column+1)*3.8;
      for(let row=-4;row<=4;row++) {
        const y=(row+(column%2===0?.5:0))*9.2*span;
        for(const sign of [-1,1]) {
          const ny=y+sign*4.6*span;
          const starts=inside(x,y),ends=inside(nx,ny);
          if(!starts&&!ends)continue;
          let a=[x,y],b=[nx,ny];
          if(!starts||!ends){
            let lo=0,hi=1;
            for(let step=0;step<28;step++) {
              const t=(lo+hi)/2;
              if(inside(x+(nx-x)*t,y+(ny-y)*t)===starts)lo=t;else hi=t;
            }
            const cut=[x+(nx-x)*(lo+hi)/2,y+(ny-y)*(lo+hi)/2];
            if(starts)b=cut;else a=cut;
          }
          const i=node(...a,!starts),j=node(...b,!ends);
          if(i===j)continue;
          edges.push([i,j]);spring(i,j,165,1.05);
        }
      }
    }
    // A soft resistance to folding transmits load across successive knots.
    const neighbours=nodes.map(()=>[]);
    for(const [a,b] of edges){neighbours[a].push(b);neighbours[b].push(a);}
    for(let a=0;a<nodes.length;a++) {
      const linked=new Set(neighbours[a]);
      for(const mid of neighbours[a])for(const b of neighbours[mid]){
        if(b>a&&!linked.has(b)){spring(a,b,24,.38);linked.add(b);}
      }
    }
    return {nodes,edges,springs};
  }
  const mesh=geometry(),count=mesh.nodes.length;
  const postTarget=Math.min(19.5*span,half-12);
  const shots={centre:{target:0,slope:0},haut:{target:-postTarget,slope:0},bas:{target:postTarget,slope:0},oblique:{target:12*span,slope:.48}};
  const trayX=10.2, openTime=.25, dropTime=.44, closeAt=.59, closeTime=.34;
  function ease(t){
    const u=Math.max(0,Math.min(1,t));
    return u*u*(3-2*u);
  }

  function simulate(mode, power, arrival=null) {
    const {target,slope}=arrival||shots[mode];
    const speed=arrival?Math.max(90,Math.min(390,arrival.speed)):(107+power*1.22)/Math.hypot(1,slope);
    const rest=new Float64Array(count*3);
    mesh.nodes.forEach(({x,y,z},i)=>rest.set([x,y,z],i*3));
    const pos=rest.slice(),vel=new Float64Array(count*3),force=vel.slice();
    const ball={x:-105,y:target+slope*(-105-15),z:10.2,vx:speed,vy:speed*slope,vz:0,yaw:Math.atan(slope)-.38,spin:-2.8};
    if(arrival)Object.assign(ball,{x:0,y:target,z:10.2,yaw:arrival.yaw});
    const samples=[], events={line:null,contact:null};
    let impact=null, contactId=-1, t=0, pocketOffset=0, caught=false;
    let heldAt=null, trayY=0, openedAt=null, hatch=0, collected=false;
    const directionX=1/Math.hypot(1,slope),directionY=slope*directionX;
    function frame() {
      samples.push({points:new Float32Array(pos),x:ball.x,y:ball.y,z:ball.z,yaw:ball.yaw,
        v:Math.hypot(ball.vx,ball.vy),hatch,collected});
    }
    function catchCord(edge,u){
      const [i,j]=mesh.edges[edge],a=i*3,b=j*3;
      impact={x:pos[a]+u*(pos[b]-pos[a]),y:pos[a+1]+u*(pos[b+1]-pos[a+1]),u};
      events.contact=t;contactId=edge;caught=true;
      pocketOffset=(impact.x-ball.x)*directionX+(impact.y-ball.y)*directionY;
    }
    function advance() {
      const c=Math.cos(ball.yaw),s=Math.sin(ball.yaw);
      // The trailing edge crosses the pitch-side paint before the scoring cue.
      if(events.line===null && ball.x-Math.hypot(radiusX*c,radiusY*s)>=0){events.line=t;}
      for(let k=0;k<force.length;k++)force[k]=-7*(pos[k]-rest[k])-.66*vel[k];
      for(const link of mesh.springs) {
        const a=link.a*3,b=link.b*3,x=pos[b]-pos[a],y=pos[b+1]-pos[a+1],z=pos[b+2]-pos[a+2];
        const len=Math.max(.001,Math.hypot(x,y,z));
        const approach=((vel[b]-vel[a])*x+(vel[b+1]-vel[a+1])*y+(vel[b+2]-vel[a+2])*z)/len;
        const tension=(link.k*(len-link.rest)+link.damping*approach)/len;
        force[a]+=x*tension;force[a+1]+=y*tension;force[a+2]+=z*tension;
        force[b]-=x*tension;force[b+1]-=y*tension;force[b+2]-=z*tension;
      }
      let bx=0,by=0,bz=0;
      if(ball.x>-radiusX && ball.z+radiusZ>0){
        // Closest point on each live cord in scaled ellipsoid space. The equal
        // and opposite contact impulse is shared by the two actual endpoints.
        const rx=radiusX+.38,ry=radiusY+.38,rz=radiusZ+.38;
        let closest=Infinity,closestEdge=-1,closestU=0;
        for(let edge=0;edge<mesh.edges.length;edge++){
          const [i,j]=mesh.edges[edge],a=i*3,b=j*3;
          const dx=pos[b]-pos[a],dy=pos[b+1]-pos[a+1],dz=pos[b+2]-pos[a+2];
          const ax=pos[a]-ball.x,ay=pos[a+1]-ball.y,az=pos[a+2]-ball.z;
          const ex=(dx*c+dy*s)/rx,ey=(-dx*s+dy*c)/ry,ez=dz/rz;
          const ox=(ax*c+ay*s)/rx,oy=(-ax*s+ay*c)/ry,oz=az/rz;
          const u=Math.max(0,Math.min(1,-(ex*ox+ey*oy+ez*oz)/(ex*ex+ey*ey+ez*ez)));
          const h=1-u,qx=ox+ex*u,qy=oy+ey*u,qz=oz+ez*u,r=Math.hypot(qx,qy,qz);
          if(!impact&&r<closest){closest=r;closestEdge=edge;closestU=u;}
          if(r>=1)continue;
          let nx=qx/rx*c-qy/ry*s,ny=qx/rx*s+qy/ry*c,nz=qz/rz;
          const norm=Math.max(1e-6,Math.hypot(nx,ny,nz));
          nx/=norm;ny/=norm;nz/=norm;
          const vx=ball.vx-vel[a]*h-vel[b]*u,vy=ball.vy-vel[a+1]*h-vel[b+1]*u,vz=ball.vz-vel[a+2]*h-vel[b+2]*u;
          const rel=nx*vx+ny*vy+nz*vz;
          const f=Math.max(0,1950*(1-r)*r/norm+14*rel);
          const tx=vx-rel*nx,ty=vy-rel*ny,tz=vz-rel*nz;
          const grip=Math.min(6,.48*f/Math.max(.001,Math.hypot(tx,ty,tz)));
          const fx=f*nx+grip*tx,fy=f*ny+grip*ty,fz=f*nz+grip*tz;
          force[a]+=fx*h;force[a+1]+=fy*h;force[a+2]+=fz*h;
          force[b]+=fx*u;force[b+1]+=fy*u;force[b+2]+=fz*u;
          bx-=fx;by-=fy;bz-=fz;
          if(!impact)catchCord(edge,u);
        }
        // A narrow, nose-first shot can fit between the drawn strands. The
        // energy mesh catches it on the net surface and loads the nearest cord.
        if(arrival&&!impact&&closestEdge>=0&&ball.x>=depth(ball.y)*Math.cbrt((22-ball.z)/21)){
          catchCord(closestEdge,closestU);
        }
      }
      if(caught){
        // After the oval seats against a cord, the diamond cannot slip over
        // its nose. This unilateral catch loads the two original contact knots
        // and releases as the ball backs away from the recovering pocket.
        const [i,j]=mesh.edges[contactId],a=3*i,b=3*j,u=impact.u,h=1-u;
        const gap=(pos[a]*h+pos[b]*u-ball.x)*directionX+(pos[a+1]*h+pos[b+1]*u-ball.y)*directionY;
        const closing=(ball.vx-vel[a]*h-vel[b]*u)*directionX+(ball.vy-vel[a+1]*h-vel[b+1]*u)*directionY;
        if(gap>pocketOffset+.6 && closing<0)caught=false;
        else if(gap<pocketOffset){
          const impulse=Math.max(0,680*(pocketOffset-gap)+5.5*closing);
          force[a]+=directionX*impulse*h;force[a+1]+=directionY*impulse*h;
          force[b]+=directionX*impulse*u;force[b+1]+=directionY*impulse*u;
          bx-=directionX*impulse;by-=directionY*impulse;
        }
      }
      for(let i=0;i<count;i++)if(!mesh.nodes[i].pin){
        for(let k=i*3;k<i*3+3;k++){vel[k]+=force[k]*dt/.13;pos[k]+=vel[k]*dt;}
      }
      if(heldAt===null){
        ball.vx+=bx*dt;ball.vy+=by*dt;
        if(impact)ball.vz+=(bz-107)*dt;
        // The pocket has absorbed the incoming shot. Guide the captured shell
        // down onto the tray as the cords recoil around it.
        if(impact && ball.vx<=0){
          heldAt=t;trayY=Math.max(-16*span,Math.min(16*span,ball.y+ball.vy*.035));
          caught=false;
        }
      }else{
        const rate=11;
        ball.vx+=((trayX-ball.x)*rate*rate-2*rate*ball.vx)*dt;
        ball.vy+=((trayY-ball.y)*rate*rate-2*rate*ball.vy)*dt;
        if(openedAt===null){
          ball.vz-=107*dt;
          if(t-heldAt>.64 && ball.z<=radiusZ+.01){
            openedAt=t;
          }
        }
      }
      if(impact)ball.spin*=Math.exp(-5.4*dt);
      ball.x+=ball.vx*dt;ball.y+=ball.vy*dt;
      if(openedAt===null){
        ball.z+=ball.vz*dt;
        if(ball.z<radiusZ){ball.z=radiusZ;ball.vz=0;}
      }else{
        const age=t+dt-openedAt;
        hatch=ease(age/openTime)*(1-ease((age-closeAt)/closeTime));
        ball.z=radiusZ-17*ease((age-openTime)/dropTime);
        ball.vz=0;collected=age>=closeAt+closeTime;
      }
      ball.yaw+=ball.spin*dt;t+=dt;
    }
    frame();
    // Keep an identical post-contact window for every power setting.
    const duration=Math.ceil((113/speed+2.25)*hz)/hz;
    for(let i=0;i<Math.round(duration*hz);i++){advance();advance();frame();}
    return {samples,events,duration,impact,contactId,power};
  }
  const rail=[...halfFrame.map(([x,y])=>[x,-y]),...halfFrame.slice(0,-1).reverse()];
  return {mesh,simulate,hz,half,trayX,shellScale,radiusX,radiusY,radiusZ,depth,rail};
}
