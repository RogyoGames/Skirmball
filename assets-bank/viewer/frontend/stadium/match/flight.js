import {Court} from './athlete.js';
// Floor coordinates drive gameplay. The overhead camera shows only a small fraction
// of altitude on the shell. The cast shadow carries the larger depth cue.
const BallFlight=(()=>{
  const rise={pass:195,through:248,shot:140};
  const catchHeight=18;
  const speedRange={pass:[350,1110],through:[310,1020],shot:[435,1460]};
  let profile='lifted';

  function charge(seconds){return Math.max(0,Math.min(1,seconds/.65));}
  function speed(move,power){
    if(move==='clear')return 525;
    const [slow,fast]=speedRange[move];
    return slow+(fast-slow)*power;
  }
  function range(move,power){
    if(move==='clear')return 175+305*power;
    return move==='shot'?240+330*power:82+244*power;
  }

  function parameters(move,start,end,duration,charge,flightProfile=profile){
    const dx=end.x-start.x,dy=end.y-start.y;
    const edgeX=dx>0?Court.right:Court.left,edgeY=dy>0?Court.bottom:Court.top;
    const fraction=Math.min(1,dx?(edgeX-start.x)/dx:Infinity,dy?(edgeY-start.y)/dy:Infinity);
    const arcTime=Math.max(.001,duration*Math.max(0,fraction));
    const distance=Math.hypot(dx,dy);
    if(flightProfile==='previous'){
      const peak=move==='clear'?17+45*charge:move==='through'?17+43*charge:move==='shot'?9+10*charge:8+distance*.035;
      return {peak,arcTime:duration,profile:flightProfile};
    }
    const length=distance*Math.max(0,fraction);
    // At full pace the floor distance still gives a through ball a readable
    // arc. Altitude changes the shadow, never the chosen speed or ground track.
    const loft=length*(move==='through'?.063:move==='pass'?.032:.015);
    const peak=move==='clear'?Math.min(17+45*charge,length*.17):
      Math.min(Math.max(rise[move]*arcTime*arcTime/8,loft),length*.095,30);
    return {peak:peak*(flightProfile==='lifted'?1.65:1),arcTime,profile:flightProfile};
  }
  function height(ball){
    const t=Math.max(0,Math.min(1,ball.age/ball.arcTime));
    return ball.peak*((ball.profile??profile)==='previous'?Math.sin(Math.PI*t)**2:4*t*(1-t));
  }
  function screenY(y,height,move,flightProfile=profile){
    // From overhead a directed pass stays on the stick bearing. Its cast
    // shadow separates on the way up and closes the gap on the way down.
    if((move==='through'||move==='clear')&&flightProfile!=='previous')return y;
    return y-height*(flightProfile==='previous'?.68:.16);
  }
  function shadow(ball){
    const z=ball.z||0;
    return (ball.profile??profile)==='previous'?{x:ball.x+1+z*.075,y:ball.y+2}:
      {x:ball.x+1+z*.24,y:ball.y+2+z*.48};
  }
  return {catchHeight,charge,speed,range,parameters,height,screenY,shadow,setProfile(value){profile=value;}};
})();

export {BallFlight};
