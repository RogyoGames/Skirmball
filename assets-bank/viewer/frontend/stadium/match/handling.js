import {between} from './athlete.js';
import {BallModels} from './ball-models.js';
import {oval} from './court.js';
import {PassMotion} from './pass-motion.js';
import {BallFinishes, lowerShellShade} from './shell-finishes.js';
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

export {Handling};
