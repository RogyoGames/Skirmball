import {between, angleDelta} from './athlete.js';
import {TrialMotion} from './challenger/motion.js';
import {BallFlight} from './flight.js';
import {Handling} from './handling.js';
// A single shell changes owner between the ground, the athlete's drawing and free flight.
const BallArt = (() => {
  function local(player,point){
    const scale=TrialMotion.scale;
    return Handling.rotate((point.x-player.x)/scale,(point.y-player.y)/scale,-player.motor.yaw);
  }
  function world(player,ball){
    return {...player.world([ball.x,ball.y]),yaw:player.motor.yaw+ball.yaw,lift:ball.lift};
  }
  function visible(ball){
    return {x:ball.x,y:BallFlight.screenY(ball.y,ball.z||0,ball.move,ball.profile),yaw:ball.yaw??-.85,lift:ball.lift??0};
  }
  function contact(player,from,pickup){
    const start=local(player,from);
    const guide=pickup?[start[0]*.52-8,-27-Math.max(0,start[0])*.48]:
      start[0]>Math.abs(start[1])?[6,-32]:start[1]>Math.abs(start[0])?[-28,8]:[-21,-19];
    return {from,start,guide,pickup,age:0};
  }
  function intake(player,join,rig){
    const u=Handling.clamp(join.age*Handling.hz/Handling.joinFrames),t=Handling.ease(u);
    const {from,start,pickup}=join,end=rig.ball;
    const ground=local(player,from),follow=Handling.ramp(u,0,.37);
    const begin=ground.map((v,k)=>Handling.mix(v,start[k],follow));
    const guide=[join.guide[0],pickup?Math.min(join.guide[1],rig.head[1]-24):join.guide[1]];
    const at=[end.x,end.y].map((n,k)=>(1-t)**2*begin[k]+2*(1-t)*t*guide[k]+t*t*n);
    const here=player.world(at);
    if(pickup)here.y-=3*TrialMotion.scale*Math.sin(Math.PI*u)**2;
    const delta=angleDelta(player.motor.yaw+end.yaw,from.yaw);
    return {...here,yaw:from.yaw+delta*t,lift:Handling.mix(from.lift,end.lift,t)};
  }
  function orientFlight(ball){
    const level=Handling.ramp(ball.age,0,.15);
    const axis=Math.atan2(ball.vy,ball.vx),turn=.5*angleDelta(2*axis,2*ball.start.yaw);
    const spin=ball.move==='shot'?-4.5:ball.move==='through'?-2.8:-1.9;
    ball.yaw=ball.start.yaw+turn*level+spin*ball.age;
    ball.lift=ball.start.lift*(1-level);
  }
  function draw(c,ball){
    c.save();c.translate(ball.x,ball.y);c.scale(TrialMotion.scale,TrialMotion.scale);
    Handling.drawBall(c,0,0,ball.yaw,ball.lift);c.restore();
  }
  return {local,world,visible,contact,intake,orientFlight,draw};
})();

export {BallArt};
