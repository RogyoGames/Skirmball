


const PassMotion = (() => {
  // Forward bearings use a shoulder sweep in radians. Side and rear bearings
  // use wrist and guide offsets from the left shoulder in the runner's frame.
  const directions = {
    front:      {angle:0,   sweep:-.32, releaseFlex:.72, twist:.20},
    frontRight: {angle:45,  sweep:-.52, releaseFlex:.80, twist:.74},
    right:      {angle:90,  wrist:[10,-13], guide:[-10,-17], ball:[.55,-1],   twist:.86},
    backRight:  {angle:135, wrist:[1,15],   guide:[-20,-1],  ball:[-.35,1],   twist:-.82},
    back:       {angle:180, wrist:[-7,16],  guide:[-19,-2],  ball:[-.32,1],   twist:-.56},
    backLeft:   {angle:225, wrist:[-13,12], guide:[-15,-7],  ball:[-.95,.5],  twist:-.40},
    left:       {angle:270, wrist:[-18,-1], guide:[-9,-9],   ball:[-1,-.15],  twist:-.28},
    frontLeft:  {angle:315, sweep:-.72, releaseFlex:.74, twist:.04}
  };
  const opening=-.25;
  const wrap=a=>Math.atan2(Math.sin(a),Math.cos(a));
  const compass=Object.values(directions);
  function track(course,target){
    const eighth=Math.round(wrap(target-course)/(Math.PI/4));
    return {key:compass[(eighth+8)%8],course,target};
  }
  function relative(track,yaw){
    return {key:track.key,course:wrap(track.course-yaw),bearing:wrap(track.target-yaw)};
  }
  function state(time,withBall,direction){
    const {ramp,clamp}=Handling;
    const weight=(withBall?1:ramp(time,opening-.08,opening))*(1-ramp(time,.105,.28));
    const turn=ramp(time,opening,-.015)*(1-ramp(time,.035,.23));
    const state={pass:direction,time,weight,tucked:1-ramp(time,opening,0),
      twist:direction.key.twist*turn*weight,held:withBall&&time<=0,possessed:withBall&&time<=0};
    if(direction.key.sweep!==undefined){
      // The glove loosens just before the ball leaves the pectoral. Most
      // of the arm opening and the shoulder turn happen after separation.
      const apex=12/Handling.hz;
      state.fromChest=true;
      state.tucked=1-ramp(time,0,apex);
      state.open=ramp(time,-.04,apex)*(1-ramp(time,apex,.25));
      state.palmCup=weight*(1-ramp(time,-.035,.055));
      state.twist=direction.key.twist*weight*ramp(time,0,apex)*(1-ramp(time,apex,.25));
    }else{
      const progress=clamp((time-opening)/-opening);
      state.open=progress*progress*(2-progress);
    }
    return state;
  }
  // Recover the visible bend from the wrist and an outside elbow guide.
  // Both links can foreshorten in the overhead view, within their suit lengths.
  function solveElbow(shoulder,wrist,guide){
    const dx=wrist[0]-shoulder[0],dy=wrist[1]-shoulder[1],reach=Math.hypot(dx,dy);
    if(reach<.001)return guide;
    const x=dx/reach,y=dy/reach,gx=guide[0]-shoulder[0],gy=guide[1]-shoulder[1];
    const upper=10.3999,lower=9.9999;
    const along=Handling.clamp(gx*x+gy*y,Math.max(0,reach-lower),Math.min(upper,reach));
    const limit=Math.sqrt(Math.max(0,Math.min(upper**2-along**2,lower**2-(reach-along)**2)));
    const across=Handling.clamp(-gx*y+gy*x,-limit,limit);
    return [shoulder[0]+x*along-y*across,shoulder[1]+y*along+x*across];
  }
  // Rotate both links from the actual carry on this stride. The wrist follows
  // the turning forearm, so opening the glove never extends the hand separately.
  function openForwardArm(shoulder,carryElbow,carryHand,open,key){
    const upperX=carryElbow[0]-shoulder[0],upperY=carryElbow[1]-shoulder[1];
    const lowerX=carryHand[0]-carryElbow[0],lowerY=carryHand[1]-carryElbow[1];
    const carryFlex=Math.atan2(upperX*lowerY-upperY*lowerX,upperX*lowerX+upperY*lowerY);
    const turn=key.sweep*open;
    const elbow=Handling.offset(shoulder,[upperX,upperY],turn);
    const wrist=Handling.offset(elbow,[lowerX,lowerY],turn+(key.releaseFlex-carryFlex)*open);
    return {elbow,wrist};
  }
  function guideSideOrBackArm(s,shoulder,elbow,wrist){
    const {key,course,bearing}=s.pass,{offset,mix}=Handling;
    const recovery=Handling.ramp(s.time,.055,.23);
    const u=s.open*(1-recovery),v=1-u;
    const dir=[Math.sin(bearing),-Math.cos(bearing)];
    const end=offset(shoulder,key.wrist,course),guide=offset(shoulder,key.guide,course);
    const follow=1.5*Math.sin(Math.min(1,Math.max(0,s.time)/.06)*Math.PI*.5)*(1-recovery);
    const hand=end.map((n,i)=>v**3*wrist[i]+3*v*v*u*guide[i]+3*v*u*u*(n-6*dir[i])+u**3*n+follow*dir[i]+(s.pass.stroke?.[i]||0));
    const reach=Math.hypot(hand[0]-shoulder[0],hand[1]-shoulder[1]);
    if(reach>20.30){
      for(let i=0;i<2;i++)hand[i]=mix(shoulder[i],hand[i],20.30/reach);
    }
    const pole=offset(shoulder,[-9.4,key.wrist[1]*.42],course);
    return {wrist:hand,elbow:solveElbow(shoulder,hand,elbow.map((n,i)=>mix(n,pole[i],u)))};
  }
  function extend(s,shoulder,elbow,wrist,carryYaw,carryPalm){
    const {key,course,bearing}=s.pass;
    if(s.fromChest)return {...openForwardArm(shoulder,elbow,wrist,s.open,key),yaw:carryYaw,palm:carryPalm};
    const arm=guideSideOrBackArm(s,shoulder,elbow,wrist);
    const axis=bearing-Math.PI/2,travel=1-s.tucked;
    // An oval has two equivalent tips. Use the nearest one to avoid a spin.
    const rest=course-1.21,finish=rest+.5*wrap(2*(axis-rest));
    const yaw=carryYaw+wrap(finish-carryYaw)*travel;
    const local=Handling.rotate(-key.ball[0],-key.ball[1],course-finish);
    const palm=Math.atan2(5.22*local[1],8.75*local[0]);
    return {...arm,yaw,palm:carryPalm+wrap(palm-carryPalm)*travel};
  }
  const front={key:directions.front,course:0,bearing:0};
  return {track,relative,state,extend,front};
})();







const Handling = (() => {
  const hz=120,dt=1/hz;
  const clamp=(n,lo=0,hi=1)=>Math.max(lo,Math.min(hi,n));
  const mix=(a,b,t)=>a+(b-a)*t;
  function ease(t){t=clamp(t);return t*t*(3-2*t);}
  const ramp=(t,a,b)=>ease((t-a)/(b-a));
  function rotate(x,y,a){return [x*Math.cos(a)-y*Math.sin(a),x*Math.sin(a)+y*Math.cos(a)];}
  function offset(origin,v,a){const q=rotate(v[0],v[1],a);return [origin[0]+q[0],origin[1]+q[1]];}

  // Each key describes two projected bones, never an absolute target for a stretching wrist.
  // Local axes are outwards/forwards relative to the rotating chest. Both bone lengths
  // are bounded by the 10.4 and 10.0 units of the original suit drawing.
  // Channels: upper XY, lower XY, ball yaw, angle of the palm on the oval, torso twist.
  // The elbow supports the low end in front of the left pectoral. The leading
  // tip pitches up towards the camera while the chest supplies the plan rotation.
  const tuck=[-4.1,-7.05,4.2,-8.25,-1.21,-1.16,0];
  const shot=[
    [-.76,tuck],[-.36,[-6.3,1.4,1.6,-7.0,-1.03,-1.24,-.56]],
    [-.13,[-7.6,2.1,1.1,-7.35,-1.07,-1.50,-.62]],
    [-.058,[-7.5,-2.6,.5,-9.1,-1.31,-2.30,-.30]],
    [0,[-3.9,-8.1,1.6,-9.45,-1.55,-3.19,.54]],
    [.085,[-1.2,-8.75,6.2,-7.5,-1.71,-3.46,.75]],
    [.22,[-1.7,-7.4,6.0,-6.95,-1.58,-3.25,.49]],[.48,tuck]
  ];
  const isPass=kind=>kind==='pass'||kind==='deep'||kind==='clear';
  const isThrow=kind=>isPass(kind)||kind==='shot';
  const isGather=kind=>kind==='catch'||kind==='pickup';
  const joinFrames=12;
  const receive=[
    [-.10,tuck],[0,[-5.15,-6.65,2.5,-8.15,-1.26,-1.86,0]],
    [.065,[-5.45,-7.25,2.2,-8.65,-1.30,-1.93,0]],
    [.12,[-4.65,-7.0,3.55,-8.25,-1.25,-1.45,0]],[.19,tuck]
  ];
  function slope(a,b){return a*b<=0?0:2*a*b/(a+b);}
  function sample(keys,t){
    if(t<=keys[0][0])return keys[0][1];
    let j=1;while(j<keys.length&&t>keys[j][0])j++;
    if(j===keys.length)return keys.at(-1)[1];
    const [ta,a]=keys[j-1],[tb,b]=keys[j],span=tb-ta,u=(t-ta)/span,s=u*u;
    const prev=keys[j-2],next=keys[j+1];
    return a.map((v,k)=>{
      const d=(b[k]-v)/span;
      const left=prev?slope((v-prev[1][k])/(ta-prev[0]),d):0;
      const right=next?slope(d,(next[1][k]-b[k])/(next[0]-tb)):0;
      return (2*s*u-3*s+1)*v+(s*u-2*s+u)*span*left+(-2*s*u+3*s)*b[k]+(s*u-s)*span*right;
    });
  }
  function state(kind,t,withBall,power=1,direction=PassMotion.front){
    let weight=withBall?1:0,keys=tuck,held=withBall,possessed=withBall,tucked=1;
    if(isPass(kind))return {keys:tuck,...PassMotion.state(t,withBall,direction)};
    if(kind==='shot'){
      const board=shot,amplitude=.60+.40*power;
      const time=t<0?t/(.52+.48*power):t;
      const start=board[0][0],finish=board.at(-1)[0];
      weight=(withBall?1:ramp(time,start-.12,start))*(1-ramp(time,finish*.40,finish));
      keys=sample(board,time);
      if(amplitude!==1)keys=keys.map((v,i)=>mix(tuck[i],v,amplitude));
      tucked=1-ramp(time,start,0);
      possessed=held=withBall&&t<=0;
    }else if(isGather(kind)){
      weight=ramp(t,-.12,0)*(withBall?1:1-ramp(t,.12,.25));
      keys=sample(receive,t);
      tucked=ramp(t,.045,.19);
      possessed=withBall&&t>=0;
      held=withBall&&t>=joinFrames/hz;
    }
    return {weight,keys,held,possessed,tucked,twist:keys[6]*weight};
  }
  function apply(r,p){
    const sport=p.sport;if(!sport||sport.weight<=0)return;
    const [ux,uy,fx,fy,yaw,carryPalm]=sport.keys;
    const a=r.arms[0],w=sport.weight;
    // Load changes with the actual supporting boot. Rotate the tucked links a
    // few degrees, without changing their length or adding a second gait clock.
    const load=(p.gesture.loadLeft-p.gesture.loadRight)*sport.tucked*p.move;
    const cradle=r.chestYaw+load*(.035+.045*p.run);
    let elbow=offset(a.shoulder,[ux,uy],cradle);
    const carryWrist=offset(elbow,[fx,fy],cradle-load*.033);
    let wrist=carryWrist;
    let ballYaw=cradle+yaw,palm=carryPalm;
    if(sport.pass&&sport.open>0){
      const pose=PassMotion.extend(sport,a.shoulder,elbow,wrist,ballYaw,palm);
      elbow=pose.elbow;wrist=pose.wrist;ballYaw=pose.yaw;palm=pose.palm;
    }
    a.elbow=a.elbow.map((n,i)=>mix(n,elbow[i],w));a.wrist=a.wrist.map((n,i)=>mix(n,wrist[i],w));
    r.supportWeight*=1-w;
    // The point under the padded front of the glove lies on the shell. Let the
    // contact roll from the nose towards the trailing end as the palm unfolds.
    const lift=sport.tucked,contactLength=8.75*mix(1,7.05/9.55,lift);
    const normal=ballYaw+Math.atan2(Math.sin(palm)/5.22,Math.cos(palm)/contactLength);
    // At a chest release the shell keeps its original brace against the
    // moving torso even while the glove starts to clear the flight path.
    const brace=sport.fromChest?carryWrist:a.wrist;
    const fingertips=offset(brace,[.1,-1.25],r.chestYaw);
    const cuppedPalm=offset(brace,[-1.40,0],normal);
    const touch=fingertips.map((v,i)=>mix(v,cuppedPalm[i],sport.fromChest?1:sport.tucked));
    const centre=offset(touch,[-contactLength*Math.cos(palm),-5.22*Math.sin(palm)],ballYaw);
    r.ball={x:centre[0],y:centre[1],yaw:ballYaw,touch,lift,normal};
  }
  const flatRim=' C4.416 5.226 2.204 5.85 -0.05 5.85 C-5.05 5.85 -9.55 2.9 -9.55 0 C-9.55 -0.812 -9.155 -1.645 -8.474 -2.419Z';
  const flatCut='M-8.474 -2.419 C-2.7 -5.08 4.12 -1.62 6.147 4.269';
  const shell=[
    'M-9.55 0 C-9.55 -2.8 -4.85 -5.85 .05 -5.85 C4.95 -5.85 9.55 -2.7 9.55 0 C9.55 2.9 4.85 5.85 -.05 5.85 C-5.05 5.85 -9.55 2.9 -9.55 0Z',
    'M-8.65 .75 C-5.6 3.65 -1.8 4.15 1.4 3.76 C4.78 3.35 7.2 1.96 8.6 .57 C6.85 3.8 3.5 5.3 -.2 5.24 C-4.6 5.2 -7.45 3.1 -8.65 .75Z',
    'M-1.56 -4.23 C.16 -2.76 1.64 -.85 2.13 1.08 Q2.59 2.81 2.39 4.14',
    'M-8.474 -2.419 C-4.1 -2.55 -.95 2.65 6.147 4.269'+flatRim,
    flatCut+flatRim,'M-7.071 -2.942 C-1.84 -4.453 3.845 -1.391 5.924 3.677'
  ];
  // Same shell tilted towards the overhead camera. The nearer cap grows rounder
  // and the luminous seam curves away over the far half of the visible surface.
  const raisedRim=' C3.415 5.135 1.767 5.85 -0.05 5.85 C-3.85 5.85 -7.05 3.15 -7.05 0 C-7.05 -0.928 -6.762 -1.81 -6.262 -2.594Z';
  const raisedCut='M-6.262 -2.594 C-2.22 -4.85 3.06 -1.46 4.664 4.122';
  const raised=[
    'M-7.05 0 C-7.05 -3.2 -3.62 -5.85 .05 -5.85 C3.88 -5.85 7.05 -2.31 7.05 0 C7.05 2.47 3.90 5.85 -.05 5.85 C-3.85 5.85 -7.05 3.15 -7.05 0Z',
    'M-6.38 .75 C-4.76 3.19 -2.04 4.06 .74 3.97 C3.36 3.87 5.37 2.56 6.42 1.08 C5.94 3.83 3.25 5.25 -.20 5.24 C-3.56 5.17 -5.67 3.07 -6.38 .75Z',
    'M-.27 -4.32 C-2.39 -2.90 -2.71 -.44 -2.10 1.45 Q-1.48 3.35 .45 4.29',
    'M-6.262 -2.594 C-3.15 -2.85 -1.15 2.38 4.664 4.122'+raisedRim,
    raisedCut+raisedRim,'M-5.271 -3.029 C-1.542 -4.247 2.85 -1.25 4.488 3.56'
  ];
  // Matching Bézier handles keep the contour, shading and seam continuous
  // between the fully tilted carry and the flat profile at the fingertips.
  const coordinate=/-?(?:\d*\.)?\d+/g;
  const outlines=shell.map((flat,i)=>({
    chunks:flat.split(coordinate),flat:flat.match(coordinate).map(Number),
    tilted:raised[i].match(coordinate).map(Number)
  }));
  function projectedShell(lift){
    if(lift===0)return shell;
    if(lift===1)return raised;
    return outlines.map(key=>{
      let path=key.chunks[0];
      for(let k=0;k<key.flat.length;k++)path+=mix(key.flat[k],key.tilted[k],lift).toFixed(3)+key.chunks[k+1];
      return path;
    });
  }
  // The cut sweeps from rim to rim. Its outside curves are segments of the
  // body outline at both inclinations so the two inks meet under the same rim.
  function paintShell([body,shade,stripe,panel,curvedPanel,seam],finish,lift,yaw,paint){
    paint(body,'#edb951','none',0);
    const design=BallFinishes.find(candidate=>candidate.id===finish);
    if(design){
      paint(curvedPanel,design.panel,'none',0);
      if(design.width)paint(seam,'none','#827d70',design.width);
      paint(lowerShellShade(outlines[0],lift,yaw),'#463c3345','none',0,true);
      paint(body,'none','#000000',.98);
      return;
    }
    if(finish==='white'||finish==='duo'){
      const whitePanel=finish==='white';
      paint(panel,whitePanel?'#faf8f1':'#24474c','none',0);
      paint(shade,'#182c3422','none',0);
      paint(body,'none',whitePanel?'#000000':'#243537',.98);
      return;
    }
    paint(shade,'#ce9243','none',0);
    paint(stripe,'none','#fff0b7',1.24);
    paint(body,'none','#524737',.98);
  }
  function drawHeld(p,r,put){
    if(!p.sport?.held&&!p.bodyLayerBall)return;
    const ball=p.bodyLayerBall||r.ball,at=[ball.x,ball.y],changing=ball.lift>0&&ball.lift<1;
    if(BallModels.selected.layers){
      for(const {d,fill,edge,width} of BallModels.projected(BallModels.selected,ball.lift)){
        put(d,fill,edge,width,at,ball.yaw,1,false,'ball');
      }
      return;
    }
    paintShell(projectedShell(ball.lift),BallModels.selected.finish,ball.lift,(p.bodyYaw??0)+ball.yaw,(path,fill,edge,width,moving)=>{
      put(path,fill,edge,width,at,ball.yaw,1,changing||moving,'ball');
    });
  }
  let paths;
  function drawBall(c,x,y,angle,lift=0,model=BallModels.selected){
    if(model.layers){BallModels.draw(c,model,x,y,angle,lift);return;}
    paths??=shell.map(d=>new Path2D(d));
    const forms=lift===0?paths:projectedShell(lift).map(d=>new Path2D(d));
    c.save();c.translate(x,y);c.rotate(angle);
    c.lineCap=c.lineJoin='round';
    paintShell(forms,model.finish,lift,angle,(path,fill,edge,width,moving)=>{
      if(moving)path=new Path2D(path);
      if(fill!=='none'){c.fillStyle=fill;c.fill(path);}
      if(width){c.strokeStyle=edge;c.lineWidth=width;c.stroke(path);}
    });c.restore();
  }
  return {hz,dt,clamp,mix,ease,ramp,rotate,offset,isPass,isThrow,isGather,joinFrames,state,apply,drawHeld,drawBall};
})();



