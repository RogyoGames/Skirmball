'use strict';
const RescueImpact=(()=>{
  const cuts=[
    {angle:.16,reach:1.55,width:.115,delay:0},
    {angle:1.32,reach:1.14,width:.082,delay:.008},
    {angle:2.24,reach:1.40,width:.092,delay:.019}
  ];
  function cutsAtImpact(c,t){
    for(const cut of cuts){
      const u=(t-cut.delay)/.135;
      if(u<0||u>=1)continue;
      const travel=1-(1-u)**1.62,collapse=1-Handling.ramp(u,.37,1);
      const tip=.77+cut.reach*travel;
      const length=(.48+cut.reach*.29)*collapse;
      const width=cut.width*(1-.80*u);
      c.globalAlpha=1-Handling.ramp(u,.73,1);
      for(const side of [0,Math.PI]){
        c.save();c.rotate(cut.angle+side);c.translate(tip,0);c.scale(length,width);
        c.fillStyle='#54341e';c.fill(cutShadow);
        c.fillStyle='#d57932';c.fill(cutFace);
        c.restore();
      }
    }
  }
  const cutShadow=new Path2D('M-1 .08 L-.62 -.70 -.44 -.68 -.31 -1.02 .025 -.42 -.03 .23 -.34 .35 -.48 .76 -.62 .57Z');
  const cutFace=new Path2D('M-.87 .03 L-.59 -.49 -.43 -.42 -.29 -.76 -.035 -.46 -.37 .06 -.49 .35Z');
  // Uneven spatters travel once, then sit on the resin as the fall continues.
  const spatters=[
    [-2.84,1.81,.092,.012],[-2.68,1.44,.051,.030],[-1.88,1.34,.073,.018],
    [-1.17,2.39,.068,.025],[-.98,1.85,.044,.032],[-.38,1.56,.092,.011],
    [.41,2.47,.085,.022],[.55,1.97,.048,.035],[1.35,1.57,.063,.017],
    [2.12,2.11,.080,.024],[2.25,1.60,.045,.036]
  ];
  const drop=new Path2D('M-1.14 .10 Q-.86 -.17 -.56 -.20 Q-.23 -.21 -.09 -.50 Q.32 -.86 .63 -.47 Q.86 -.33 .70 .10 Q.54 .51 .12 .44 Q-.12 .34 -.36 .44Z');
  const spot=new Path2D('M-1.02 .24 Q-.71 -.04 -.69 -.33 Q-.67 -.61 -.33 -.50 Q-.11 -.42 .02 -.65 Q.33 -.86 .55 -.56 Q.66 -.36 .86 -.27 Q1.06 -.05 .76 .12 Q.55 .19 .52 .41 Q.38 .72 -.04 .52 Q-.26 .38 -.40 .46 Q-.68 .55 -.69 .31Z');
  function burst(c,t,centre,m){
    if(t<0||t>=.30)return;
    const heading=m.angle-.43;
    if(t<.155){
      c.save();c.translate(centre.x,centre.y);c.rotate(heading);
      cutsAtImpact(c,t);c.restore();
    }
    for(const [angle,range,size,delay] of spatters){
      const age=t-delay;
      if(age<0)continue;
      const flight=.076+.025*range,progress=Math.min(1,age/flight);
      const travelled=1-(1-progress)**1.75;
      const radius=.49+(range-.49)*travelled;
      const a=angle+heading;
      const height=.15*Math.sin(Math.PI*progress);
      const x=m.hit.x+Math.cos(a)*radius,y=m.hit.y+Math.sin(a)*radius-height;
      const drying=Handling.ramp(age,flight+.026,flight+.126);
      if(drying>=1)continue;
      c.save();c.translate(x,y);c.rotate(a+.16*travelled);
      c.scale(size*(2.85-1.48*travelled),size*(.83+.24*travelled));c.globalAlpha=.91*(1-drying);
      if(progress<1){
        c.fillStyle='#b86429';c.fill(drop);
      }else{
        c.scale(1.05,1.34);c.fillStyle='#915325';c.fill(spot);
        if(size>.078){c.translate(1.08,-.53);c.scale(.34,.32);c.fill(spot);}
      }
      c.restore();
    }
  }
  // The cut-out shares the same slant and extrusion as the K.
  return burst;
})();
