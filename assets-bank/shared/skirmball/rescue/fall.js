'use strict';
const RescueFall=(()=>{
 const {mix,ramp}=Handling;
 const blend=(a,b,t)=>a.map((v,i)=>mix(v,b[i]??v,t));
  const downAngles=[-2.55,2.38];
  function strut(leg){
    const {side,top,knee,end}=leg;
    function toward(a,b,d){const mag=Math.hypot(...a.map((v,i)=>v-b[i]))||1;return blend(a,b,Math.min(.95,d/mag));}
    const offset=[side*2.7,.45,.4],base=toward(knee,top,14.75),pin=toward(knee,end,4.5);
    leg.strut={base:base.map((v,i)=>v+offset[i]),pin:pin.map((v,i)=>v+offset[i]),gland:toward(base,pin,9.95).map((v,i)=>v+offset[i])};
  }
  function floorPose(p,drop){
    const r=p.solvedRig;
    const hipW=ramp(drop,0,.66), breastW=ramp(drop,.07,.76),headW=ramp(drop,.14,.86);
    const legW=ramp(drop,.03,.87),armW=ramp(drop,0,.82);
    const bend=Math.sin(Math.PI*drop);
    p.sport={...p.sport,held:false,possessed:false,palmCup:0,weight:0,tucked:0};
    r.hip=blend(r.hip,[1.8,2.4],hipW);r.chest=blend(r.chest,[-.6,-1.7],breastW);
    r.head=blend(r.head,[-4.0,-8.5],headW);r.head[0]-=bend*1.35;
    r.chestYaw=mix(r.chestYaw,-.36,breastW);r.pelvisYaw=mix(r.pelvisYaw,.39,hipW);
    r.roll=mix(r.roll,-.30,breastW);r.breadth=mix(r.breadth,.91,breastW);
    for(const [i,l] of r.legs.entries()){
      const side=l.side;
      const hip=[r.hip[0]+side*6.8,r.hip[1]+.7,4.6];
      const knee=i===0?[-9.6,6.6,8.2]:[9.9,7.1,7.7];
      const end=i===0?[-6.3,7.8,2.6]:[8.0,3.8,2.8];
      const foot=[end[0]-side*2.2,end[1]+1.1,downAngles[i],0];
      // The loaded boot keeps its contact through the initial buckle.
      const support=p.feet[0][3]<=p.feet[1][3]?0:1;
      const bootW=ramp(drop,i===support?.28:.12,.98);
      l.hip=blend(l.hip,hip,hipW);l.top=blend(l.top,hip,hipW);
      l.knee=blend(l.knee,knee,legW);l.knee[0]+=side*bend*(i===0?1.5:2.4);
      l.end=blend(l.end,end,bootW);l.foot=blend(l.foot,foot,bootW);
      const kick=i===1?Math.sin(Math.PI*ramp(drop,.36,.98)):0;
      l.foot[0]+=kick*2.7;l.end[0]+=kick*2.7;l.foot[2]+=kick*.55;l.ankle=l.end.slice(0,2);
      if(legW>0)strut(l);
    }
    const shoulders=[[-7.2,-3.5],[7.3,-5.8]],elbows=[[-10.5,-2.2],[11.3,.5]],wrists=[[-9.3,-7.4],[8.6,-6.8]];
    for(const [i,a] of r.arms.entries()){
      const side=i*2-1;
      a.shoulder=blend(a.shoulder,shoulders[i],breastW);a.elbow=blend(a.elbow,elbows[i],armW);
      a.wrist=blend(a.wrist,wrists[i],armW);a.elbow[0]+=side*bend*1.6;
      a.handYaw=mix(a.handYaw,i===0?.35:.98,armW);
      a.plateYaw=mix(a.plateYaw,r.chestYaw+side*.30,breastW);
    }
    p.twist=mix(p.twist,-.78,headW);p.prone=headW;
    return p;
  }
  return floorPose;
})();