/* Authored overhead poses. Each row is a drawing key, in contact time.
   The sole stays on the court; articulation above it can change at any time. */
const TrialLocomotion = (() => {
  const clamp = (x, a = 0, b = 1) => Math.min(b, Math.max(a, x));
  const mix = (a, b, t) => a + (b - a) * t;
  const wrap = a => Math.atan2(Math.sin(a), Math.cos(a));

  // Shape-preserving Hermite curves keep the compression and release distinct.
  // A local extremum has a horizontal tangent; adjoining keys share a tangent.
  function drawingTrack(rows) {
    const slopes = rows.map((row, i) => row.map((v, j) => {
      if (!j || !i || i === rows.length - 1) return 0;
      const prev = rows[i - 1], next = rows[i + 1];
      const a = (v - prev[j]) / (row[0] - prev[0]);
      const b = (next[j] - v) / (next[0] - row[0]);
      return a * b > 0 ? 2 * a * b / (a + b) : 0;
    }));
    const segments = rows.slice(0, -1).map((start, i) => {
      const end = rows[i + 1];
      return {
        start, endTime: end[0], width: end[0] - start[0],
        delta: end.map((value, j) => value - start[j]),
        slopeIn: slopes[i], slopeOut: slopes[i + 1]
      };
    });
    return function sample(phase, result) {
      let i = 0;
      while (i < segments.length - 1 && phase > segments[i].endTime) i++;
      const segment = segments[i];
      const t = clamp((phase - segment.start[0]) / segment.width), v = 1 - t;
      const ease = t * t * (3 - 2 * t), tangentScale = segment.width * t * v;
      const {start, delta, slopeIn, slopeOut} = segment;
      for (let j = 1; j < start.length; j++) {
        result[j - 1] = start[j] + delta[j] * ease
          + tangentScale * (v * slopeIn[j] - t * slopeOut[j]);
      }
      return result;
    };
  }

  // Contact, compression, single support, toe-off, fold, passing foot, reach.
  // Upper arm pitch in degrees (+ forward), elbow flexion, knee drive,
  // support compression, rear-edge boot fold, forward reach of the pelvis.
  // The arm travels opposite the leg on the same side.
  const walk = drawingTrack([
    [0, -26, 34, .12, .16, 0, .66], [.10, -24, 33, .24, .63, 0, .82],
    [.24, -10, 29, .15, .31, 0, .39], [.40, 13, 30, .08, .10, .03, -.34],
    [.57, 25, 39, .03, .04, .30, -.83], [.68, 23, 45, .34, 0, .65, -.59],
    [.79, 10, 42, .65, 0, .48, .05], [.91, -15, 36, .34, 0, .10, .56],
    [1, -26, 34, .12, .16, 0, .66]
  ]);
  const run = drawingTrack([
    [0, -34, 62, .28, .27, .04, .82], [.09, -29, 65, .43, .99, 0, 1],
    [.20, -8, 63, .28, .71, .04, .50], [.31, 18, 68, .10, .19, .20, -.35],
    [.43, 40, 76, .05, .02, .61, -.98], [.53, 42, 84, .39, 0, .98, -.87],
    [.64, 26, 82, .93, 0, .84, -.32], [.75, 4, 76, 1, 0, .46, .38],
    [.88, -24, 65, .62, .02, .13, .80], [1, -34, 62, .28, .27, .04, .82]
  ]);

  // Straight running: catch below the hip, push through the toe, then
  // fold the heel under the leg. The free elbow drives back as the knee
  // reaches forward, and opens on the return past the ribs.
  const forwardRun = drawingTrack([
    [0,-41,53,.28,.26,.03,.77], [.09,-36,56,.48,.96,0,.91],
    [.21,-10,52,.28,.65,.06,.47], [.33,21,59,.08,.14,.27,-.45],
    [.43,38,70,.06,0,.72,-.93], [.55,35,73,.53,0,1,-.82],
    [.65,21,68,.93,0,.83,-.25], [.76,-3,61,.96,0,.44,.41],
    [.88,-32,54,.59,.02,.12,.76], [1,-41,53,.28,.26,.03,.77]
  ]);

  // Vertical drawings along the free step. The walking toe brushes
  // past the support. Running folds early and unfolds on the approach.
  const walkFlight = drawingTrack([
    [0,0],[.12,.12],[.29,.49],[.50,.76],[.68,.59],[.85,.18],[1,0]
  ]);
  const runFlight = drawingTrack([
    [0,0],[.10,.13],[.23,.52],[.39,.95],[.51,1],[.66,.71],[.82,.26],[1,0]
  ]);

  // Inside lean, lateral shift of the belt, counterbalance of the outside
  // elbow, extra flexion at the outside knee, lead of the inside shoulder.
  const bend = drawingTrack([
    [0,0,0,0,0,0],[.22,.11,.14,.95,.08,.28],[.52,.245,.43,2.4,.20,.88],
    [.78,.32,.78,3.8,.33,1.52],[1,.37,1.0,4.4,.42,1.95]
  ]);
  // Gather / load / redirect / push / receive / release. All values return
  // to neutral, so entering from either support or cancelling a cut is legal.
  // [time, drop, weight over support, torso lean, elbow opening, knee load, twist]
  const cut = drawingTrack([
    [0,0,0,0,0,0,0],[.10,.37,.31,.05,.22,.35,.08],
    [.25,1,.96,.28,.96,.94,.65],[.40,.89,1,.70,1,1,1],
    [.54,.37,.36,1,.71,.56,.58],[.70,-.16,-.18,.72,.28,.14,.21],
    [.86,-.04,-.11,.25,.07,.02,.04],[1,0,0,0,0,0,0]
  ]);
  const legFields = ['arm','elbow','drive','load','fold','reach'];
  const legNames = ['Left','Right'].map(side => legFields.map(field => field + side));
  const restingCut = cut(1, []);
  const bodyFields = ['roll','belt','balanceArm','outsideKnee','shoulder','drop','shift','cutLean','openLeft','openRight','plantLeft','plantRight','twist'];
  const fields = [...bodyFields, ...legNames[0], ...legNames[1]];
  const neutral = () => Object.fromEntries(fields.map(key => [key,0]));
  const degrees = Math.PI / 180;

  class PosePlayer {
    constructor() {
      this.pose = neutral(); this.velocity = neutral(); this.target = neutral();
      this.walkKey = []; this.runKey = []; this.forwardKey = []; this.bendKey = []; this.cutKey = [];
      this.intent = null; this.cut = null;
      this.legTime = [null,null];
      this.legRate = [0,0];
    }
    readStick(body, heading, moving, dt) {
      if (!moving || body.aiming) { this.intent = null; this.cut = null; return; }
      if (this.intent === null) this.intent = heading;
      const change = wrap(heading - this.intent);
      // A quick sweep triggers the same entry as a flick. Continuous bends
      // settle into the curvature track. A counter-command can interrupt now.
      const continuingArc=body.curveStride>.6 && body.lastTravel!==null &&
        Math.abs(wrap(heading-body.lastTravel))<.45 && Math.sign(change)===Math.sign(body.pathTurn);
      if (Math.abs(change) > .89 && body.speed > 27 && !continuingArc) {
        const direction = Math.abs(change) > 3.04 ? body.turnSign : Math.sign(change);
        const outer = direction > 0 ? 0 : 1, other = 1 - outer;
        const feet = body.feet.feet;
        const support = !feet[outer].air ? outer : !feet[other].air ? other :
          (feet[0].air.age/feet[0].air.duration > feet[1].air.age/feet[1].air.duration ? 0 : 1);
        this.cut = {direction, support, age:0, goal:heading,
          duration:mix(.51,.39,body.run), strength:clamp(.65 + (Math.abs(change)-.89)*.32)};
        this.intent = heading;
      } else {
        this.intent += change * (-Math.expm1(-dt/.094));
        if (this.cut && Math.abs(wrap(heading-this.cut.goal)) > .72) this.cut = null;
      }
    }
    prepareSupport(body) {
      const e=this.cut;
      if (!e || e.age>e.duration*.52) return;
      const feet=body.feet.feet, outside=e.direction>0?0:1, shoe=feet[outside];
      if (!shoe.air) e.support=outside;
      else if (feet[e.support].air && !feet[1-e.support].air) e.support=1-e.support;
      // Gather the reaching shoe once, sufficiently late in its descent.
      // An interrupted gather inherits the position and tangent of that foot.
      if (!e.gathered && !body.pivot && shoe.air && !shoe.air.closing && !shoe.air.bracing) {
        const a=shoe.air;
        if (a.age/a.duration>.57 && a.duration-a.age>.074) {
          body.feet.finishLanding(body,outside);
          e.gathered=true;
        }
      }
    }
    advance(body, period, dt) {
      const t = this.target, moving = clamp(body.speed/42);
      const gait = body.run, contactEnd = mix(.57,.43,gait);
      const event = this.cut, amplitude = event ? event.strength : 0;
      const turn = event ? event.direction : 0;
      if (event && body.feet.feet[event.support].air && !body.feet.feet[1-event.support].air)
        event.support=1-event.support;
      const supportingFoot=event ? body.feet.feet[event.support] : null;
      const loaded=supportingFoot && !supportingFoot.air ? clamp(supportingFoot.contact/.042) : 0;
      const planted=event ? (event.support*2-1)*loaded : 0;
      bend(Math.abs(body.bank),this.bendKey);
      const cutPose = event ? cut(event.age/event.duration, this.cutKey) : restingCut;
      const [lean,belt,arm,knee,shoulder] = this.bendKey;
      const [drop,shift,redirect,open,load,twist] = cutPose;
      const sign = Math.sign(body.bank), banking = mix(.48,1,gait);
      t.roll = sign*lean*banking;
      t.belt = sign*belt*banking;
      t.balanceArm = sign*arm*banking; t.outsideKnee=sign*knee*banking;
      t.shoulder = sign*shoulder*banking;
      t.drop=drop*amplitude; t.shift=shift*planted*amplitude;
      t.cutLean=turn*redirect*amplitude; t.twist=turn*twist*amplitude;
      for (let i = 0; i < body.feet.feet.length; i++) {
        const foot = body.feet.feet[i], names = legNames[i];
        const side = i ? 'Right' : 'Left', outside = (i*2-1) === -turn;
        const air = foot.air;
        // A shortened catch keeps its incoming drawing phase. The foot
        // advances from that pose to contact instead of starting another swing.
        const flight = air ? mix(air.poseStart || 0,1,clamp(air.age/air.duration)) : 0;
        const phase = air ? mix(contactEnd,1,flight) :
          contactEnd*clamp(foot.contact/(period*(2-mix(.89,1.23,gait))));
        // An early catch can cut across several authored keys. Advance
        // the limb clock through them from its current drawing; changing
        // support must never rewind a wrist or skip a passing knee.
        if (this.legTime[i]===null || moving<.035) {
          this.legTime[i]=phase; this.legRate[i]=0;
        } else {
          const clock=this.legTime[i], error=phase-clock-Math.round(phase-clock);
          const base=1/(2*period);
          const wanted=clamp(base+error*10,0,base*1.72);
          this.legRate[i]=mix(this.legRate[i],wanted,-Math.expm1(-dt/.041));
          this.legTime[i]=(clock+dt*this.legRate[i])%1;
        }
        walk(this.legTime[i],this.walkKey); run(this.legTime[i],this.runKey);
        forwardRun(this.legTime[i],this.forwardKey);
        for (let j=0;j<names.length;j++) {
          const running=mix(this.runKey[j],this.forwardKey[j],body.forwardRun);
          t[names[j]]=moving*mix(this.walkKey[j],running,gait);
        }
        t['open'+side]=open*(outside?1:.30)*amplitude;
        t['plant'+side]=load*(event && i===event.support ? loaded : 0)*amplitude;
      }
      // Exact critically damped response carries both position and velocity
      // when keys, support legs or gestures change between simulation samples.
      const rate = 52, keep = Math.exp(-rate*dt);
      for (const name of fields) {
        const offset=this.pose[name]-t[name], velocity=this.velocity[name];
        const tail=velocity+rate*offset;
        this.pose[name]=t[name]+(offset+tail*dt)*keep;
        this.velocity[name]=(velocity-rate*tail*dt)*keep;
      }
      if (event) { event.age+=dt; if(event.age>=event.duration)this.cut=null; }
    }
  }
  function flight(t,gait,walkSample,runSample) {
    walkFlight(t,walkSample); runFlight(t,runSample);
    const height=mix(walkSample[0],runSample[0],gait);
    // Integrate an eased speed through the passing pose. This gives
    // both contacts zero speed and acceleration, with one continuous
    // carrying motion between them.
    const ramp=mix(.34,.30,gait), cruise=1/(1-ramp);
    const edge=Math.min(t,1-t);
    if(edge<ramp){
      const u=edge/ramp;
      const area=ramp*cruise*u*u*u*(1-.5*u);
      walkSample[0]=t<.5?area:1-area;
    }else walkSample[0]=cruise*(t-.5*ramp);
    walkSample[1]=height;
    return walkSample;
  }
  return  {PosePlayer,fields,flight,degrees};
})();


