/* The artwork chooses its support shoe during the simulation step. Its pivot also
   governs the actual travel of the Challenger. Collision stays in the arena domain. */
(() => {
    const s=new Float32Array(gaitState), poses=new Float32Array(gaitPoses), metre=.045;
    const bounds={left:-100000,right:100000,top:-100000,bottom:100000};
    let motor;
    const collide=b=>{
        s[18]=b.x*metre;s[19]=-b.y*metre;
        constrainTravel();
        b.x=s[20]/metre;b.y=-s[21]/metre;
        if(Math.abs(s[18]-s[20])>.0001)b.vx=0;
        if(Math.abs(s[19]-s[21])>.0001)b.vy=0;
    };
    globalThis.moveChallenger=()=>{
        const x=s[1]/metre,y=-s[2]/metre,face=Math.atan2(s[3],s[4]);
        if(!motor||Math.hypot(motor.x-x,motor.y-y)>120)motor=new TrialMotion.Motor(x,y,face,bounds);
        motor.x=x;motor.y=y;
        const aim=s[9]>.5, covered=s[10]>.5, driven=s[13]>.5;
        let ix=s[5],iy=-s[6],drive=null;
        if(driven) {
            drive={x:s[14]/metre,y:-s[15]/metre};
            const speed=Math.hypot(drive.x,drive.y),amount=Math.min(.83,speed/120);
            ix=speed?drive.x*amount/speed:0;iy=speed?drive.y*amount/speed:0;
        }
        motor.update({x:ix,y:iy,aim:aim||covered,aimHeading:Math.atan2(s[7],s[8]),holdFacing:aim&&!covered,
            facingHeading:covered?s[16]:null,lowered:s[11]>.5,fire:s[12]>.5,drive,boost:s[17],constrain:collide},s[0],bounds);
        s[22]=Math.sin(motor.yaw);s[23]=Math.cos(motor.yaw);
        s[24]=motor.vx*metre;s[25]=-motor.vy*metre;
        ChallengerPoseBuffer.write(motor,poses);
        s[26]=motor.feet.transfer;s[27]=motor.bank;s[28]=motor.stride;
    };
})();
