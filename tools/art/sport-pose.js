// The native worker receives one immutable snapshot for this actor. All curves and suit drawings above are shared with Stadium.
const angleDelta=(a,b)=>Math.atan2(Math.sin(a-b),Math.cos(a-b));
// @draw
(()=>{
// @geometry
globalThis.createChallengerGeometry = function(drawingState, deferSockets = false) {
 let pending = null;
// @end
 const f=new Float32Array(drawingState),ids=['rifle','grenade','turret','pistol','drone','shield','parry','heal','boost','sniper'];
 const kinds=['carry','pass','deep','shot','clear'];
 const bounds={left:-100000,right:100000,top:-100000,bottom:100000};
 let impactPose=null,previousDose=1,healPulse=0;
 let motor,gear,dash,join,track,lastGesture=0,lastAge=2,lastTime=-1,lastX=0,lastY=0,guardWeight=0;
// @draw
 let onStretcher=false;
 const athlete={get x(){return motor.x;},get y(){return motor.y;},get motor(){return motor;},world(point){const shift=Handling.rotate(point[0]*TrialMotion.scale,point[1]*TrialMotion.scale,motor.yaw);return {x:this.x+shift[0],y:this.y+shift[1]};}};
 const colors=new Map([['none',0]]);
 function rgba(s){const cached=colors.get(s);if(cached!==undefined)return cached;let value;if(s[0]==='#'){const alpha=s.length===9?parseInt(s.slice(7),16):255;value=(alpha*16777216+parseInt(s.slice(1,7),16))>>>0;}else{const [r,g,b]=s.match(/\d+/g).map(Number);value=(0xff000000+r*65536+g*256+b)>>>0;}colors.set(s,value);return value;}
 function placedPath(d,fill,stroke,width,x,y,rotation,scale,widthScale,dynamic){
   putInk(d,rgba(fill),rgba(stroke),width,x,y,rotation,scale,widthScale,dynamic);
 }
 function ink(p){placedPath(p.d,p.fill,p.stroke,p.width,p.x,p.y,p.rotation,p.scale,p.widthScale,p.dynamic);}
 ink.placedPath=placedPath;
 if(typeof putTaperedLinks==='function'){
   ink.taperedLink=(a,b,r,s,fill,edge,width,breadth)=>putTaperedLinks(rgba(fill),rgba(edge),width,breadth,
     a[0],a[1],r,b[0],b[1],s);
   ink.joinedLinks=(a,b,c,r,s,t,fill,breadth)=>putTaperedLinks(rgba(fill),0,0,breadth,
     a[0],a[1],r,b[0],b[1],s,c[0],c[1],t);
 }
 if(typeof putRigContour==='function'){
   ink.inkLine=(a,b,width,color,breadth)=>putRigContour(0,rgba(color),width,breadth,a[0],a[1],b[0],b[1]);
   ink.sleeve=(a,b,c,d,e,g,fill,edge,width,breadth)=>putRigContour(rgba(fill),rgba(edge),width,breadth,
     a[0],a[1],b[0],b[1],c[0],c[1],d[0],d[1],e[0],e[1],g[0],g[1]);
 }
 if(typeof putFoldedContour==='function')ink.foldedContour=(points,fill,edge,width,at,yaw,scale,side,dx,dy,passing,toe,heel)=>
   putFoldedContour(points.buffer,rgba(fill),rgba(edge),width,at[0],at[1],yaw,scale,side,dx,dy,passing,toe,heel);
// @end
// @draw
 globalThis.drawChallenger=function(){
 const t=f[0],face=Math.atan2(f[5],f[6]),yawAim=Math.atan2(f[7],f[8]),gearId=ids[f[9]|0];
 const transported=f[26]>0 && f[13]<0;
 // The stretcher translates the whole body. Its feet have no contact with the moving court.
 const keepAnchor=transported && motor && t>=lastTime;
 const x=keepAnchor?lastX:f[1]/.045, y=keepAnchor?lastY:-f[2]/.045;
 if(onStretcher && !transported){motor=null;}
 onStretcher=transported;
// @geometry
 const advance = function(){
 pending=null;
 const t=f[0],x=f[1]/.045,y=-f[2]/.045,face=Math.atan2(f[5],f[6]),yawAim=Math.atan2(f[7],f[8]),gearId=ids[f[9]|0];
// @end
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
// @geometry
 const preparePose=()=>{
// @end
 const pose=motor.pose(Math.exp(-f[27]*29)*.7);
 Object.assign(pose,{worldYaw:motor.yaw,bodyYaw:motor.yaw,item:gearId,twoHanded:gear.twoHanded,carryPhase:gear.phase,actionAge:f[27],action:CapacityPoses.sample(gearId,f[27]),guard:guardWeight,braced:f[20],healMount:f[23],healing:!!f[23],thrust:f[24],dose,healPulse,reserve:f[25],flash:Math.max(0,1-f[27]/.075),teamCloth:ChallengerUniforms.presets.get(f[10]?'coral':'original').colors});
 dash.age=f[11]?f[28]:9;dash.x=mx;dash.y=my;CombatDash.actionPose(pose,dash,f[20],0,1);
// @geometry
 return pose;
 };
// @end
 let gesture=kinds[f[16]|0],age=f[17],held=!!f[15];
 if(f[16]===0&&age<.19)gesture=f[21]?'pickup':'catch';
 const fresh=lastGesture!==f[16]||age+.001<lastAge;
 if(fresh||!track){const course=Math.hypot(motor.vx,motor.vy)>3?Math.atan2(motor.vx,-motor.vy):face;track=PassMotion.track(course,Math.atan2(f[18],f[19]));}
 const dir=PassMotion.relative(track,motor.yaw);lastGesture=f[16];lastAge=age;
// @geometry
 lastTime=t;lastX=x;lastY=y;
 if(f[26]>0){f[39]=t;f[40]=-1;return;}
 const resolve=()=>{
 const pose=preparePose();
// @end
 pose.sport=Handling.state(gesture,age,held||gesture!=='carry',f[22],dir);
 pose.sport.held&&=held;pose.sport.possessed&&=held;
 if(!pose.sport.pass)pose.gesture.shoulder+=1.75*pose.sport.twist;
 if(pose.run>.1)pose.gesture.armLeft*=1-.28*pose.sport.weight*pose.run;
 if(f[26]>0){
// @draw
  // Capture the last live gait, including the loaded foot and the active shoulder.
  if(!impactPose)impactPose={...pose,feet:pose.feet.map(foot=>foot.slice()),gesture:{...pose.gesture}};
  const delivery=f[13]<0, fallen={...(delivery?pose:impactPose),gesture:{...(delivery?pose:impactPose).gesture}};
  fallen.sport=Handling.state('carry',0,false);fallen.carryPhase=1;
  fallen.solvedRig=TrialRig.solve(fallen);fallen.solvedRig.holster=null;
  const age=f[26]-.001, drop=Handling.ramp(age,.045,.39);
  if(!delivery)RescueFall(fallen,drop);
  beginInk(delivery?(f[10]?-Math.PI/2:Math.PI/2):motor.yaw-2.18*Handling.ramp(age,.045,.335)-.09*Handling.ramp(age,.335,.39),0);
  FallenSoldier.draw(fallen,ink,false);
// @end
  f[39]=t;f[40]=-1;lastTime=t;lastX=x;lastY=y;return;
 }
// @draw
 impactPose=pose;
 beginInk(motor.yaw,0);const rig=TrialRig.solve(pose);pose.solvedRig=rig;
 if(held&&f[16]===0&&age<Handling.joinFrames/Handling.hz&&rig.ball){
  if(fresh||!join)join=BallArt.contact(athlete,{x:f[29]/.045,y:-f[30]/.045,yaw:f[31],lift:0},!!f[21]);
  join.age=age;const joined=BallArt.intake(athlete,join,rig),local=BallArt.local(athlete,joined);
  pose.bodyLayerBall={...rig.ball,x:local[0],y:local[1],lift:joined.lift,yaw:joined.yaw-motor.yaw};
 }else join=null;
 const drawn=TrialSoldier.draw(pose,ink,true);
// @geometry
 const rig=TrialRig.core(pose);
 Handling.apply(rig,pose);
 const drawn=rig;
// @end
 const socket=rig.ball?TrialMotion.rotate(rig.ball.x,rig.ball.y,motor.yaw):[0,0];f[32]=socket[0]*.0369;f[33]=-socket[1]*.0369;
 // The shot and its pressure front share the barrel on this completed drawing.
 const outlet=gearId==="turret"||gearId==="drone"?drawn.grip:drawn.muzzle;
 const barrel=TrialMotion.rotate(outlet[0],outlet[1],motor.yaw),axis=motor.yaw+rig.weaponAngle;
 f[34]=barrel[0]*.0369;f[35]=-barrel[1]*.0369;f[36]=Math.sin(axis);f[37]=Math.cos(axis);
 f[39]=t;f[40]=gear.available&&!f[14]&&!f[20]?f[9]:-1;lastTime=t;lastX=x;lastY=y;
// @geometry
 };
 if(deferSockets)pending=resolve;else resolve();
// @end
 };
// @draw
})();
// @geometry
 advance.resolve=()=>{if(pending){pending();pending=null;}};
 return advance;
};
// @end