/* Grip displacement is measured in Challenger drawing units. The last channel
   drives the moving part on the item. Durations are independent of locomotion. */
const CapacityPoses = (() => {
  const profiles = {
    rifle: { label:'Fusil automatique', short:'Auto', color:'#eeb875', help:'Maintiens le tir pour suivre une cible en rafale, même en dash.', stowTime:.43, drawTime:.35, via:[20,7.6], dockAngle:1.36, support:[-3.1,-8.7], muzzle:[0,-24.8], lockMetres:12, cooldown:.121, grip:[8.1,-8.8] },
    sniper: { label:'Sniper à rails', short:'Sniper', color:'#e7eee2', help:'Un appui tire immédiatement. Anticipe la traversée du Rapide. Accroche jusqu’à 23 m dans le cadre commun.', stowTime:.48, drawTime:.36, via:[21,5], dockAngle:1.17, support:[-2.6,-14], muzzle:[0,-38], lockMetres:23, cooldown:.78, grip:[7.6,-8.5] },
    grenade: { label:'Lance-grenades à impulsion', short:'Impulsion', color:'#ff9678', help:'Sous L2, déplace le point de chute au stick droit. Tire par-dessus un couvert pour repousser un groupe.', stowTime:.46, drawTime:.36, via:[21,9], dockAngle:1.62, support:[-5,-6.8], muzzle:[0,-19.4], lockMetres:0, cooldown:.85, grip:[8.7,-9] },
    turret: { label:'Tourelle déployable', short:'Tourelle', color:'#73e5b3', help:'Choisis un sol libre sous L2 et lance le disque. Ta tourelle précédente assure le relais jusqu’à l’atterrissage.', stowTime:.32, drawTime:.24, via:[18,1], dockAngle:2.9, support:null, muzzle:[0,-3], lockMetres:0, cooldown:1.35, grip:[13,-9] },
    parry: { label:'Renvoyeur frontal', short:'Renvoi', color:'#c7a2ff', help:'L2 allume ou coupe l’arc frontal. Reprends ton arme pour diriger les renvois. Réserve de 40 points, 12 s de fonctionnement.', stowTime:.33, drawTime:.25, via:[16,4], dockAngle:2.65, support:null, muzzle:[0,-9], lockMetres:12, cooldown:1.8, grip:[10,-13] }
  };
  Object.assign(profiles,{
    pistol:{label:'Pistolet à plasma',short:'Pistolet',color:'#87d7f0',help:'R2 en semi-auto. Une boule ronde, un coup de poignet et une nouvelle occasion de te replacer.',stowTime:.30,drawTime:.23,via:[18,4],dockAngle:2.8,support:null,muzzle:[0,-15],grip:[11,-11],lockMetres:9,cooldown:.28},
    drone:{label:'Mini-robot ailier',short:'Ailier',color:'#ffca69',help:'L2 choisit Défensif, Offensif ou Rappel. R2 confirme. En offensif, déplace la zone au stick droit. Le dernier ordre continue avec ton arme en main.',stowTime:.34,drawTime:.22,via:[17,2],dockAngle:2.8,support:null,muzzle:[0,-5],grip:[12,-10],lockMetres:0,cooldown:.18},
    shield:{label:'Bouclier à plaques',short:'Bouclier',color:'#80bbff',help:'L2 allume ou coupe les plaques. Protection tout autour, 60 points et 14 s disponibles. Couper conserve les réserves. Recharge après épuisement.',stowTime:.37,drawTime:.29,via:[18,6],dockAngle:2.5,support:null,muzzle:[0,-6],grip:[10,-12],lockMetres:0,cooldown:8},
    heal:{label:'Kit de soin continu',short:'Soin',color:'#a7e887',help:'L2 ouvre ou ferme la fiole fixée au harnais. Elle rend 3 PV par seconde, même sous le feu. La réserve de 60 PV se conserve à l’arrêt.',stowTime:.34,drawTime:.26,via:[17,5],dockAngle:2.3,support:null,muzzle:[0,-7],grip:[11,-9],lockMetres:0,cooldown:1},
    boost:{label:'Booster de vitesse',short:'Booster',color:'#ffad56',help:'L2 déclenche 5 s de survitesse. Change de capacité et continue ta course. Recharge de 10 s après la poussée.',stowTime:.33,drawTime:.26,via:[18,4],dockAngle:2.55,support:null,muzzle:[0,-8],grip:[10,-10],lockMetres:0,cooldown:10}
  });
  // Each board has its own beat, silhouette and mechanical response.
  const boards = {
    rifle:{ labels:['Épauler','Percussion','Rappel','Reprise'], keys:[[0,0,0,0,0],[.022,0,2.4,.013,1],[.060,0,1.2,0,.4],[.121,0,0,0,0]] },
    sniper:{ labels:['Aligner','Recul sur rail','Amortir','Réaligner'], keys:[[0,0,0,0,0],[.048,1.2,7,.065,1],[.20,1,4.2,.045,.85],[.45,-.5,-.4,-.014,.18],[.78,0,0,0,0]] },
    grenade:{ labels:['Caler','Éjection','Indexer le barillet','Ressaisir'], keys:[[0,0,0,0,0],[.075,2.3,4,.23,.12],[.23,1.5,2,.29,.45],[.46,-1.2,-1,-.07,1],[.76,0,0,0,0]] },
    turret:{ labels:['Armer le bras','Lâcher le disque','Accompagner','Saisir le suivant'], keys:[[0,2,2,.32,0],[.095,5,4,.77,.24],[.18,-4,-7,-.60,1],[.29,-3,-5,-.43,.68],[.52,0,0,0,0]] },
    parry:{ labels:['Présenter','Ouvrir les ailettes','Encaisser','Rabattre'], keys:[[0,0,0,0,0],[.12,-4,-3,-.25,.64],[.24,-6,-5,-.36,1],[.42,-6,-5,-.36,1]] }
  };
  Object.assign(boards,{
    pistol:{labels:['Pointer','Fouetter','Absorber','Reprendre'],keys:[[0,0,0,0,0],[.04,2,4.6,.27,1],[.13,1,1.3,-.08,.32],[.27,0,0,0,0]]},
    drone:{labels:['Présenter','Désigner','Transmettre','Relâcher'],keys:[[0,1,0,.09,0],[.10,-3,-5,-.36,.55],[.23,-4,-7,-.45,1],[.45,0,0,0,0]]},
    shield:{labels:['Saisir','Armer','Emboîter','Relâcher'],keys:[[0,0,0,0,0],[.12,-4,-1,-.28,.25],[.28,-2,-4,-.17,1],[.49,0,0,0,.25]]},
    heal:{labels:['Présenter','Amorcer','Pomper','Relâcher'],keys:[[0,0,0,0,0],[.14,-3,3,-.25,.25],[.29,-4,1,-.31,1],[.47,0,0,0,0]]},
    boost:{labels:['Saisir','Enclencher','Pousser','Libérer'],keys:[[0,0,0,0,0],[.05,2,2,.19,.3],[.13,-2,-4,-.35,1],[.33,0,0,0,0]]}
  });
  function sample(id,age){
    const keys=boards[id].keys;
    if(!Number.isFinite(age))return [0,0,0,0];
    const end=keys.findIndex(k=>k[0]>=age);
    if(end<0)return keys.at(-1).slice(1);
    if(end===0)return keys[0].slice(1);
    const a=keys[end-1],b=keys[end],u=(age-a[0])/(b[0]-a[0]),t=u*u*(3-2*u);
    return a.slice(1).map((v,i)=>v+(b[i+1]-v)*t);
  }
  return {profiles,boards,sample};
})();



/* Equipment has its own carry arc and two grip sockets, expressed in the
   soldier's overhead drawing coordinates. The feet keep their own clock. */
