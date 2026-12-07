/* One overhead vector drawing for game, magnifier and Illustrator boards. */
(() => {
  const shapeCache=new Map();
  const colors={edge:'#283b42',cloth:'#607783',clothDark:'#475d65',glove:'#737369',gloveEdge:'#334346',
    shell:'#c9bfa5',rim:'#414e50',steel:'#708685',steelEdge:'#34464b',rubber:'#344047',amber:'#c99161'};
  const rotate=(a,t)=>[a[0]*Math.cos(t)-a[1]*Math.sin(t),a[0]*Math.sin(t)+a[1]*Math.cos(t)];
  const add=(a,b)=>[a[0]+b[0],a[1]+b[1]];
  const mix=(a,b,t)=>[a[0]+(b[0]-a[0])*t,a[1]+(b[1]-a[1])*t];
  const N=n=>Math.round(n*100)/100;
  const P=p=>N(p[0])+' '+N(p[1]);

  // The receiver, ribbed fore-end and stock follow the bank's rifle-01 silhouette.
  const riflePaths=[
    ['M-2.7 2 H2.7 L4 9.5 L2.9 11 H-3.1 L-3.8 9.5Z','#b68658',1.45],
    ['M-1.6 -23.6 H1.6 V-11.4 H-1.6Z','#788f91',1.35],
    ['M-2.65 -24.8 H2.65 V-21.7 H-2.65Z','#becbc3',1.25],
    ['M-3.25 -16.3 L-1.8 -17.2 H1.9 L3.25 -16.2 L3.7 -5.2 H-3.7Z','#bf955d',1.45],
    ['M-2.4 -14.1 H2.4 M-2.6 -11.9 H2.6','none',.85],
    ['M-3.4 -7.2 L-2 -8.2 H2 L4 -6.6 V2.5 L2.7 4.1 H-2.8 L-4 2.7Z','#697e84',1.45],
    ['M-1.3 -6.1 H1.3 V.7 H-1.3Z','#88e0d1',.66],
    ['M-2.8 8.3 H2.8','none',1.05]
  ];
  const discharge={
    pistol:{reach:23,halfSpan:15},rifle:{reach:31,halfSpan:12},
    sniper:{reach:49,halfSpan:6}, grenade:{reach:19,halfSpan:13}, turret:{reach:0,halfSpan:0}, parry:{reach:0,halfSpan:0}
  };
  function draw(s,emit,weapon=true){
    const R=TrialRig.solve(s),C=colors;
    const muzzle=R.muzzle;
    const heat=Math.min(1,(s.flash||0)*1.45);
    const activePorts=heat?'rgb('+Math.round(51+158*heat)+' '+Math.round(80+172*heat)+' '+Math.round(88+167*heat)+')':'#335058';
    let layerName='body',widthScale=1;
    function put(d,fill,stroke,width,at=[0,0],rotation=0,scale=1,dynamic=false,layer=layerName){
      emit({d,fill,stroke,width,x:at[0],y:at[1],rotation,scale,widthScale,dynamic,layer});
    }
    function line(a,b,width,color){put('M'+P(a)+' L'+P(b),'none',color,width,[0,0],0,1,true);}
    function sleeveContour(a,b,start,end){
      const vx=b[0]-a[0],vy=b[1]-a[1],L=Math.hypot(vx,vy)||1,ux=vx/L,uy=vy/L;
      const side=(p,r)=>[p[0]-uy*r,p[1]+ux*r];
      const tip=(p,k)=>[p[0]+ux*k,p[1]+uy*k];
      return 'M'+P(side(a,start))+' Q'+P(tip(a,-start*1.48))+' '+P(side(a,-start))+
        ' L'+P(side(b,-end))+' Q'+P(tip(b,end*1.48))+' '+P(side(b,end))+' Z';
    }
    function sleeve(a,b,start,end,fill,edge,width){
      put(sleeveContour(a,b,start,end),fill,edge,width,[0,0],0,1,true);
    }
    // Two hand-drawn boot profiles share the forefoot. The airborne heel
    // shortens, exposing its rear lip. Toe cap and heel tab follow the same drawing.
    function boot(at,yaw,scale,fold,lift,side){
      // Three continuous silhouettes: flat contact, folded heel and
      // passing boot seen along its outside edge. The clamp stays at
      // the same ankle socket throughout the blend.
      const passing=lift*(.42+.58*fold);
      const inner=side>0?-1:1;
      const into=(x,amount)=>N(x+inner*amount*passing);
      const shape=(flat,raised)=>N(flat+(raised-flat)*fold);
      const toe=shape(-9.8,-8.1),heel=shape(7.6,4.0),corner=shape(5.3,1.65);
      const tip=N(toe+2.55*passing);
      const outline='M-3.8 '+corner+' L-4.1 .6 Q'+into(-5.3,.5)+' -2.7 '+into(-4.8,1)+' '+N(-6.4+1.2*passing)+
        ' Q'+into(-4.6,1.3)+' '+tip+' '+into(-1.6,1.6)+' '+tip+
        ' Q'+into(2.5,1.45)+' '+N(shape(-10.6,-8.8)+2.5*passing)+' '+into(4.1,1.1)+' '+N(shape(-7.5,-6.8)+1.4*passing)+
        ' Q'+into(5.1,.7)+' -5.3 4.6 -2.8 L3.7 '+shape(2.4,.85)+
        ' L3.8 '+shape(5.9,2.4)+' Q2.8 '+heel+' -.5 '+heel+' Q-3.5 '+heel+' -3.8 '+corner+'Z';
      put(outline,C.rubber,'#222e32',1.7,at,yaw,scale,true);
      put('M'+into(-3.35,1)+' '+N(-5.5+1.5*passing)+' Q'+into(-.8,1.3)+' '+N(shape(-8,-6.9)+2.1*passing)+
        ' '+into(3.45,1.1)+' '+N(-6.2+1.5*passing)+' L'+into(3.4,.65)+' '+N(-4.4+.9*passing)+
        ' Q.1 '+N(-5.2+.9*passing)+' -3.3 '+N(-3.7+.8*passing)+'Z','#84928b','none',0,at,yaw,scale,true);
      const tab=shape(3.55,.65);
      put('M-3 '+tab+' Q-.1 '+shape(4.1,1.1)+' 3.25 '+tab+' L3 '+shape(5.75,2.65)+' Q.4 '+shape(7.0,3.8)+' -2.7 '+shape(5.85,2.7)+'Z',
        '#bd9068','#544c40',.7,at,yaw,scale,true);
    }
    function clothedArm(a,side){
      const {shoulder,elbow,wrist}=a;
      // Paint both halves inside a single border. Even with a folded elbow there is cloth
      // across the joint, and the sleeve ends inside the gauntlet.
      const sleevePath=sleeveContour(shoulder,elbow,4.1,3.45)+sleeveContour(elbow,wrist,3.45,2.35);
      put(sleevePath,'none',C.edge,1.65,[0,0],0,1,true);
      put(sleevePath,C.cloth,'none',0,[0,0],0,1,true);
      const outside=rotate([side,0],R.chestYaw);
      const panel=(t,edge)=>P([elbow[0]+(wrist[0]-elbow[0])*t+outside[0]*edge,
        elbow[1]+(wrist[1]-elbow[1])*t+outside[1]*edge]);
      put('M'+panel(-.03,1.00)+' Q'+panel(.04,2.52)+' '+panel(.21,2.39)+' L'+panel(.68,1.82)+
        ' Q'+panel(.48,.98)+' '+panel(.26,1.04)+' Q'+panel(.10,1.12)+' '+panel(-.03,1.00)+'Z',
        '#829598','none',0,[0,0],0,1,true);
      const cuff=mix(elbow,wrist,.70);
      sleeve(cuff,wrist,2.72,2.38,'#485d62',C.edge,.85);

      const held=side>0?1-R.release:R.supportWeight;
      const yaw=a.handYaw;
      // The thumb lies on the inward edge. The palm opens across the rifle fore-end,
      // while the trigger hand stays compact and the running fist follows the forearm.
      const thumb=side<0?held:held*.32;
      widthScale=side;
      const hand='M-1.95 2.45 Q-2.65 1.65 -2.55 .25 Q'+N(-4.15-.9*thumb)+' -.35 '+N(-3.3-.9*thumb)+
        ' -2.05 Q-2.85 -2.95 -1.78 -2.45 Q-.8 '+N(-4.15-.6*held)+' 1.35 '+N(-3.66-.45*held)+
        ' Q3.02 -3.35 3.04 -1.60 L2.8 .86 Q2.55 2.52 1.30 2.73 Q-.6 3.02 -1.95 2.45Z';
      put(hand,C.glove,C.gloveEdge,1.12,wrist,yaw,1,true);
      put('M-1.17 -1.76 Q-.70 -2.79 .31 -2.93 Q1.16 -3.06 1.90 -2.39 Q2.29 -1.86 2.10 -.93 Q.33 -1.47 -1.30 -.80Z','#aa9e83','none',0,wrist,yaw);
      put('M-2.65 -.18 Q-2.20 -1.30 -1.47 -1.48','none','#505c57',.66,wrist,yaw);
      widthScale=1;
    }
    function spar(a,b,side,upper){
      // These vertices are stored in the link's rest coordinates, then
      // projected. Their width axis is orthogonal to the real 3-D bone.
      const d=b.map((v,i)=>v-a[i]),len=Math.hypot(...d),unit=d.map(v=>v/len);
      const widthAxis=[side*(1-unit[0]**2),-side*unit[0]*unit[1],-side*unit[0]*unit[2]];
      const m=Math.hypot(...widthAxis)||1,n=widthAxis.map(v=>v/m);
      const xy=(u,h)=>P([a[0]+u*d[0]+h*n[0],a[1]+u*d[1]+h*n[1]]);
      const w=upper?2.45:1.82;
      const outline='M'+xy(.045,-w*.76)+' Q'+xy(.10,-w)+' '+xy(.24,-w)+
        ' L'+xy(.90,-w*.60)+' Q'+xy(1.02,-w*.56)+' '+xy(1.01,0)+
        ' Q'+xy(1.02,w*.64)+' '+xy(.89,w*.73)+' L'+xy(.22,w*1.10)+
        ' Q'+xy(.02,w*1.16)+' '+xy(0,w*.60)+' Q'+xy(-.035,0)+' '+xy(.045,-w*.76)+'Z';
      put(outline,upper?C.shell:C.steel,C.steelEdge,upper?1.38:1.28,[0,0],0,1,true);
    }
    for(const l of R.legs){
      layerName='body';
      const {side,foot}=l,at=foot.slice(0,2);
      const fleshHip=add(l.hip,[-side*3.1,-.35]),knee=add(l.knee,[-side*3.2,.35]);
      sleeve(fleshHip,knee,4.35,3.8,C.clothDark,C.edge,1.6);
      sleeve(knee,at,3.65,3.0,'#506068','#34434a',1.45);
      const bootScale=1-foot[3]*(.07+.08*s.run);
      boot(at,foot[2],bootScale,s.gesture[side<0?'foldLeft':'foldRight'],foot[3],side);
      // The cuff wraps the calf under the outer rail. Both ends enter the
      // same casting, even when the shin points directly at the camera.
      layerName='frame';
      const cuff=mix(l.knee,l.end,.65);
      const strapEnd=mix(knee,at,.65);
      sleeve(add(strapEnd,[-side*2.7,.3]),cuff,1.95,1.85,'#88938a','#3e4c4e',1.03);
      spar(l.knee,l.end,side,false);spar(l.top,l.knee,side,true);
      const {base,pin,gland}=l.strut;
      // The casing is a solid part. Only the exposed polished rod length
      // varies as its pin moves with the shin. The brackets share its pins.
      line(mix(l.knee,l.top,14.75/20.8),base,2.1,'#455555');
      line(mix(l.knee,l.end,4.5/19.8),pin,2.0,'#455555');
      line(gland,pin,2.0,'#435353');line(gland,pin,1.05,'#d7e1d3');
      sleeve(base,gland,1.58,1.46,'#738784','#3a4b4c',.94);
      // A low-profile knee guard covers the outside bearing. The shoe clamp
      // shares the actual end joint rather than a second decorative socket.
      widthScale=side;
      put('M-2.46 -.95 Q-2.45 -2.44 -.55 -2.76 Q1.29 -3.1 2.56 -1.96 Q3.47 -.98 2.96 .66 Q2.43 2.39 .47 2.58 Q-1.11 2.63 -2.08 1.64 Q-2.63 .74 -2.46 -.95Z',
        '#a9a08c','#4d5150',1.08,l.knee,foot[2]);
      put('M-.98 -1.05 Q.35 -1.77 1.52 -1.37','none','#ded0ad',.78,l.knee,foot[2]);
      put('M-3.18 .25 Q-2.7 -1.94 -.9 -2.03 L.69 -1.93 Q1.55 -1.82 1.56 -.81 L1.5 .75 Q1.45 1.42 .65 1.66 L-1.12 2.04 Q-2.57 2 -3.22 1.38 Q-3.48 .99 -3.18 .25Z',
        '#87948e',C.steelEdge,1,l.end,foot[2]);
      widthScale=1;
    }
    layerName='body';
    put('M-10 -4 Q-5 -6 0 -5.5 Q6 -6 10 -3.5 L10 5.6 Q8.7 8.6 5.4 8.8 L-5.1 8.8 Q-9.2 8.4 -10 6Z','#4a5b60',C.edge,1.8,R.hip,R.pelvisYaw);
    put('M-12 -1.4 L-8.6 -3.2 Q0 -.5 8.7 -3.2 L12 -1.7 L10 4.7 Q0 8.0 -10.3 4.7Z','#727b70','#35474a',1.55,R.hip,R.pelvisYaw);
    widthScale=R.breadth;
    put('M-13.65 -6.5 Q-11 -10.3 -4 -10.7 L4.9 -10.5 Q10 -10.6 13.7 -6.2 L12.4 1.5 Q9.5 6.7 6.3 8.2 Q.8 9.5 -5.6 8.4 Q-10.4 6.6 -12.9 2.4Z',C.cloth,C.edge,2,R.chest,R.chestYaw);
    widthScale=1;
    // Flexible shoulder webbing ends at one lumbar drive, which belongs
    // to the pelvis. It can twist across the jersey during independent aim.
    layerName='frame';
    for(const [i,arm] of R.arms.entries()){
      const side=i*2-1;
      const a=add(arm.shoulder,rotate([-side*1.12,-.55],arm.plateYaw));
      const b=add(R.hip,rotate([side*7.45,3.65],R.pelvisYaw));
      sleeve(a,b,1.7,1.55,'#495657','#35464a',.9);
    }
    // One die-cast pelvic yoke spans the two upper bearings. The dark
    // opening exposes the harness between the two driven hip housings.
    put('M-11.75 -.9 Q-11.86 -2.82 -9.60 -3.18 Q-7.03 -3.60 -6.68 -.79 L-6.26 1.60 Q-5.78 4.52 -3.18 4.65 H3.18 Q5.78 4.52 6.26 1.60 L6.68 -.79 Q7.03 -3.60 9.60 -3.18 Q11.86 -2.82 11.75 -.9 L11.22 3.42 Q10.89 5.42 8.85 6.65 L6.28 8.22 Q4.50 9.31 2.95 9.31 H-2.95 Q-4.50 9.31 -6.28 8.22 L-8.85 6.65 Q-10.89 5.42 -11.22 3.42Z',
      '#a4aaa0','#38494b',1.55,R.hip,R.pelvisYaw);
    for(const side of [-1,1]){
      const origin=add(R.hip,rotate([side*9.15,1.1],R.pelvisYaw));
      widthScale=side;
      put('M-2.57 -2.62 Q-2.43 -4.62 -.35 -4.70 Q1.85 -4.96 2.77 -2.86 Q3.50 -1.02 3.08 1.30 Q2.81 3.70 .90 4.04 Q-1.70 4.36 -2.36 2.20 Q-3.13 -.02 -2.57 -2.62Z','#667b7a','#344549',1.32,origin,R.pelvisYaw);
      put('M.48 -2.86 Q1.72 -2.42 1.88 -.95','none','#ccbb94',1.02,origin,R.pelvisYaw);
      widthScale=1;
    }
    const pack=add(R.hip,rotate([0,5.7],R.pelvisYaw));
    put('M-5.2 -.70 Q-5.2 -3.55 -2.86 -3.73 H2.86 Q5.2 -3.55 5.2 -.70 V.86 Q5.08 3.56 2.75 3.60 H-2.75 Q-5.08 3.56 -5.2 .86Z','#566967','#344548',1.22,pack,R.pelvisYaw);
    put('M-3.35 -.8 H3.35 M-2.85 .85 H2.85','none','#95a599',.78,pack,R.pelvisYaw);
    const attachedHeal=s.healMount>.001,attachedBoost=s.thrust>.035;
    // The flask clips to the left belt bearing. The paired outlets sit on the
    // other side of the lumbar drive; the helmet and both arms pass over them.
    function mounted(origin,heading,scale){
      return (d,fill,edge,width,x,y,turn)=>put(d,fill,edge,width,
        add(origin,rotate([x*scale,y*scale],heading)),heading+turn,scale,true);
    }
    if(attachedHeal){
      const offset=rotate([-10.1,6.45],R.pelvisYaw);
      const socket=add(R.hip,offset),endYaw=R.pelvisYaw-.25;
      const progress=s.item==='heal'?s.healMount:1,ease=progress*progress*(3-2*progress);
      const at=mix(R.grip,socket,ease),heading=R.weaponAngle+ease*Math.atan2(Math.sin(endYaw-R.weaponAngle),Math.cos(endYaw-R.weaponAngle));
      SuitHardware.vial(mounted(at,heading,1-.11*ease),s.dose,s.healPulse,Math.sin(R.roll));
    }
    if(attachedBoost){
      const at=add(R.hip,rotate([4.3,8.35],R.pelvisYaw));
      SuitHardware.turbine(mounted(at,R.pelvisYaw,.99),s.thrust,s.move);
    }
    layerName='body';
    function equipment(){
      const {item,grip,weaponAngle:heading,travel:tucked}=R;
      if(item==='rifle'){
        for(const [d,fill,width] of riflePaths)put(d,fill,'#283d42',width,grip,heading,1,false,'rifle');
        if(heat)put('M-1.85 -24.05 H-.55 V-22.45 H-1.85Z M.55 -24.05 H1.85 V-22.45 H.55Z',activePorts,'none',0,grip,heading,1,false,'rifle');
      }else{
        const replenish=item==='turret'&&s.actionAge>=.155&&s.actionAge<.26?TrialEquipment.windowWeight(s.actionAge,.155,.26):1;
        if(replenish<.02)return;
        const inHand=(path,fill,edge,width,x,y,turn)=>{
          put(path,fill,edge,width,add(grip,rotate([x,y],heading)),heading+turn,replenish,false,item);
        };
        if(item==='heal'&&attachedHeal||item==='boost'&&attachedBoost){
          if(tucked<.75)SuitHardware.switchPad(inHand,item==='heal'?'#add28c':'#eeaf6a');
        }else CapacityArt.draw(item,s.action?.[3]||0,inHand,item==='heal'?s.dose:s.reserve);
      }
    }
    for(const [i,a] of R.arms.entries())clothedArm(a,i*2-1);
    // Both palms support the drawn weapon from below; the shoulder plates and helmet sit above it.
    if(weapon)equipment();
    for(const [i,a] of R.arms.entries()){
      const side=i*2-1;
      widthScale=side;
      put('M-3.2 -2.10 Q-3.25 -4.0 -.85 -4.44 Q2.55 -4.97 4.05 -2.78 Q5.18 -.88 4.08 2.10 Q2.63 4.68 .15 4.62 Q-2.36 4.65 -2.76 2.25Z','#697b78','#34474a',1.18,a.shoulder,R.chestYaw);
      put('M-3.18 -2.83 Q-3.14 -4.19 -2.00 -4.60 L.12 -5.27 Q1.86 -5.69 3.45 -4.08 C4.82 -2.85 5.22 -1.23 4.47 .05 Q3.87 1.19 2.29 2.14 L.68 2.99 Q-.70 3.64 -1.96 2.53 Q-3.04 1.53 -3.12 .14Z',C.shell,C.rim,1.30,a.shoulder,a.plateYaw);
      put('M3.55 -2.71 Q4.63 -.80 2.89 .54 L1.50 1.46','none','#9c9886',.72,a.shoulder,a.plateYaw);
      widthScale=1;
    }
    const headYaw=s.twist+R.chestYaw*.34-s.twist*.34;
    const crown='M-9.23 -.67 C-9.35 -6.45 -6.71 -9.57 -2.04 -10.12 C2.23 -10.72 6.79 -9.46 8.47 -6.10 C9.33 -4.42 9.52 -1.51 9.43 1.73 C9.28 6.88 6.21 9.18 .85 9.47 C-4.56 9.70 -8.56 7.67 -9.13 3.56 Q-9.36 1.56 -9.23 -.67Z';
    const neck=add(R.head,[-3.5*Math.sin(R.roll),.82]);
    widthScale=R.breadth;
    // The lower helmet rim stays with the neck. As the crown rolls
    // inward its far cheek becomes visible in the overhead projection.
    put(crown,'#536c73','#2d434b',1.45,neck,headYaw);
    put(crown,'#405d68','#293d45',1.85,R.head,headYaw);
    put('M-7.54 -1.01 C-7.12 -4.43 -5.08 -7.05 -2.17 -8.05 Q-.72 -8.57 .08 -8.10 Q.32 -7.76 -.79 -7.12 C-3.38 -5.90 -5.17 -3.54 -6.58 -.88 Q-7.50 .48 -7.54 -1.01Z','#223d49','none',0,R.head,headYaw);
    put('M-4.64 -.72 C-4.36 -2.53 -3.01 -4.56 -.94 -5.37 Q-.09 -5.66 .23 -5.20 Q.39 -4.76 -.30 -4.29 C-1.94 -3.16 -2.99 -1.67 -3.83 -.61 Q-4.65 .23 -4.64 -.72Z','#b2b4a1','none',0,R.head,headYaw);
    widthScale=1;
    return {grip:R.grip,muzzle,restMuzzle:R.muzzle,weaponAngle:R.weaponAngle,elbow:R.arms[0].elbow,hand:R.arms[0].wrist,shoulder:R.arms[0].shoulder};
  }
  // Construct moving contours once per displayed pose. The two cameras
  // reuse the same vector paths at their own resolution.
  function prepare(pose){
    const paths=[];
    const {muzzle,restMuzzle,weaponAngle}=draw(pose,p=>{
      let form=p.dynamic?null:shapeCache.get(p.d);
      if(!form){form=new Path2D(p.d);if(!p.dynamic)shapeCache.set(p.d,form);}
      paths.push({...p,form});
    });
    return {paths,muzzle,restMuzzle,weaponAngle,discharge:discharge[pose.item||'rifle']??discharge.parry};
  }
  function paintPaths(ctx,paths,frameOnly=false){
    ctx.lineCap=ctx.lineJoin='round';
    function paintPath(p){
      const transformed=p.x!==0||p.y!==0||p.rotation!==0||p.scale!==1||p.widthScale!==1;
      if(transformed){
        ctx.save();ctx.translate(p.x,p.y);ctx.rotate(p.rotation);ctx.scale(p.scale*p.widthScale,p.scale);
      }
      if(p.fill!=='none'){ctx.fillStyle=p.fill;ctx.fill(p.form);}
      if(p.width){ctx.lineWidth=p.width;ctx.strokeStyle=p.stroke;ctx.stroke(p.form);}
      if(transformed)ctx.restore();
    }
    if(!frameOnly){paths.forEach(paintPath);return;}
    ctx.save();ctx.globalAlpha=.13;
    for(const p of paths)if(p.layer==='body')paintPath(p);
    ctx.restore();
    for(const p of paths)if(p.layer==='frame')paintPath(p);
  }
  function paint(ctx,pose,frameOnly=false){paintPaths(ctx,prepare(pose).paths,frameOnly);}
  globalThis.TrialSoldier={riflePaths,draw,prepare,paintPaths,paint,landmarks:TrialRig.core};
})();
