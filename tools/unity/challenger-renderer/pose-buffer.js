/* One simulation pose crosses to the drawing worker without serialising JS objects.
   The two snapshots keep the motion of planted soles in court coordinates. */
globalThis.ChallengerPoseBuffer=(()=>{
    const scalar=['forwardRun','stride','run','move','support','brake','rebound','braceSide','bank','twist','ready'];
    const stride=96,gesture=TrialLocomotion.fields,soleAt=9+scalar.length+gesture.length;
    const mix=(a,b,t)=>a+(b-a)*t;
    const turn=(a,b,t)=>a+Math.atan2(Math.sin(b-a),Math.cos(b-a))*t;
    function write(motor,frames) {
        frames.copyWithin(0,stride,stride*2);
        const at=stride,p=motor.pose();
        frames.set([1,motor.x,motor.y,motor.yaw,p.drive[0],p.drive[1],p.impact[0],p.impact[1],0],at);
        let cursor=at+9;
        for(const key of scalar)frames[cursor++]=p[key];
        for(const key of gesture)frames[cursor++]=p.gesture[key];
        for(const f of motor.feet.feet){
            frames.set([f.x,f.y,f.yaw,f.lift,Number(!!f.anchor),f.anchor?.x||0,f.anchor?.y||0],cursor);cursor+=7;
        }
        if(!frames[0])frames.copyWithin(0,stride,stride*2);
    }
    function read(frames,t,shot) {
        const a=0,b=stride;
        const blend=(key)=>mix(frames[a+key],frames[b+key],t);
        const x=blend(1),y=blend(2),yaw=turn(frames[3],frames[b+3],t);
        const p={shot,gesture:{},drive:[blend(4),blend(5)],impact:[blend(6),blend(7)],feet:[]};
        let index=9;
        for(const key of scalar){p[key]=key==='twist'?turn(frames[index],frames[b+index],t):blend(index);index++;}
        for(const key of gesture)p.gesture[key]=blend(index++);
        for(let i=0;i<2;i++){
            const k=soleAt+i*7,heading=turn(frames[k+2],frames[b+k+2],t);
            const planted=frames[k+4]&&frames[b+k+4]&&frames[k+5]===frames[b+k+5]&&frames[k+6]===frames[b+k+6];
            const sx=planted?frames[k+5]-TrialMotion.forefootOffset*Math.sin(heading):blend(k);
            const sy=planted?frames[k+6]+TrialMotion.forefootOffset*Math.cos(heading):blend(k+1);
            const local=TrialMotion.rotate((sx-x)/TrialMotion.scale,(sy-y)/TrialMotion.scale,-yaw);
            p.feet.push([local[0],local[1],heading-yaw,blend(k+3)]);
        }
        return {pose:p,yaw};
    }
    return {read,write};
})();