const TrialEquipment = (() => {
  const smooth = value => {
    const t = Math.min(1, Math.max(0, value));
    return t * t * (3 - 2 * t);
  };
  const windowWeight = (phase, start, end) => smooth((phase - start) / (end - start));
  const mix = (a, b, t) => a.map((v, i) => v + (b[i] - v) * t);
  function offset(origin, local, angle) {
    const c = Math.cos(angle), s = Math.sin(angle);
    return [origin[0] + local[0] * c - local[1] * s, origin[1] + local[0] * s + local[1] * c];
  }

  const backSocket = [-.8, 8.0];
  const handoverSeconds = 4 / 60;
  const profiles = CapacityPoses.profiles;
  // The retainer crosses the receiver at the same place on the suit.
  // A longer barrel moves the handgrip back along the rifle rail.
  function rifleMount(gripShift) {
    const {dockAngle, via} = profiles.rifle;
    return {socket: offset(backSocket, [0, gripShift], dockAngle), via, angle: dockAngle};
  }
  const backMounts = {
    rifle: rifleMount(0), grenade: rifleMount(-1), sniper: rifleMount(6),
    pistol: {socket: [6.8, 7.8], via: [19, 15], angle: -1.98}
  };
  const triggerItems = new Set(['rifle', 'pistol', 'sniper', 'grenade']);
  // Forward reach in drawing units. The short pistol clears the shoulder;
  // the rifle stays close enough to seat its stock against the suit.
  const drawnReach = {rifle: 2, pistol: 3.8};

  class Carry {
    constructor(item = 'rifle') {
      this.item = item;
      this.handPhase = Number(Boolean(profiles[item].support));
      this.sprinting = false;
      this.phase = 0;
      this.velocity = 0;
    }
    get twoHanded() { return smooth(this.handPhase); }
    update(strength, dt) {
      if (strength >= .94) this.sprinting = true;
      if (strength <= .84) this.sprinting = false;
      const profile = profiles[this.item];
      // Selecting a capacity changes the payload immediately. Only the hands take time to settle.
      const step = dt / handoverSeconds;
      this.handPhase = profile.support ? Math.min(1,this.handPhase+step) : Math.max(0,this.handPhase-step);
      const goal = this.sprinting ? 1 : 0;
      if (this.phase === goal) { this.velocity = 0; return; }
      // A reversal preserves the grip's position and brakes its current
      // velocity before moving back along the same authored gesture.
      const speed = goal ? 1 / profile.stowTime : -1 / profile.drawTime;
      this.velocity += (speed - this.velocity) * (1 - Math.exp(-dt / .028));
      this.phase = Math.min(1, Math.max(0, this.phase + this.velocity * dt));
    }
    get available() { return !this.sprinting && this.phase <= .015; }
  }

  function elbowTo(arm, wrist, side, chestYaw) {
    const dx = wrist[0] - arm.shoulder[0], dy = wrist[1] - arm.shoulder[1];
    const distance = Math.hypot(dx, dy) || 1;
    // The projected elbow stays outside the rib cage; its vertical bend
    // absorbs the shortening when the hand passes beside the shoulder.
    const bend = Math.sqrt(Math.max(0, 10.4 ** 2 - (distance * .5) ** 2));
    const middle = [arm.shoulder[0] + dx * .5, arm.shoulder[1] + dy * .5];
    return offset(middle, [side * bend * .78, bend * .50], chestYaw);
  }

  // Place the elbow beside the shoulder-to-grip line in the overhead drawing.
  // When recoil shortens the reach, the elbow drops in depth: its projection
  // narrows too, so the gun never folds the forearm back onto the upper arm.
  function triggerElbow(shoulder, wrist, ready, twoHandedGrip) {
    const upper = 10.4, lower = 10;
    const dx = wrist[0] - shoulder[0], dy = wrist[1] - shoulder[1];
    const reach = Math.hypot(dx, dy);
    if (reach === 0) return shoulder.slice();
    if (reach >= upper + lower) return mix(shoulder, wrist, upper / reach);
    const along = Math.max(reach - lower, Math.min(upper, reach * (.42 + .07 * ready)));
    const available = Math.min(upper ** 2 - along ** 2, lower ** 2 - (reach - along) ** 2);
    const spreadRatio = (twoHandedGrip ? .455 : .51) - .065 * ready;
    const spread = Math.min(Math.sqrt(Math.max(0, available)), 6.4 * Math.tanh(spreadRatio * reach / 6.4));
    return [shoulder[0] + (along * dx - spread * dy) / reach,
      shoulder[1] + (along * dy + spread * dx) / reach];
  }

  function place(pose, body) {
    const {chest, chestYaw, hip, pelvisYaw, arms} = body;
    const item = pose.item || 'rifle', profile = profiles[item];
    const phase = pose.carryPhase || 0;
    const travel = windowWeight(phase, 0, .76);
    const release = windowWeight(phase, .76, 1);
    const right = arms[1], left = arms[0];
    const twoHanded = pose.twoHanded ?? Number(Boolean(profile.support));
    const lift = .55 * pose.gesture.shoulder * (1 - pose.ready);
    const low = Math.max(pose.braced||0,pose.tuck||0);
    const action=pose.action || [0,0,0,0];
    const frontGrip = offset(chest,[profile.grip[0]+action[0],profile.grip[1]+lift+action[1]],pose.twist);
    const hand = mix(right.wrist, frontGrip, profile.support ? twoHanded : .72);
    const carried = mix(hand,offset(chest,[10.7,-3.6],chestYaw),low*.82);
    const rifleAngle = pose.twist - .14 * (1 - pose.ready);
    const startAngle = body.weaponAngle + (rifleAngle - body.weaponAngle) * twoHanded + low*.70 + action[2];
    const mount = backMounts[item];
    const onShoulder = item === 'pistol';
    const mountYaw = onShoulder ? chestYaw : pelvisYaw;
    const dock = offset(onShoulder ? chest : hip, mount?.socket ?? backSocket, mountYaw);
    const via = offset(chest, mount?.via ?? profile.via, chestYaw);
    const carryGrip = mix(mix(carried, via, travel), mix(via, dock, travel), travel);
    const turning = travel + (windowWeight(phase, .16, .76) - travel) * twoHanded;
    const weaponAngle = startAngle + (mountYaw + (mount?.angle ?? profile.dockAngle) - startAngle) * turning;
    const onTrigger = triggerItems.has(item) ? 1 - windowWeight(phase, 0, .60) : 0;
    const reach = (drawnReach[item] || 0) * onTrigger;
    const grip = reach ? offset(carryGrip, [0, -reach], weaponAngle) : carryGrip;
    // Release the fore-end first. The trigger hand stays attached all the
    // way to the clip, then catches the already-running opposite-leg swing.
    const supportWeight = twoHanded * (1 - windowWeight(phase, 0, .25));
    if (supportWeight > 0) {
      // The rifle slides through the support palm by the same small distance.
      // The left arm keeps its reach as the right hand brings the stock forward.
      const fore = offset(carryGrip, profile.support ?? profiles.rifle.support, weaponAngle);
      const constrained = elbowTo(left, fore, -1, chestYaw);
      left.elbow = mix(left.elbow, constrained, supportWeight);
      left.wrist = mix(left.wrist, fore, supportWeight);
    }
    const freeGuide = Math.max(travel,low);
    const guide = freeGuide + (1-freeGuide)*(profile.support ? twoHanded : .72);
    right.wrist = mix(grip, right.wrist, release);
    right.triggerWeight = onTrigger;
    if (onTrigger < 1) {
      right.elbow = mix(right.elbow, elbowTo(right, grip, 1, chestYaw), guide * (1 - release));
    }
    if (onTrigger > 0) {
      // Let the glove read slightly farther up the receiver when drawn.
      // It slides back to the carry socket before the weapon reaches the back.
      right.wrist = offset(right.wrist, [0, -1.6 * onTrigger], weaponAngle);
      const bent = triggerElbow(right.shoulder, right.wrist, pose.ready, Boolean(profile.support));
      right.elbow = onTrigger === 1 ? bent : mix(right.elbow, bent, onTrigger);
    }
    const drawnMuzzle=profile.muzzle;
    return {grip, weaponAngle, release, supportWeight, item, travel, muzzle: offset(grip, drawnMuzzle, weaponAngle),
      holster: onShoulder ? {grip: dock, angle: mountYaw + mount.angle} : null};
  }

  return  {Carry, profiles, place, windowWeight};
})();




