// The native worker receives one immutable snapshot for this actor. All curves and suit drawings above are shared with Stadium.
const angleDelta=(a,b)=>Math.atan2(Math.sin(a-b),Math.cos(a-b));
(()=>{
 const f=new Float32Array(drawingState),ids=['rifle','grenade','turret','pistol','drone','shield','parry','heal','boost','sniper'];
 const kinds=['carry','pass','deep','shot','clear'];
 const bounds={left:-100000,right:100000,top:-100000,bottom:100000};
 let motor,gear,dash,join,track,lastGesture=0,lastAge=2,lastTime=-1,lastX=0,lastY=0;
 const athlete={get x(){return motor.x;},get y(){return motor.y;},get motor(){return motor;},world(point){const shift=Handling.rotate(point[0]*TrialMotion.scale,point[1]*TrialMotion.scale,motor.yaw);return {x:this.x+shift[0],y:this.y+shift[1]};}};
 const colors=new Map([['none',0]]);
 function rgba(s){if(colors.has(s))return colors.get(s);let value;if(s[0]==='#'){const alpha=s.length===9?parseInt(s.slice(7),16):255;value=(alpha*16777216+parseInt(s.slice(1,7),16))>>>0;}else{const [r,g,b]=s.match(/\d+/g).map(Number);value=(0xff000000+r*65536+g*256+b)>>>0;}colors.set(s,value);return value;}
 function ink(p){putInk(p.d,rgba(p.fill),rgba(p.stroke),p.width,p.x,p.y,p.rotation,p.scale,p.widthScale,p.dynamic);}
 if(typeof putFoldedContour==='function')ink.foldedContour=(points,fill,edge,width,at,yaw,scale,side,dx,dy,passing,toe,heel)=>
   putFoldedContour(points.buffer,rgba(fill),rgba(edge),width,at[0],at[1],yaw,scale,side,dx,dy,passing,toe,heel);
 globalThis.drawChallenger=function(){
 const t=f[0],x=f[1]/.045,y=-f[2]/.045,face=Math.atan2(f[5],f[6]),yawAim=Math.atan2(f[7],f[8]),gearId=ids[f[9]|0];
 if(!motor||t<lastTime||Math.hypot(x-lastX,y-lastY)>110){motor=new TrialMotion.Motor(x,y,face,bounds);gear=new TrialEquipment.Carry(gearId);dash=new CombatDash.Dash();lastTime=t;}
 const dt=Math.max(.0001,Math.min(.10,t-lastTime)),steps=Math.max(1,Math.ceil(dt*120)),mx=f[3],my=-f[4];
 for(let i=1;i<=steps;i++){
 const h=dt/steps;gear.item=gearId;gear.update(f[11]||f[12]||f[14]||f[20]||f[27]<.15?0:Math.min(1,Math.hypot(mx,my)),h);
 motor.update({x:mx,y:my,aim:!!(f[12]||f[14]||f[20]),aimHeading:yawAim,holdFacing:!!(f[12]||f[14]),facingHeading:face,fire:f[27]<.13,lowered:!!f[14],boost:f[24],constrain:b=>{b.x=x;b.y=y;}},h,bounds);}
 const pose=motor.pose(Math.exp(-f[27]*29)*.7);
 Object.assign(pose,{worldYaw:motor.yaw,bodyYaw:motor.yaw,item:gearId,twoHanded:gear.twoHanded,carryPhase:gear.phase,actionAge:f[27],action:CapacityPoses.sample(gearId,f[27]),guard:f[14],braced:f[20],healMount:f[23],healing:!!f[23],thrust:f[24],dose:1,reserve:f[25],flash:Math.max(0,1-f[27]/.075),teamCloth:ChallengerUniforms.presets.get(f[10]?'coral':'original').colors});
 dash.age=f[11]?f[28]:9;dash.x=mx;dash.y=my;CombatDash.actionPose(pose,dash,f[20],0,1);
 let gesture=kinds[f[16]|0],age=f[17],held=!!f[15];
 if(f[16]===0&&age<.19)gesture=f[21]?'pickup':'catch';
 const fresh=lastGesture!==f[16]||age+.001<lastAge;
 if(fresh||!track){const course=Math.hypot(motor.vx,motor.vy)>3?Math.atan2(motor.vx,-motor.vy):face;track=PassMotion.track(course,Math.atan2(f[18],f[19]));}
 const dir=PassMotion.relative(track,motor.yaw);lastGesture=f[16];lastAge=age;
 pose.sport=Handling.state(gesture,age,held||gesture!=='carry',f[22],dir);
 pose.sport.held&&=held;pose.sport.possessed&&=held;
 if(!pose.sport.pass)pose.gesture.shoulder+=1.75*pose.sport.twist;
 if(pose.run>.1)pose.gesture.armLeft*=1-.28*pose.sport.weight*pose.run;
 beginInk(motor.yaw,f[26]);const rig=TrialRig.solve(pose);pose.solvedRig=rig;
 if(held&&f[16]===0&&age<Handling.joinFrames/Handling.hz&&rig.ball){
  if(fresh||!join)join=BallArt.contact(athlete,{x:f[29]/.045,y:-f[30]/.045,yaw:f[31],lift:0},!!f[21]);
  join.age=age;const joined=BallArt.intake(athlete,join,rig),local=BallArt.local(athlete,joined);
  pose.bodyLayerBall={...rig.ball,x:local[0],y:local[1],lift:joined.lift,yaw:joined.yaw-motor.yaw};
 }else join=null;
 TrialSoldier.draw(pose,ink,true);
 const socket=rig.ball?TrialMotion.rotate(rig.ball.x,rig.ball.y,motor.yaw):[0,0];f[32]=socket[0]*.0369;f[33]=-socket[1]*.0369;f[39]=t;lastTime=t;lastX=x;lastY=y;
 };
})();
