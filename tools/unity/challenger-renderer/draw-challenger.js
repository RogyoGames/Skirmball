/* Unity supplies the game state in metres and the same stick values as the rehearsal.
   The nine original authoring scripts are concatenated before this adapter. */
(() => {
    const frame = new Float32Array(drawingState), snapshots=new Float32Array(gaitPoses);
    const ids = ['rifle','sniper','grenade','turret','parry','pistol','drone','shield','heal','boost'];
    const metre = .045;
    const drawingMetres = .0369;
    const bounds = {left:-100000,right:100000,top:-100000,bottom:100000};
    const palette = new Map([['none',0]]);
    let body, carry, dash, clock, previousDash = 100, lastX, lastY, previousThrust=0;
    let brace = 0, exposure = 0, defeatedAt = null;
    function color(text) {
        if (palette.has(text)) return palette.get(text);
        let value;
        if (text.startsWith('#')) {
            const rgb = parseInt(text.slice(1,7),16);
            const alpha = text.length === 9 ? parseInt(text.slice(7,9),16) : 255;
            value = (alpha*0x1000000+rgb) >>> 0;
        } else {
            const rgb = text.match(/\d+/g).map(Number);
            value = (0xff000000+rgb[0]*65536+rgb[1]*256+rgb[2]) >>> 0;
        }
        palette.set(text,value);
        return value;
    }
    function ink(p) {
        putInk(p.d,color(p.fill),color(p.stroke),p.width,p.x,p.y,p.rotation,p.scale,p.widthScale,p.dynamic);
    }
    globalThis.drawChallenger = function() {
        const time=frame[0],x=frame[1]/metre,y=-frame[2]/metre;
        const face=Math.atan2(frame[7],frame[8]),gaze=frame[5];
        const item=ids[frame[13]|0], pressure=frame[9], firing=frame[10]>.5;
        const attached=frame[18]>.5, peeking=frame[19]>.5, boost=frame[23], alive=frame[25]>.5;
        if (!body || time<clock || Math.hypot(x-lastX,y-lastY)>120) {
            body=new TrialMotion.Motor(x,y,face,bounds);
            carry=new TrialEquipment.Carry(item);
            dash=new CombatDash.Dash();
            clock=time;lastX=x;lastY=y;
            brace=exposure=0;defeatedAt=null;previousDash=100;previousThrust=boost;
        }
        const dt=Math.max(0,Math.min(.10,time-clock)),sx=lastX,sy=lastY;
        const steps=Math.max(1,Math.round(dt*120)),step=dt/steps;
        const dashing=frame[14]<.33;
        const aimed=pressure>.12 && !['parry','shield','heal','boost','drone'].includes(item);
        let mx=frame[3],my=-frame[4];
        const strength=Math.hypot(mx,my);
        if ((aimed || firing) && strength>.79) { mx*=.79/strength;my*=.79/strength; }
        carry.item=item;
        if (frame[14]+.002<previousDash) {
            dash.previous=previousDash<.36?{x:dash.x,y:dash.y,age:previousDash,side:dash.side}:null;
            dash.side=frame[28] || ((frame[17]|0)%2?1:-1);
        }
        dash.age=frame[14];dash.x=frame[15];dash.y=-frame[16];
        if(dash.age>=.06)dash.previous=null;
        for(let i=1;i<=steps && step>0;i++) {
            const px=sx+(x-sx)*i/steps,py=sy+(y-sy)*i/steps;
            carry.update(attached||dashing?0:Math.hypot(mx,my),step);
            const travel=dashing?dash.drive:{x:(x-sx)/Math.max(dt,.00001),y:(y-sy)/Math.max(dt,.00001)};
            const dx=travel.x,dy=travel.y;
            let ix=mx,iy=my;
            if(dashing||attached){const speed=Math.hypot(dx,dy),amount=Math.min(.83,speed/120);ix=speed?dx*amount/speed:0;iy=speed?dy*amount/speed:0;}
            const input={x:ix,y:iy,aim:aimed||attached,aimHeading:gaze,holdFacing:aimed&&!attached,
                facingHeading:attached?face:null,lowered:attached&&!peeking,fire:firing&&carry.available&&(!attached||peeking),boost:previousThrust,
                constrain:b=>{b.x=px;b.y=py;if(frame[30])b.vx=0;if(frame[31])b.vy=0;}};
            if(dashing||attached)input.drive=travel;
            if(!snapshots[0])body.update(input,step,bounds);
        }
        const age=frame[12],energy=item==='rifle'?.82:item==='pistol'?.65:item==='sniper'?1:item==='grenade'?.68:0;
        const recoil=frame[6];
        const live=snapshots[0]?ChallengerPoseBuffer.read(snapshots,snapshots[192],recoil):null;
        const p=live?live.pose:body.pose(recoil), yaw=live?live.yaw:body.yaw;
        brace+=(Number(attached)-brace)*(1-Math.exp(-dt*13));
        exposure+=((attached?frame[29]:0)-exposure)*(1-Math.exp(-dt*22));
        p.braced=brace*(1-exposure);p.item=item;p.carryPhase=live?frame[11]:carry.phase;p.twoHanded=carry.twoHanded;
        p.healing=frame[20]>0;p.healMount=frame[20];p.dose=frame[21];p.healPulse=frame[22];p.thrust=boost;
        p.flash=energy?Math.max(0,1-age/.088):0;p.worldYaw=yaw;p.actionAge=age;p.action=CapacityPoses.sample(item,age);
        if(item==='parry'){p.action=p.action.map(value=>value*frame[24]);p.action[3]=frame[24];p.reserve=frame[27];}
        CombatDash.actionPose(p,dash,brace,exposure,frame[26]||1);
        if(alive)defeatedAt=null;else if(defeatedAt===null)defeatedAt=time;
        const collapse=alive?0:1-(1-Math.min(1,(time-defeatedAt)/.4))**3;
        beginInk(yaw,collapse);
        const result=TrialSoldier.draw(p,ink,true);
        const sockets=[result.grip,result.muzzle];
        for(let i=0;i<2;i++){
            const [dx,dy]=TrialMotion.rotate(sockets[i][0],sockets[i][1],yaw);
            frame[32+i*2]=dx*drawingMetres;frame[33+i*2]=-dy*drawingMetres;
        }
        const direction=yaw+result.weaponAngle;
        frame[36]=Math.sin(direction);frame[37]=Math.cos(direction);frame[38]=yaw;frame[39]=time;frame[40]=frame[13];
        clock=time;lastX=x;lastY=y;previousDash=frame[14];previousThrust=boost;
    };
})();