/* All foot contacts are stored on the court; drawing space faces up. */
const TrialMotion = (() => {
  const scale=.82;
  const clamp=(n,lo=0,hi=1)=>Math.max(lo,Math.min(hi,n));
  const smooth=n=>(n=clamp(n),n*n*(3-2*n));
  const mix=(a,b,t)=>a+(b-a)*t;
  const delta=(a,b)=>Math.atan2(Math.sin(a-b),Math.cos(a-b));
  const rotate=(x,y,a)=>[x*Math.cos(a)-y*Math.sin(a),x*Math.sin(a)+y*Math.cos(a)];
  const approach=(v,t,dt,seconds)=>mix(v,t,1-Math.exp(-dt/seconds));
  const angle=(x,y)=>Math.atan2(x,-y);

  // The foot moving towards the sideline leads a compact lateral step.
  // Oblique forward running blends continuously into this timing.
  function sideTravel(b){
    if(!b.aiming)return 0;
    const across=rotate(b.vx,b.vy,-b.yaw)[0]/Math.max(1,b.speed);
    return Math.sign(across)*smooth((Math.abs(across)-.35)/.48)*smooth(b.speed/28);
  }
  function halfStance(b){
    return 6.3+1.55*smooth(b.speed/41)+1.2*Math.abs(sideTravel(b))-1.10*b.forwardRun;
  }

  // The ground contact is the ball of the foot. A planted boot may
  // swivel around that point while the heel follows a short arc.
  const forefootOffset=2.8*scale;
  function groundContact(f){
    return {x:f.x+forefootOffset*Math.sin(f.yaw),y:f.y-forefootOffset*Math.cos(f.yaw)};
  }
  function steerSole(b,f,side,dt){
    // Use the pelvis' actual turn. The free shoe can look slightly
    // further along the bend; both filters retain state across footfalls.
    const lead=clamp(b.spin,-9,9)*(.009+.010*f.lift);
    const target=b.yaw+side*.018*(1-b.forwardRun)+lead;
    f.guide+=delta(target,f.guide)*(-Math.expm1(-dt/.020));
    f.yaw+=delta(f.guide,f.yaw)*(-Math.expm1(-dt/(.026-.009*f.lift)));
    if(f.anchor){
      f.x=f.anchor.x-forefootOffset*Math.sin(f.yaw);
      f.y=f.anchor.y+forefootOffset*Math.cos(f.yaw);
    }
  }

  class GroundStride {
    constructor(b){
      this.walkSwing=[];this.runSwing=[];
      this.lastStepped=-1;this.next=0;this.phase=0;this.steps=0;this.wake=true;
      this.feet=[-1,1].map(side=>{
        const home=this.home(b,side);
        return {...home,guide:home.yaw,anchor:groundContact(home),vx:0,vy:0,air:null,lift:0,contact:1,weight:.5};
      });
      this.transfer=0;this.balanceTarget=0;this.impact=[0,0];this.locked=-1;
    }
    home(b,side,lead=0){
      const sweep=clamp(b.pathTurn*lead,-1.15,1.15);
      const look=b.yaw+clamp(delta(b.wantedYaw,b.yaw),-lead*6,lead*6)+sweep;
      const travel=smooth(b.speed/41);
      const mixedPose=b.animation.pose;
      const width=halfStance(b)+Math.max(0,-side*mixedPose.roll)*1.6;
      const [x,y]=rotate(side*width*scale,(7.7-5.3*travel-1.6*b.run+2.4*b.forwardRun+side*.40)*scale,look);
      const lag=.067*(1-Math.exp(-lead/.067));
      // Forecast the landing along the curved path. A straight tangent
      // would put the next step outside a tight bend and force a late correction.
      const half=sweep*.5,chord=Math.abs(half)>.0001?Math.sin(half)/half:1;
      const gather=1-.22*Math.max(0,mixedPose.drop);
      const travelX=(b.wantX*lead+(b.vx-b.wantX)*lag)*gather;
      const travelY=(b.wantY*lead+(b.vy-b.wantY)*lag)*gather;
      const offset=rotate(travelX*chord,travelY*chord,half);
      const bx=clamp(b.x+offset[0],b.bounds.left,b.bounds.right);
      const by=clamp(b.y+offset[1],b.bounds.top,b.bounds.bottom);
      return {x:bx+x,y:by+y,yaw:b.yaw+side*.018*(1-b.forwardRun)};
    }
    finishLanding(b,index){
      const f=this.feet[index],air=f.air;
      if(!air||air.closing||air.bracing)return;
      // A late change of direction can leave too little leg reach to
      // wait for the full swing. Lower the nearer boot into a short
      // catch step from its actual position, without a second lift.
      const poseStart=mix(air.poseStart||0,1,clamp(air.age/air.duration));
      const target=this.home(b,index*2-1,.045);
      // Set down the advancing foot along its incoming tangent. Reaching
      // backwards for a new target halfway down produces a visible double take.
      const duration=.090, coast=duration*.43;
      const vx=f.vx,vy=f.vy,speed=Math.hypot(vx,vy);
      const blend=smooth(speed/115);
      const dx=mix(target.x-f.x,vx*coast,blend),dy=mix(target.y-f.y,vy*coast,blend);
      const reach=Math.min(1,15*scale/(Math.hypot(dx,dy)||1));
      const to={x:f.x+dx*reach,y:f.y+dy*reach};
      f.air={x:f.x,y:f.y,vx:f.vx,vy:f.vy,to,age:0,duration,poseStart,startLift:f.lift,closing:true};
    }
    place(b,index,period,settle=false){
      const foot=this.feet[index],side=index*2-1;
      const turn=smooth((Math.abs(b.spin)-.85)/3.5);
      const otherFoot=this.feet[1-index],other=otherFoot.air;
      if(turn>.03&&!settle&&!other&&this.lastStepped===index&&this.locked<0&&
          otherFoot.contact>foot.contact+.025)return false;
      // The next turning step waits for the recovering shoe to reach
      // its landing. Two simultaneous emergency steps look like one hop.
      if(other && !settle && (turn>.03 || b.pivot || other.turn>.15)){
        const [lx,ly]=rotate((foot.x-b.x)/scale,(foot.y-b.y)/scale,-b.yaw);
        const reach=Math.hypot(lx-side*6.2,ly-6.5);
        // Long support reaches release earlier, as the opposite boot is
        // descending. It completes that descent before the new foot peaks.
        const release=mix(.78,.68,b.curveStride)*(1-smooth((reach-13)/8));
        if(b.curveStride<.55)other.landingPriority=true;
        if(other.age<other.duration*release)return false;
        if(!other.closing&&other.age<other.duration*mix(.63,.39,b.curveStride))this.finishLanding(b,1-index);
      }
      const travel=sideTravel(b),shuffle=Math.abs(travel);
      const leading=side*travel>0;
      // The leading shoe opens the step gradually. The following shoe
      // has a shorter recovery, so it catches up before the split grows.
      const lateralDuration=leading?1.29+.12*b.run:.86+.12*b.run;
      const regular=period*mix(mix(.89,1.23,b.run),lateralDuration,shuffle);
      // A held curve has a regular alternating stride. Only an abrupt
      // direction change needs the short catch used for a cut.
      const duration=settle?.15:mix(regular,Math.min(regular,.20),turn*(1-b.curveStride));
      const afterTouch=mix((2*period-duration)*.48,leading?mix(.112,.070,b.run):mix(.095,.076,b.run),shuffle);
      const lead=settle?0:duration+afterTouch;
      const target=this.home(b,side,lead);
      // A turning recovery describes a small arc around the supporting
      // shoe. Its endpoints and endpoint velocities stay on the original step.
      const bend=settle?0:smooth((Math.abs(b.spin)-1.15)/5.5);
      // In overhead projection the recovering knee and shoe pass just
      // outside the jacket. The support width is unchanged at both ends.
      const passing=settle?0:(mix(1.05,3.8,b.run)-2.0*b.forwardRun*b.run)*(1-shuffle)*(1-.68*b.curveStride);
      // Flex the free leg behind the belt through the passing pose.
      // Moving the ankle and its frame together keeps the clamp attached.
      const heelRecovery=settle?0:5.1*b.forwardRun;
      const arc=rotate(side*scale*(passing+2.7*bend),scale*(heelRecovery-1.7*bend),b.yaw);
      foot.air={x:foot.x,y:foot.y,vx:foot.vx,vy:foot.vy,to:target,age:0,duration,
        startLift:foot.lift,settle,arc,turn};
      if(!settle){this.steps++;this.lastStepped=index;}
      return true;
    }
    brace(b){
      // Catch the body on a real support. A foot on the floor is never
      // teleported; a runner in flight finishes the nearest landing first.
      const along=(f)=>((f.x-b.x)*b.vx+(f.y-b.y)*b.vy)/Math.max(1,b.speed);
      const scores=this.feet.map(f=>(f.air?-30*(1-f.air.age/f.air.duration):45)+along(f));
      const i=scores[1]>scores[0]?1:0,f=this.feet[i],side=i*2-1;
      if(f.air){
        const at=rotate(side*9*scale,-8*scale,b.yaw);
        const dx=b.x+at[0]-f.x,dy=b.y+at[1]-f.y;
        const reach=Math.min(1,6.8*scale/(Math.hypot(dx,dy)||1));
        const poseStart=mix(f.air.poseStart||0,1,clamp(f.air.age/f.air.duration));
        f.air={x:f.x,y:f.y,vx:f.vx,vy:f.vy,poseStart,to:{x:f.x+dx*reach,y:f.y+dy*reach},
          age:0,duration:.056,startLift:f.lift,bracing:true};
      }
      this.next=1-i;this.phase=.62;this.locked=i;
      return i;
    }
    load(b,dt,period){
      let weights=[0,0],impulses=[0,0];
      this.feet.forEach((f,i)=>{
        if(f.air){f.contact=0;return;}
        f.contact+=dt;
        const u=f.contact/Math.max(.15,period);
        weights[i]=(.2+.8*smooth(u/.28))*(1-.79*smooth((u-.56)/.67));
        impulses[i]=smooth(u/.24)*(1-smooth((u-.36)/.65));
        if(this.locked===i){weights[i]=1;impulses[i]=Math.max(impulses[i],b.braking);}
      });
      const sum=weights[0]+weights[1],moving=smooth(b.speed/27);
      const intensity=Math.max(moving,b.braking);
      // Mid-swing is the broad part of single support. Begin handing
      // weight back before the next shoe lands, even at running cadence.
      const support=sum>.01?(weights[1]-weights[0])/sum:0;
      const swing=this.feet[0].lift-this.feet[1].lift;
      const desired=this.locked>=0?support:.84*swing+.16*support;
      this.balanceTarget=approach(this.balanceTarget,desired*intensity,dt,.028);
      this.transfer=approach(this.transfer,this.balanceTarget,dt,.036);
      for(let i=0;i<2;i++){
        this.feet[i].weight=sum?weights[i]/sum:0;
        this.impact[i]=approach(this.impact[i],impulses[i]*intensity,dt,.041);
      }
    }
    update(b,dt){
      this.feet.forEach((f,i)=>{
        f.previousX=f.x;f.previousY=f.y;
        steerSole(b,f,i*2-1,dt);
      });
      if(!b.pivot||b.pivot.age>.135)this.locked=-1;
      if(this.locked>=0){
        const f=this.feet[this.locked],side=this.locked*2-1;
        const [x,y]=rotate((f.x-b.x)/scale,(f.y-b.y)/scale,-b.yaw);
        // A collision or an oblique cut can carry the hip past the planted
        // forefoot early. Release the support while the knee can still flex.
        if(side*x < -1.6 || Math.hypot(x-side*8,y-4)>26.2)this.locked=-1;
      }
      const lateral=Math.abs(rotate(b.vx,b.vy,-b.yaw)[0]);
      const outerTravel=b.curveStride*Math.abs(b.pathTurn)*scale*halfStance(b);
      const strideLength=(mix(20.8,32.1,b.run)+6.0*b.forwardRun)*(1+.40*(b.boostDrive||0));
      const rate=(b.speed+.48*outerTravel)/(strideLength*(1-.18*clamp(lateral/90)));
      // A reversal gets a foot exchange even when forward speed passes zero.
      const pivot=Math.abs(b.spin)/2.3;
      const frequency=Math.max(rate,1.36*smooth((b.speed-1.6)/5),Math.min(3.55,pivot));
      const moving=frequency>.22;
      const period=1/clamp(frequency,1.38,4.0);
      if(moving){
        if(this.wake){
          const sideMotion=rotate(b.wantX,b.wantY,-b.yaw)[0];
          this.next=Math.abs(sideMotion)>18?(sideMotion>0?1:0):this.next;
          const commanded=Math.hypot(b.wantX,b.wantY);
          const startingRate=clamp(commanded/mix(20.8,32.1,smooth((commanded-48)/52)),1.42,3.8);
          if(this.place(b,this.next,.61/startingRate))this.next=1-this.next;
          this.phase=.43;this.wake=false;
        }else this.phase+=dt*frequency;
        const across=sideTravel(b),leading=across>0?1:0;
        const interval=1+(this.next===leading?.45:-.45)*Math.abs(across);
        if(this.phase>=interval){
          // An early recovery can already occupy the scheduled shoe.
          // Grant the beat to the other shoe or retain it until touchdown.
          let i=this.feet[this.next].air?1-this.next:this.next;
          if(Math.abs(b.spin)>1.3&&this.locked<0&&this.feet.every(f=>!f.air)){
            if(this.feet[1-i].contact>this.feet[i].contact+.025)i=1-i;
          }
          if(i!==this.locked&&!this.feet[i].air&&this.place(b,i,period)){
            this.next=1-i;this.phase-=interval;
          }else this.phase=interval;
        }
      }else{
        this.wake=true;this.phase=0;
        if(!this.feet.some(f=>f.air)){
          let i=this.next;
          const error=j=>{const h=this.home(b,j*2-1),f=this.feet[j];return Math.hypot(f.x-h.x,f.y-h.y)+3*Math.abs(delta(h.yaw,f.yaw));};
          if(error(1-i)>error(i))i=1-i;
          if(error(i)>.78){this.place(b,i,period,true);this.next=1-i;}
        }
      }
      // End double support before the pelvis has turned through either
      // sole. At an explicit reversal the planted forefoot carries the pivot.
      if(moving&&this.feet.every(f=>!f.air)){
        const [left,right]=this.feet,ahead=b.yaw+b.spin*.044;
        const clearance=(right.x-left.x)*Math.cos(ahead)+(right.y-left.y)*Math.sin(ahead);
        const turnLoad=Math.abs(b.spin)*Math.min(left.contact,right.contact);
        if((this.locked>=0&&clearance<8.5*scale)||(b.curveStride<.7&&Math.abs(b.spin)>1.7&&turnLoad>.13)){
          const i=this.locked>=0?1-this.locked:left.contact>=right.contact?0:1;
          if(this.place(b,i,Math.min(period,.21))){this.next=1-i;this.phase=.12;}
        }
      }
      if(moving){
        // Replant before a large pivot winds a leg across the body's centre.
        // On a normal straight stride the regular distance clock owns both feet.
        for(let i=0;i<2;i++){
          const foot=this.feet[i];if(foot.air||i===this.locked)continue;
          const side=i*2-1,[lx,ly]=rotate(foot.x-b.x,foot.y-b.y,-b.yaw);
          const extension=Math.hypot(lx/scale-side*6.2,ly/scale-6.5);
          const turn=smooth((Math.abs(b.spin)-1.4)/3.2);
          const urgent=side*lx<mix(2.8+1.6*turn,-6.5,b.curveStride)*scale ||
            extension>mix(25.5-5.0*turn,33.0,b.curveStride);
          if(urgent){
            const recovery=Math.min(period,.20);
            if(this.place(b,i,recovery)){this.next=1-i;this.phase=.35;}
          }
        }
      }
      const [swingL,swingR]=this.feet.map(f=>f.air);
      if(b.curveStride<.65&&Math.abs(b.spin)>2&&swingL&&swingR&&!swingL.closing&&!swingR.closing){
        const leftPhase=swingL.age/swingL.duration,rightPhase=swingR.age/swingR.duration;
        if(Math.abs(leftPhase-rightPhase)<.27)
          this.finishLanding(b,leftPhase===rightPhase?1-this.lastStepped:leftPhase>rightPhase?0:1);
      }
      const swings=this.feet.map(f=>f.air);
      const flying=swings.map(Boolean);
      this.feet.forEach((f,i)=>{
        const a=f.air;if(!a)return;
        a.rate=approach(a.rate||1,a.landingPriority&&!a.closing&&!a.bracing?1.28:1,dt,.033);
        a.age=Math.min(a.age+dt*a.rate,a.duration);const t=a.age/a.duration;
        // Ease the landing target into place before the forefoot takes weight.
        if(t<.90&&!a.bracing&&!a.closing){
          const remaining=a.duration-a.age;
          const travel=sideTravel(b),leading=(i*2-1)*travel>0;
          const afterTouch=mix(period*mix(.53,.34,b.run),leading?mix(.112,.070,b.run):mix(.095,.076,b.run),Math.abs(travel));
          const lead=(!moving||a.settle)?0:remaining+afterTouch;
          const target=this.home(b,i*2-1,lead);
          const k=1-Math.exp(-dt*(1-smooth((t-.54)/.36))/.03);
          a.to.x=mix(a.to.x,target.x,k);a.to.y=mix(a.to.y,target.y,k);
        }
        // Authored timing separates the lifted recovery from the reaching foot.
        const [advance,height]=TrialLocomotion.flight(t,b.run,this.walkSwing,this.runSwing);
        const u=a.closing||a.bracing||a.settle ? smooth(t) : advance;
        // Match the heel's incoming velocity at lift-off and when an
        // airborne recovery shortens. The tangent fades out at touchdown.
        const tangent=a.duration*t*(1-t)*(1-t);
        f.x=mix(a.x,a.to.x,u)+a.vx*tangent;
        f.y=mix(a.y,a.to.y,u)+a.vy*tangent;
        if(a.arc){
          const bow=Math.sin(Math.PI*t)**2;
          f.x+=a.arc[0]*bow;f.y+=a.arc[1]*bow;
        }
        f.lift=(1-u)*a.startLift+((a.closing||a.bracing)?0:height*(a.settle?.23:1));
        if(t>=1){f.air=null;f.lift=0;}
      });
      this.feet.forEach((f,i)=>{
        if(!flying[i])return;
        const side=i*2-1,[lx,ly]=rotate(f.x-b.x,f.y-b.y,-b.yaw);
        // A newly released heel may already be outside its ordinary
        // swing lane. Wind in that initial excursion over the first part
        // of the step instead of snapping the ankle inside on frame one.
        const a=swings[i],release=1-smooth(a.age/(a.duration*.47));
        const start=rotate((a.x-b.x)/scale,(a.y-b.y)/scale,-b.yaw);
        const inside=3.9-release*Math.max(0,3.9-side*start[0]);
        const x=side*Math.max(inside,side*lx/scale),y=ly/scale;
        const tx=x-side*6.2,ty=y-6.5;
        const initialReach=Math.hypot(start[0]-side*6.2,start[1]-6.5);
        const radius=25.3+release*Math.max(0,initialReach-25.3);
        // Enter the reach limit with a continuous tangent rather than
        // freezing the extended toe until the torso catches up with it.
        const distance=Math.hypot(tx,ty), band=3.0;
        const edge=clamp((distance-radius+band)/(2*band));
        const limited=distance>=radius+band ? radius : distance-band*edge*edge;
        const reach=distance>0 ? limited/distance : 1;
        let localX=side*6.2+tx*reach,localY=6.5+ty*reach;
        // A release inherited from an extended lateral support may
        // briefly lead far behind the belt. Flex into the outer reach
        // envelope before the following contact.
        const span=Math.hypot(localX,localY);
        if(span>32.2){
          const u=clamp((span-32.2)/5.2);
          const allowed=span>=37.4 ? 34.8 : span-2.6*u*u;
          localX*=allowed/span;localY*=allowed/span;
        }
        const [wx,wy]=rotate(localX*scale,localY*scale,b.yaw);
        f.x=b.x+wx;f.y=b.y+wy;
      });
      // During a pivot the airborne foot travels around the support side.
      // Keep their tracks distinct while preserving every planted contact.
      // Carry clearance from the previous sample on the same swing. A
      // change of supporting foot must not reassign an existing correction
      // to the other ankle in a single frame.
      this.feet.forEach((f,i)=>{
        const a=swings[i];if(!a)return;
        const keep=Math.exp(-dt/.105);
        a.rawX=f.x;a.rawY=f.y;
        f.x+=(a.clearX||0)*keep;f.y+=(a.clearY||0)*keep;
      });
      const [left,right]=this.feet,ax=Math.cos(b.yaw),ay=Math.sin(b.yaw);
      const gap=(right.x-left.x)*ax+(right.y-left.y)*ay,count=flying[0]+flying[1];
      if(count){
        // Share corrections by swing height, transferring them smoothly
        // as the other foot lifts or lands.
        const mobility=this.feet.map((f,i)=>flying[i] ? .001 + f.lift : 0);
        const total=mobility[0]+mobility[1],share=mobility.map(m=>m/total);
        if(gap<7.7*scale){
          this.feet.forEach((f,i)=>{
            const k=(i*2-1)*(7.7*scale-gap)*share[i];f.x+=ax*k;f.y+=ay*k;
          });
        }
        this.clearSoles(b,share);
      }
      this.feet.forEach((f,i)=>{
        if(flying[i]){
          const a=swings[i];a.clearX=f.x-a.rawX;a.clearY=f.y-a.rawY;
          f.anchor=f.air?null:groundContact(f);
        }
        f.vx=(f.x-f.previousX)/dt;f.vy=(f.y-f.previousY)/dt;
      });
      this.load(b,dt,period);
      b.animation.advance(b,period,dt);
    }
    clearSoles(b,share){
      const [left,right]=this.feet;
      const dx=right.x-left.x,dy=right.y-left.y;
      if(dx*dx+dy*dy>(52*scale)**2)return;
      // The visible sole fits around a heel-to-toe segment. Its centre
      // is .8 units in front of the ankle and its half-length is 4.1.
      // Use the body's lateral axis for the whole pass: a nearest-point
      // normal flips when an airborne boot travels past the other heel.
      const ax=Math.cos(b.yaw),ay=Math.sin(b.yaw);
      const l=left.yaw-b.yaw,r=right.yaw-b.yaw;
      const ls=Math.sin(l),rs=Math.sin(r),lc=Math.cos(l),rc=Math.cos(r);
      const fore=dx*ay-dy*ax+.8*scale*(rc-lc);
      const foreGap=Math.abs(fore)-4.1*scale*(Math.abs(rc)+Math.abs(lc));
      const clearance=12.4*scale;
      const nearby=1-smooth((foreGap-clearance)/(17*scale));
      const sideGap=dx*ax+dy*ay+.8*scale*(rs-ls)-4.1*scale*(Math.abs(rs)+Math.abs(ls));
      const shift=nearby*Math.max(0,clearance-sideGap);
      left.x-=ax*shift*share[0];left.y-=ay*shift*share[0];
      right.x+=ax*shift*share[1];right.y+=ay*shift*share[1];
    }
    local(b){
      return this.feet.map(f=>{
        const [x,y]=rotate(f.x-b.x,f.y-b.y,-b.yaw);
        return [x/scale,y/scale,delta(f.yaw,b.yaw),f.lift];
      });
    }
  }

  class Motor{
    constructor(x,y,yaw=0,bounds={left:0,right:480,top:0,bottom:308}){
      this.x=x;this.y=y;this.yaw=this.wantedYaw=yaw;this.bounds=bounds;
      this.vx=this.vy=this.wantX=this.wantY=this.speed=this.spin=0;
      this.forwardRun=0;this.run=this.bank=this.stride=this.upper=this.ready=0;this.aiming=false;
      this.cutGather=0;this.leanDemand=0;this.lastTravel=null;this.stickTurn=0;this.pathTurn=0;this.curveStride=0;this.pivot=null;this.braking=0;this.braceSide=0;this.rebound=0;
      this.animation=new TrialLocomotion.PosePlayer();
      this.feet=new GroundStride(this);this.turnSign=1;
    }
    update(input,dt,bounds,target=null){
      this.bounds=bounds;
      const length=Math.hypot(input.x,input.y),strength=clamp(length);
      const moving=strength>.075,ix=moving?input.x/length:0,iy=moving?input.y/length:0;
      const requestedRun=smooth((strength-.62)/.28);
      const sprintDrive=smooth((strength-.84)/.16);
      const gaitSpeed=moving?mix(48*clamp(strength/.57,.22,1),96,requestedRun)+12*sprintDrive:0;
      if(input.aim&&!this.aiming)this.aimHeading=this.yaw;
      this.aiming=Boolean(input.aim);
      if(this.aiming&&input.aimHeading!=null)this.aimHeading=input.aimHeading;
      const gaze=target&&input.aimHeading==null?angle(target.x-this.x,target.y-this.y):this.aimHeading??this.yaw;
      const travel=moving?angle(ix,iy):this.wantedYaw;
      this.animation.readStick(this,travel,moving,dt);
      // A real stick need not deliver a new sample every simulation tick.
      // Accumulate small heading increments; classify flicks by their angle,
      // not by a rate that would double on every other tick at 60 Hz.
      const turnAngle=moving&&this.lastTravel!==null?delta(travel,this.lastTravel):0;
      const hasCut=Boolean(this.animation.cut);
      const tracking=moving&&!this.aiming&&!hasCut&&Math.abs(turnAngle)<.49;
      this.stickTurn=approach(this.stickTurn,tracking?turnAngle/dt:0,dt,.074);
      this.pathTurn=approach(this.pathTurn,this.stickTurn*smooth(this.speed/40),dt,.043);
      const bend=tracking?smooth((Math.abs(this.pathTurn)-.80)/1.80):0;
      this.curveStride=approach(this.curveStride,bend,dt,bend>this.curveStride?.075:.042);
      this.lastTravel=moving?travel:null;
      if(this.aiming){
        this.wantedYaw=input.facingHeading??(input.holdFacing?this.yaw:gaze);
      }else if(moving)this.wantedYaw=travel;
      let error=delta(this.wantedYaw,this.yaw);
      const against=(ix*this.vx+iy*this.vy)/Math.max(this.speed,1);
      if(!this.pivot&&!this.aiming&&moving&&this.speed>31&&against<-.62&&Math.abs(error)>1.94){
        const foot=this.feet.brace(this),side=foot*2-1;
        if(Math.abs(error)>2.98){
          const local=this.feet.local(this)[foot];
          // At a true reversal either turn is possible. Turn around the
          // expected heel, including the small remaining braking distance.
          const contactY=this.feet.feet[foot].air?-8:local[1];
          this.turnSign=contactY+this.speed*.038/scale<0?-side:side;
        }else this.turnSign=Math.sign(error);
        if(this.animation.cut){
          this.animation.cut.direction=this.turnSign;
          this.animation.cut.support=foot;
        }
        this.pivot={age:0,fromX:this.vx/this.speed,fromY:this.vy/this.speed,side,run:this.run};
      }
      if(this.pivot){
        const p=this.pivot;p.age+=dt;
        const changedBack=ix*p.fromX+iy*p.fromY>.55;
        if(this.aiming||!moving||changedBack||p.age>.38)this.pivot=null;
      }
      if(Math.abs(error)>Math.PI-.09)error=Math.abs(error)*this.turnSign;
      else if(Math.abs(error)>.15)this.turnSign=Math.sign(error);
      const reversing=Boolean(this.pivot);
      const turnRate=reversing?13.5:8.7;
      const desiredSpin=clamp(error*(reversing?16:12),-turnRate,turnRate);
      const cut=this.animation.cut;
      // The command bends the velocity immediately. Hips gather over
      // the supporting shoe, then unwind through an oblique cut.
      const cutting=cut&&!reversing&&!this.aiming;
      const omega=cutting?approach(this.spin,desiredSpin,dt,.033):desiredSpin;
      const oldYaw=this.yaw;this.yaw+=omega*dt;this.spin=delta(this.yaw,oldYaw)/dt;
      // The first input sample brakes the old velocity. Speed builds in
      // the new direction as the planted leg turns the hips through it.
      const alignment=Math.cos(delta(this.wantedYaw,this.yaw));
      const facing=this.aiming?1:reversing?smooth((alignment-.03)/.80):mix(.32,1,smooth((alignment+.45)/1.25));
      // A forward drive lengthens the stride while there is room to follow
      // through. Fade it on a bend, a cut or a sideways aiming step.
      const curvature=Math.max(Math.abs(this.pathTurn),Math.abs(this.spin),Math.abs(this.stickTurn));
      const aligned=1-smooth((Math.abs(delta(travel,this.yaw))-.12)/.5);
      const forwardDemand=moving&&!hasCut&&!reversing
        ? requestedRun*aligned*(1-smooth((curvature-.28)/1.07)) : 0;
      this.forwardRun=approach(this.forwardRun,forwardDemand,dt,forwardDemand>this.forwardRun?.080:.045);
      const response=!moving?.040:reversing&&alignment<.12?.038:mix(.067,.050,this.forwardRun);
      const p=this.pivot;
      if(p)this.braceSide=p.side;
      this.braking=approach(this.braking,p?smooth(p.age/.038)*(1-smooth((p.age-.096)/.085)):0,dt,.020);
      this.rebound=approach(this.rebound,p?smooth((p.age-.109)/.078)*(1-smooth((p.age-.204)/.13)):0,dt,.028);
      const compression=cutting?cut.strength*(1-smooth((cut.age/cut.duration-.30)/.45)):0;
      this.cutGather=approach(this.cutGather,compression,dt,compression>this.cutGather?.023:.048);
      this.boostDrive=(input.boost||0)*smooth((Math.hypot(input.x,input.y)-.23)/.65);
      const stepSpeed=(1+1.18*this.boostDrive)*(gaitSpeed+24*this.forwardRun*sprintDrive)*facing*(1-.26*this.cutGather);
      this.wantX=ix*stepSpeed;this.wantY=iy*stepSpeed;
      const previousVx=this.vx,previousVy=this.vy;
      this.vx=approach(this.vx,this.wantX,dt,response);this.vy=approach(this.vy,this.wantY,dt,response);
      if(!moving&&Math.hypot(this.vx,this.vy)<.7)this.vx=this.vy=0;
      const oldX=this.x,oldY=this.y;
      if(input.drive){this.vx=input.drive.x;this.vy=input.drive.y;}
      this.x=clamp(this.x+this.vx*dt,bounds.left,bounds.right);
      this.y=clamp(this.y+this.vy*dt,bounds.top,bounds.bottom);
      if(input.constrain)input.constrain(this,oldX,oldY);
      if(target){
        const dx=this.x-target.x,dy=this.y-target.y,d=Math.hypot(dx,dy);
        if(d<34){const nx=d?dx/d:0,ny=d?dy/d:1;this.x=target.x+nx*34;this.y=target.y+ny*34;
          const inward=Math.min(0,this.vx*nx+this.vy*ny);this.vx-=nx*inward;this.vy-=ny*inward;}
      }
      if((this.x===bounds.left&&this.vx<0)||(this.x===bounds.right&&this.vx>0))this.vx=0;
      if((this.y===bounds.top&&this.vy<0)||(this.y===bounds.bottom&&this.vy>0))this.vy=0;
      this.speed=Math.hypot(this.vx,this.vy);
      this.run=approach(this.run,requestedRun*smooth((this.speed-48)/36),dt,.105);
      // Project actual acceleration onto the athlete's right. A shallow
      // weave therefore loads the inside edge even with little yaw error.
      const lateralAcceleration=((this.vx-previousVx)*Math.cos(this.yaw)+(this.vy-previousVy)*Math.sin(this.yaw))/dt;
      const rolling=Math.tanh(lateralAcceleration/150)*smooth((this.speed-10)/74)*(1-.83*this.braking);
      this.leanDemand=approach(this.leanDemand,rolling,dt,.025);
      this.bank=approach(this.bank,this.leanDemand,dt,.058);
      this.ready=approach(this.ready,((this.aiming&&!input.lowered)||input.fire)?1:0,dt,.078);
      // The weapon follows the shortest arc while the player's strafe heading stays planted.
      const upperGoal=this.aiming?delta(gaze,this.yaw):0;
      this.upper=delta(this.upper+delta(upperGoal,this.upper)*(1-Math.exp(-dt/.037)),0);
      this.animation.prepareSupport(this);
      this.feet.update(this,dt);
      const feet=this.feet.local(this),drive=rotate(this.vx,this.vy,-this.yaw);
      const stance=2*halfStance(this);
      const swing=this.speed>1?((feet[1][0]-feet[0][0]-stance)*drive[0]+(feet[1][1]-feet[0][1]-.8)*drive[1])/this.speed:0;
      this.stride=approach(this.stride,Math.tanh(swing/mix(17.2,28,this.run)),dt,.052);
    }
    pose(shot=0){
      const feet=this.feet.local(this),v=rotate(this.vx,this.vy,-this.yaw);
      return {feet,forwardRun:this.forwardRun,gesture:{...this.animation.pose},drive:this.speed>1?v.map(n=>n/this.speed):[0,-1],stride:this.stride,
        run:Math.max(this.run,(this.pivot?.run||0)*this.braking),move:clamp(this.speed/48),
        support:this.feet.transfer,impact:this.feet.impact.slice(),brake:this.braking,rebound:this.rebound,braceSide:this.braceSide,
        bank:this.bank,twist:this.upper,ready:this.ready,shot};
    }
  }
  return {Motor,rotate,scale,forefootOffset,clamp,smooth,mix};
})();



const CombatDash = (() => {
  const smooth=x=>{x=Math.max(0,Math.min(1,x));return x*x*(3-2*x);};
  const trailHold=.09,trailFade=.42;
  const landing=.215,recovery=.60,maxBursts=3;
  const riseStart=.028,riseEnd=.081,fallStart=.165,fallEnd=.285,peakSpeed=540;
  // Both smoothstep ramps have mean height 1/2. Their areas plus the plateau
  // give the full open-court travel of one burst, independent of sample rate.
  const burstDistance=peakSpeed*((riseEnd-riseStart)/2+fallStart-riseEnd+(fallEnd-fallStart)/2);
  function weightsAt(t){
    return {load:smooth(t/.033)*(1-smooth((t-.038)/.057)),
      fly:smooth((t-.035)/.058)*(1-smooth((t-.17)/.09)),
      land:smooth((t-.167)/.066)*(1-smooth((t-.25)/.105))};
  }
  class Dash {
    constructor(){
      this.age=1;this.count=0;this.side=1;this.x=0;this.y=-1;this.total=0;this.chains=0;
      this.time=0;this.trails=[];this.previous=null;
      this.queued=[];
      this.distance=0;this.contacts=new Set();
    }
    get active(){return this.age<.33;}
    get powered(){return this.age>riseStart&&this.age<fallEnd;}
    get multiplier(){return this.count>1?1.06:1;}
    get length(){return burstDistance*this.multiplier;}
    get window(){return this.count>0&&this.count<maxBursts&&this.age>=landing&&this.age<recovery;}
    press(input,heading){
      const chained=this.age<recovery;
      if((chained?this.count:0)+this.queued.length>=maxBursts)return;
      const strength=Math.hypot(input.x,input.y);
      // Capture the direction with each tap, even if the stick returns to neutral before landing.
      const fallback=this.queued.at(-1)||(chained?this:null);
      const x=strength>.17?input.x/strength:fallback?.x??Math.sin(heading);
      const y=strength>.17?input.y/strength:fallback?.y??-Math.cos(heading);
      this.queued.push({x,y});
    }
    launch(direction,body,aiming){
      const chained=this.age<recovery;
      this.previous=chained?{age:this.age,x:this.x,y:this.y,side:this.side}:null;
      this.x=direction.x;this.y=direction.y;
      this.side=chained?-this.side:body.feet.transfer>=0?1:-1;
      // With the hips facing forward, let the outside foot lead a sideways push.
      const across=this.x*Math.cos(body.yaw)+this.y*Math.sin(body.yaw);
      if(aiming&&Math.abs(across)>.20)this.side=Math.sign(across);
      this.age=0;this.count=chained?this.count+1:1;this.total++;if(chained)this.chains++;
      this.distance=0;this.contacts.clear();
      this.trails.push({points:[{x:body.x,y:body.y}],nx:-this.y,ny:this.x,lastMove:this.time});
    }
    update(dt,body,aiming){
      const launch=this.queued.length>0&&(this.age>=recovery||this.window);
      if(launch)this.launch(this.queued.shift(),body,aiming);
      this.age+=dt;this.time+=dt;
      if(this.age>=.06)this.previous=null;
      while(this.trails.length&&this.time-this.trails[0].lastMove>=trailHold+trailFade)this.trails.shift();
      return launch;
    }
    recordPosition(body){
      const trail=this.trails.at(-1),points=trail.points,end=points.at(-1);
      const dx=body.x-end.x,dy=body.y-end.y;
      if(dx===0&&dy===0)return;
      // Extend the straight stroke in place. A slide at a wall adds a real corner.
      const before=points.at(-2);
      if(before&&Math.abs((end.x-before.x)*dy-(end.y-before.y)*dx)<1e-6&&
        (end.x-before.x)*dx+(end.y-before.y)*dy>0){
        end.x=body.x;end.y=body.y;
      }else points.push({x:body.x,y:body.y});
      trail.lastMove=this.time;
    }
    opacity(trail){return 1-smooth((this.time-trail.lastMove-trailHold)/trailFade);}
    get drive(){
      const t=this.age;
      const burst=peakSpeed*smooth((t-riseStart)/(riseEnd-riseStart))*(1-smooth((t-fallStart)/(fallEnd-fallStart)));
      const speed=this.multiplier*burst;
      return {x:this.x*speed,y:this.y*speed};
    }
    weights(){return weightsAt(this.age);}
  }
  // Body compression, shoulder drive and opposing feet are sampled in the
  // same pose as the running skeleton, including the first recovery stride.
  function actionPose(p,dash,brace,exposure,side){
    const bank=brace*(1-exposure),g=p.gesture;
    g.drop+=.40*bank;g.shift+=side*.32*bank;g.shoulder+=side*1.1*bank;
    g.twist+=side*.78*bank;g.roll+=side*.13*bank;
    p.lungeX=0;p.lungeY=0;p.tuck=0;
    if(dash.age>=.355)return p;
    // Let the previous landing settle across a redirected launch.
    if(dash.previous)applyBurst(p,dash.previous,weightsAt(dash.previous.age+dash.age),1-smooth(dash.age/.06));
    applyBurst(p,dash,dash.weights(),1);
    // Keep the drawn weapon on its sightline as the legs take the impulse.
    p.tuck*=1-p.ready;
    return p;
  }
  function applyBurst(p,direction,weights,blend){
    const load=weights.load*blend,fly=weights.fly*blend,land=weights.land*blend;
    const g=p.gesture,pin=direction.side;
    g.drop+=1.02*load+.80*land;
    g.shift+=pin*(.65*load-.44*fly+.38*land);
    g.shoulder+=pin*(3.6*fly-2.2*land);
    g.twist+=pin*(1.04*fly-.64*land);
    g.roll+=pin*(.22*fly-.075*land);
    const twist=Math.atan2(direction.x,-direction.y)-p.worldYaw;
    const dx=Math.sin(twist),dy=-Math.cos(twist);
    // The shoulders travel ahead of the belt during extension and settle
    // behind it on reception, even when the dash crosses the facing direction.
    const pitch=9.4*fly-3.6*load-3.4*land;
    p.lungeX+=dx*pitch;p.lungeY+=dy*pitch;p.tuck=Math.min(1,p.tuck+load*.78+fly*.91+land*.52);
    for(let i=0;i<2;i++){
      const sign=i===0?-1:1,lead=sign===pin?1:-1,f=p.feet[i],h=i?'Right':'Left';
      const extension=lead>0?14:-25;
      f[0]+=fly*(sign*6+dx*extension-f[0]);
      f[1]+=fly*(dy*extension-f[1]);
      f[3]+=fly*((lead>0?.50:.90)-f[3]);
      g['arm'+h]+=-lead*56*fly+lead*21*land;
      g['elbow'+h]+=16*load+13*fly;
    }
  }
  return {Dash,actionPose};
})();






/* Orthographic skeleton. X and Y are on the floor, Z is height.
   A hinge angle can change while both manufactured link lengths stay fixed. */
const TrialRig = (() => {
  const clamp=(n,lo=0,hi=1)=>Math.max(lo,Math.min(hi,n));
  const add=(a,b)=>a.map((v,i)=>v+b[i]);
  const mix=(a,b,t)=>a.map((v,i)=>v+(b[i]-v)*t);
  const rotate=(a,t)=>[a[0]*Math.cos(t)-a[1]*Math.sin(t),a[0]*Math.sin(t)+a[1]*Math.cos(t)];
  const attach=(base,offset,yaw)=>add(base,rotate(offset,yaw));
  const dot=(a,b)=>a.reduce((total,x,i)=>total+x*b[i],0);
  const norm=a=>Math.hypot(...a);
  const lengths=[20.8,19.8];
  function hinge(top,end,side,lateral,kneeDrive,forwardRun){
    const vector=end.map((x,i)=>x-top[i]),distance=norm(vector);
    const axis=vector.map(x=>x/distance);
    // The knee travels over the boot in a sprint. Banking and side steps
    // use the wider flexion plane of the outside bearing.
    const open=.34-.16*lateral+.47*kneeDrive;
    const kneePlane=open+forwardRun*(.09+.09*kneeDrive-open);
    const pole=[side*kneePlane,-1,.04],along=dot(pole,axis);
    const across=pole.map((x,i)=>x-axis[i]*along),width=norm(across);
    const a=lengths[0],b=lengths[1];
    const x=(a*a-b*b+distance*distance)/(2*distance),y=Math.sqrt(Math.max(0,a*a-x*x));
    return top.map((v,i)=>v+axis[i]*x+across[i]*y/width);
  }
  function arm(side,shoulder,s,g){
    const suffix=side<0?'Left':'Right', aim=side===1?s.ready:0;
    const free=TrialEquipment.windowWeight(s.carryPhase||0,.53,.96);
    const carry=side===1?.49+.51*free:1, radians=TrialLocomotion.degrees;
    const pitch=(-.10+g['arm'+suffix]*radians*carry)*(1-aim)+.03*aim;
    const folded=g['elbow'+suffix]*radians;
    const flex=(.40*(1-s.move)+folded*(side===1?.73+.27*free:1)+.26*g['open'+suffix])*(1-aim)+1.08*aim;
    const open=g['open'+suffix], outside=Math.max(0,-side*g.balanceArm);
    const ax=side*(2.45+(2.9*open+outside*.72)*(1-.82*aim));
    const bx=side*(1.9+1.6*open+.24*outside)*(1-.70*aim);
    const shoulderRun=Math.sqrt(10.4**2-ax**2), foreRun=Math.sqrt(10.0**2-bx**2);
    const elbow=[shoulder[0]+ax,shoulder[1]-shoulderRun*Math.sin(pitch)];
    const wrist=[elbow[0]+bx,elbow[1]-foreRun*Math.sin(pitch+flex)+aim*s.shot*1.2];
    return {shoulder,elbow,wrist,open};
  }
  function core(s){
    const g=s.gesture, load=Math.max(g.loadLeft,g.loadRight);
    const reach=(g.reachRight-g.reachLeft)*.5;
    const pelvisYaw=-reach*(.10+.055*s.run)-g.twist*.075;
    const twoHanded=s.twoHanded??Number(Boolean(TrialEquipment.profiles[s.item||'rifle'].support));
    const carried=1-TrialEquipment.windowWeight(s.carryPhase||0,0,.4);
    // In the overhead projection a forward right arm leads with a negative shoulder yaw.
    // Read the same contact-timed keys as the arms so a cut or reversal cannot lose phase.
    const armSwing=(g.armLeft-g.armRight)*.5*TrialLocomotion.degrees;
    const torsion=armSwing*(.35+.14*s.run)*(1-.9*s.ready)*(1-.52*twoHanded*carried);
    const rifleStance=twoHanded*.24*carried;
    const throwingTurn=(s.sport?.twist||0)*(.62-.25*s.ready);
    const chestYaw=s.twist+torsion+g.twist*.17*(1-s.ready)+rifleStance+throwingTurn;
    const roll=clamp(g.roll+.24*g.cutLean,-.49,.49);
    const across=Math.sin(roll),breadth=Math.cos(roll);
    const hip=[s.support*(2.05-.40*s.run-.75*s.forwardRun)+g.belt*.55+g.shift*1.95,
      3.1+load*.65+g.drop*2.4];
    // Compress on contact, then carry shoulders and helmet forward as
    // the loaded leg extends. Both remain attached to the pelvic frame.
    const drivePitch=s.forwardRun*(1.15+.95*load);
    const kick=(s.shot||0)*(1.5-.65*twoHanded);
    const chest=[hip[0]+across*10.8+(s.lungeX||0),hip[1]+(s.lungeY||0)+kick-2.7-s.move*(.48+1.05*s.run)-drivePitch+1.3*g.drop];
    const head=attach(chest,[across*5.4,-1.9-.48*s.run+.4*g.drop],s.twist+(chestYaw-s.twist)*.72);
    const arms=[-1,1].map(side=>{
      const shoulder=rotate([side*11.7*breadth,-2.15-side*g.shoulder*.50],chestYaw-s.twist);
      const a=arm(side,shoulder,s,g);
      return {...a,shoulder:attach(chest,a.shoulder,s.twist),elbow:attach(chest,a.elbow,s.twist),wrist:attach(chest,a.wrist,s.twist)};
    });
    const grip=arms[1].wrist,weaponAngle=s.twist+(1-s.ready)*(.17+.16*s.run+reach*.08+g.twist*.07);
    const body={hip,chest,head,arms,pelvisYaw,chestYaw,grip,weaponAngle,load,roll,breadth};
    return Object.assign(body,TrialEquipment.place(s,body));
  }
  function solve(s){
    const r=core(s);
    Handling.apply(r,s);
    // Let each glove leave its grip before the two arms open into a marking stance.
    const guard=(s.guard||0)*r.release*(1-(s.sport?.weight||0));
    if(guard>0){
      for(const [i,a] of r.arms.entries()){
        const side=i*2-1;
        // Keep the elbows in front of the shoulder line and turn the forearms
        // back towards the lane. The leading glove opens a little on a sidestep.
        const lead=side*s.drive[0]*s.move;
        const elbow=attach(a.shoulder,[side*(5.9+.5*lead),-4.9-.5*lead],r.chestYaw);
        const wrist=attach(elbow,[side*(-2.6+.7*lead),-7-.6*lead],r.chestYaw);
        a.elbow=mix(a.elbow,elbow,guard);a.wrist=mix(a.wrist,wrist,guard);
      }
    }
    // A sliding shoulder plate follows the solved upper arm, including a hand fixed to a grip.
    // Project on the forward axis instead of taking an angle from a foreshortened bone.
    const forward=[Math.sin(r.chestYaw),-Math.cos(r.chestYaw)];
    for(const [i,a] of r.arms.entries()){
      const side=i*2-1;
      const reach=(a.elbow[0]-a.shoulder[0])*forward[0]+(a.elbow[1]-a.shoulder[1])*forward[1];
      a.plateYaw=r.chestYaw-side*.52*clamp(reach/10.4,-1,1);
      // A foreshortened forearm has little visible direction. Keep the knuckles in the
      // running pose until that direction reads; a planted palm takes its angle from the grip.
      const dx=a.wrist[0]-a.elbow[0],dy=a.wrist[1]-a.elbow[1];
      const length=Math.hypot(dx,dy),across=-forward[1]*dx+forward[0]*dy;
      const ahead=forward[0]*dx+forward[1]*dy;
      const free=r.chestYaw+(.95*across+side*(.72*(length-ahead)+.48))/(length+2);
      // The carry arc already supplies an unwrapped heading from the grip to the harness.
      const gripAngle=r.weaponAngle+(i===0?.85:-.12);
      const held=i===0?r.supportWeight:1-r.release;
      a.handYaw=free+held*(gripAngle-free);
    }
    const across=clamp((Math.abs(s.drive[0])-.35)/.48);
    const lateral=across*across*(3-2*across)*s.move;
    const legs=s.feet.map((foot,i)=>{
      const side=i*2-1;
      const hip=attach(r.hip,[side*9.15,1.1],r.pelvisYaw);
      const ankle=attach(foot.slice(0,2),[side*3.3,1.75],foot[2]);
      return {side,hip,ankle,foot,z:2.1+foot[3]*(4.7+6.8*s.run)*(1-.32*lateral)};
    });
    // Both hips share one height. At extreme reach the pelvis settles a
    // little before a rail can ever stretch to reach a planted boot.
    // Leave enough flexion for the knee to carry the passing pose.
    // A nearly straight link changes projected angle too fast at full reach.
    let height=38.2-1.05*s.run-r.load*(2.55+.90*s.run)-s.gesture.drop*4.4;
    for(const l of legs){
      const xy=Math.hypot(l.hip[0]-l.ankle[0],l.hip[1]-l.ankle[1]);
      const ceiling=l.z+Math.sqrt(Math.max(1,(lengths[0]+lengths[1]-1.3)**2-xy*xy));
      const overlap=Math.max(0,1.8-Math.abs(ceiling-height));
      height=Math.min(height,ceiling)-overlap*overlap/7.2;
    }
    for(const l of legs){
      l.top=[...l.hip,height];l.end=[...l.ankle,l.z];const sideName=l.side<0?'Left':'Right';
      const drive=s.gesture['drive'+sideName]+s.gesture['plant'+sideName]*.55+Math.max(0,-l.side*s.gesture.outsideKnee);
      l.knee=hinge(l.top,l.end,l.side,lateral,drive,s.forwardRun);
      const u=l.top.map((v,i)=>v-l.knee[i]),v=l.end.map((n,i)=>n-l.knee[i]);
      l.angle=Math.acos(clamp(dot(u,v)/(lengths[0]*lengths[1]),-1,1));
      // A single-rod strut bridges the knee on its outer face. The two
      // pins are 14.75 and 4.5 units from the hinge. Their distance stays
      // between 10.25 and 19.25 at every angle, inside the working stroke.
      const normal=[u[1]*v[2]-u[2]*v[1],u[2]*v[0]-u[0]*v[2],u[0]*v[1]-u[1]*v[0]];
      const outward=normal.map(x=>x*Math.sign(normal[0])*l.side*(3.25/norm(normal)));
      const pivot=add(l.knee,outward);
      const base=add(pivot,u.map(x=>x*14.75/lengths[0]));
      const pin=add(pivot,v.map(x=>x*4.5/lengths[1]));
      const axis=pin.map((x,i)=>x-base[i]),distance=norm(axis);
      l.strut={base,pin,length:distance,gland:base.map((x,i)=>x+axis[i]*9.95/distance)};

    }
    return {...r,legs,height};
  }
  return {core,solve,lengths};
})();


class ChallengerUniforms {
  // The original uses the renderer's own materials, including its ivory shoulder plates.
  static presets = new Map([
    ['original', {label:'Bleu-gris d’origine', colors:null}],
    ['graphite', {label:'Graphite', colors:{helmet:'#27262f',shell:'#bd884d',cloth:'#51515c',clothDark:'#383642',stripe:'#efa94c'}}],
    ['ivory', {label:'Ivoire', colors:{helmet:'#e9e5d6',shell:'#c8c0ab',cloth:'#878c7d',clothDark:'#596459',stripe:'#a39171'}}],
    ['carmine', {label:'Carmin', colors:{helmet:'#b5283b',shell:'#ece2cb',cloth:'#bd474c',clothDark:'#79383e',stripe:'#ffbcaa'}}],
    ['coral', {label:'Corail', colors:{helmet:'#ffa99b',shell:'#ffc3af',cloth:'#bc5e57',clothDark:'#813e44',stripe:'#fff1d2'}}],
    ['tangerine', {label:'Mandarine', colors:{helmet:'#dc6919',shell:'#424954',cloth:'#ae6032',clothDark:'#754534',stripe:'#ffe0a6'}}],
    ['lemon', {label:'Citron', colors:{helmet:'#eeed55',shell:'#52615e',cloth:'#80835d',clothDark:'#565c49',stripe:'#777441'}}],
    ['lime', {label:'Anis', colors:{helmet:'#9cc747',shell:'#e0ecbc',cloth:'#648547',clothDark:'#475e45',stripe:'#eef6c9'}}],
    ['jade', {label:'Jade', colors:{helmet:'#258c60',shell:'#9ed9b7',cloth:'#459b73',clothDark:'#32684f',stripe:'#d9f1d0'}}],
    ['glacier', {label:'Glacier', colors:{helmet:'#86ddeb',shell:'#41647b',cloth:'#438eaa',clothDark:'#365e72',stripe:'#e1fbff'}}],
    ['cobalt', {label:'Cobalt', colors:{helmet:'#355cd0',shell:'#8eb7ce',cloth:'#587da9',clothDark:'#384c77',stripe:'#dce7ff'}}],
    ['amethyst', {label:'Améthyste', colors:{helmet:'#a381dd',shell:'#e0d9eb',cloth:'#8166a2',clothDark:'#50415e',stripe:'#f2e6ff'}}],
    ['plum', {label:'Prune', colors:{helmet:'#773577',shell:'#875875',cloth:'#ad8196',clothDark:'#693c58',stripe:'#ebc6d9'}}],
    ['fuchsia', {label:'Fuchsia', colors:{helmet:'#f054a6',shell:'#a24d73',cloth:'#bd5e91',clothDark:'#724361',stripe:'#ffe1e8'}}]
  ]);
  static storageKey='iron-live.ball-study.uniforms.v1';

  constructor(){
    this.teams=['original','coral'];
    try {
      const saved=JSON.parse(localStorage.getItem(ChallengerUniforms.storageKey));
      if(Array.isArray(saved)){
        this.teams=this.teams.map((fallback,i)=>ChallengerUniforms.presets.has(saved[i])?saved[i]:fallback);
      }
    } catch { /* Private previews can run without storage. */ }
  }
  get(team){
    return ChallengerUniforms.presets.get(this.teams[team]);
  }
  select(team,id){
    this.teams[team]=id;
    try { localStorage.setItem(ChallengerUniforms.storageKey,JSON.stringify(this.teams)); }
    catch { /* The active session still keeps its selection. */ }
  }
}


// The native worker receives one immutable snapshot for this actor. All curves and suit drawings above are shared with Stadium.
const angleDelta=(a,b)=>Math.atan2(Math.sin(a-b),Math.cos(a-b));
globalThis.createChallengerGeometry = function(drawingState, deferSockets = false) {
 let pending = null;
 const f=new Float32Array(drawingState),ids=['rifle','grenade','turret','pistol','drone','shield','parry','heal','boost','sniper'];
 const kinds=['carry','pass','deep','shot','clear'];
 const bounds={left:-100000,right:100000,top:-100000,bottom:100000};
 let impactPose=null,previousDose=1,healPulse=0;
 let motor,gear,dash,join,track,lastGesture=0,lastAge=2,lastTime=-1,lastX=0,lastY=0,guardWeight=0;
 const advance = function(){
 pending=null;
 const t=f[0],x=f[1]/.045,y=-f[2]/.045,face=Math.atan2(f[5],f[6]),yawAim=Math.atan2(f[7],f[8]),gearId=ids[f[9]|0];
 if(!motor||t<lastTime||Math.hypot(x-lastX,y-lastY)>110){motor=new TrialMotion.Motor(x,y,face,bounds);gear=new TrialEquipment.Carry(gearId);dash=new CombatDash.Dash();guardWeight=0;lastTime=t;}
 const dt=Math.max(.0001,Math.min(.10,t-lastTime)),steps=Math.max(1,Math.ceil(dt*120)),mx=f[3],my=-f[4];
 for(let i=1;i<=steps;i++){
 const h=dt/steps;gear.item=gearId;
 // The validated guard pose frees both hands through the normal shoulder-to-back carry arc.
 guardWeight=Math.max(0,Math.min(1,guardWeight+(f[14]?1:-1)*8*h));
 gear.update(f[14]?1:f[11]||f[12]||f[20]||f[27]<.15?0:Math.min(1,Math.hypot(mx,my)),h);
 motor.update({x:mx,y:my,aim:!!(f[12]||f[14]||f[20]),aimHeading:yawAim,holdFacing:!!(f[12]||f[14]),facingHeading:face,fire:f[27]<.13,lowered:!!f[14],boost:f[24],constrain:b=>{b.x=x;b.y=y;}},h,bounds);}
 const dose=Math.abs(f[13])-1;
 healPulse=dose<previousDose?1:Math.max(0,healPulse-dt*3);
 previousDose=dose;
 const preparePose=()=>{
 const pose=motor.pose(Math.exp(-f[27]*29)*.7);
 Object.assign(pose,{worldYaw:motor.yaw,bodyYaw:motor.yaw,item:gearId,twoHanded:gear.twoHanded,carryPhase:gear.phase,actionAge:f[27],action:CapacityPoses.sample(gearId,f[27]),guard:guardWeight,braced:f[20],healMount:f[23],healing:!!f[23],thrust:f[24],dose,healPulse,reserve:f[25],flash:Math.max(0,1-f[27]/.075),teamCloth:ChallengerUniforms.presets.get(f[10]?'coral':'original').colors});
 dash.age=f[11]?f[28]:9;dash.x=mx;dash.y=my;CombatDash.actionPose(pose,dash,f[20],0,1);
 return pose;
 };
 let gesture=kinds[f[16]|0],age=f[17],held=!!f[15];
 if(f[16]===0&&age<.19)gesture=f[21]?'pickup':'catch';
 const fresh=lastGesture!==f[16]||age+.001<lastAge;
 if(fresh||!track){const course=Math.hypot(motor.vx,motor.vy)>3?Math.atan2(motor.vx,-motor.vy):face;track=PassMotion.track(course,Math.atan2(f[18],f[19]));}
 const dir=PassMotion.relative(track,motor.yaw);lastGesture=f[16];lastAge=age;
 lastTime=t;lastX=x;lastY=y;
 if(f[26]>0){f[39]=t;f[40]=-1;return;}
 const resolve=()=>{
 const pose=preparePose();
 pose.sport=Handling.state(gesture,age,held||gesture!=='carry',f[22],dir);
 pose.sport.held&&=held;pose.sport.possessed&&=held;
 if(!pose.sport.pass)pose.gesture.shoulder+=1.75*pose.sport.twist;
 if(pose.run>.1)pose.gesture.armLeft*=1-.28*pose.sport.weight*pose.run;
 if(f[26]>0){
  f[39]=t;f[40]=-1;lastTime=t;lastX=x;lastY=y;return;
 }
 const rig=TrialRig.core(pose);
 Handling.apply(rig,pose);
 const drawn=rig;
 const socket=rig.ball?TrialMotion.rotate(rig.ball.x,rig.ball.y,motor.yaw):[0,0];f[32]=socket[0]*.0369;f[33]=-socket[1]*.0369;
 // The shot and its pressure front share the barrel on this completed drawing.
 const outlet=gearId==="turret"||gearId==="drone"?drawn.grip:drawn.muzzle;
 const barrel=TrialMotion.rotate(outlet[0],outlet[1],motor.yaw),axis=motor.yaw+rig.weaponAngle;
 f[34]=barrel[0]*.0369;f[35]=-barrel[1]*.0369;f[36]=Math.sin(axis);f[37]=Math.cos(axis);
 f[39]=t;f[40]=gear.available&&!f[14]&&!f[20]?f[9]:-1;lastTime=t;lastX=x;lastY=y;
 };
 if(deferSockets)pending=resolve;else resolve();
 };
 advance.resolve=()=>{if(pending){pending();pending=null;}};
 return advance;
};
