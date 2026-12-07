/* Record the approved Encounter, with its normal motor, carry and combat clocks.
   Screenshots come from the original Canvas painter, before replaying data in Unity. */
(async()=>{
    const post=async(file,body)=>{const response=await fetch('/'+file,{method:'POST',body});if(!response.ok)throw Error('Saving '+file);};
    const ids=['rifle','sniper','grenade','turret','parry','pistol','drone','shield','heal','boost'];
    const manifest=[];
    const canvas=document.createElement('canvas');canvas.width=canvas.height=576;
    const c=canvas.getContext('2d',{willReadFrequently:true});
    await post('pose-input-v2.json',JSON.stringify({input:2}));
    const step=1/120;
    const everyTick=Boolean(window.reviewEveryTick);
    const belts={rifle:['rifle','grenade','turret','drone','parry'],sniper:['sniper','heal','shield','boost','drone'],pistol:['pistol','turret','parry','grenade','heal']};
    async function record(id,route,ticks){
        const show=new CapacityShowcase(null);show.select(id);
        const g=show.game;
        if(route==='belt')g.equip(belts[id]);
        if(route==='cover')g.body=new TrialMotion.Motor(265,193,0,CombatArena.bounds);
        const inputRows=new Float32Array(ticks*33),gaitRows=new Float32Array(ticks*24);
        canvas.width=canvas.height=576;
        let cmd={},resolved={},carryDemand=0,blockedX=false,blockedY=false;
        const constrain=g.constrain;g.constrain=(body,x,y)=>{const dx=body.x,dy=body.y;constrain(body,x,y);blockedX=Math.abs(dx-body.x)>1e-8;blockedY=Math.abs(dy-body.y)>1e-8;};
        const update=g.update.bind(g);
        g.update=(command,dt)=>{cmd=command;update(command,dt);};
        const drive=g.body.update.bind(g.body);
        g.body.update=(input,dt,bounds)=>{resolved=input;drive(input,dt,bounds);};
        const carry=g.carry.update.bind(g.carry);g.carry.update=(amount,dt)=>{carryDemand=amount;carry(amount,dt);};
        const first=g.body.yaw;
        const key=id+'-'+route;
        const shots=[];
        let lastAction=-1;
        for(let i=0;i<ticks;i++){
            const t=i*step;
            if(i && route==='showcase')show.update(step);
            if(i && route==='movement'){
                const action={};
                if(i<45)action.y=-.44;
                else if(i<126)action.y=-1;
                else if(i<175){action.x=Math.sin((i-126)*.061);action.y=-Math.cos((i-126)*.061);}
                else if(i<211){action.x=-1;action.y=0;}
                else if(i<278){action.x=.75;action.y=.10;action.pressure=i<250?.52:1;action.rx=.89;action.ry=-.38;action.fire=i%18<8;}
                else if(i<343){action.x=i<305?1:i<325?-1:0;action.y=i>=325?1:0;action.dash=[280,286,300].includes(i);action.pressure=.55;action.fire=true;}
                g.update(action,step);
            }
            if(i && (route==='left-turn'||route==='right-turn')){
                const angle=(route==='left-turn'?-1:1)*i*step*3.4;
                g.update({x:Math.sin(angle),y:-Math.cos(angle)},step);
            }
            if(i && route==='belt'){
                const beat=i%68,slot=Math.floor(i/68)%5;
                g.update({x:.38,y:beat<32?-1:-.32,slot,pressure:beat>36&&beat<48?.68:0,rx:.24,ry:-.90,fire:beat===49},step);
            }
            if(i && route==='cover')g.update({cover:i===2,pressure:i>25&&i<77?.55:0,fire:i>104&&i<141,rx:.25,ry:-.7},step);
            const b=g.body,p=g.pose(),f=g.fight,m=f.modules, d=g.dash, item=g.item;
            const nativeId=ids.indexOf(item);
            const face=resolved.facingHeading??(i?b.yaw:first), gaze=resolved.aimHeading??b.yaw;
            const age=Number.isFinite(p.actionAge)?p.actionAge:100;
            const state=[t,b.x*.045,-b.y*.045,cmd.x||0,-(cmd.y||0),gaze,f.recoil,Math.sin(face),Math.cos(face),
                g.aim.level||f.tools.aiming?.5:0,Number(Boolean(cmd.fire)&&!CapacityCatalog.personal(item)&&item!=='drone'),g.carry.phase,age,nativeId,d.age,d.x,-d.y,d.count,
                Number(!!g.cover.face),Number(g.cover.exposed),m.heal.mount,m.heal.charge/60,m.heal.pulse,m.boost.thrust,m.parry.open,1,g.coverSide,m.parry.charge/m.parry.capacity,d.side,g.cover.peek,Number(blockedX),Number(blockedY)];
            const v=resolved.drive;
            const stance=resolved.facingHeading;
            gaitRows.set([t,b.x*.045,-b.y*.045,b.yaw,resolved.x||0,-(resolved.y||0),gaze,Number(Boolean(resolved.aim)),Number(stance!=null),stance||0,Number(Boolean(resolved.lowered)),Number(Boolean(resolved.fire)),Number(Boolean(v)),(v?.x||0)*.045,-(v?.y||0)*.045,resolved.boost||0,Number(blockedX),Number(blockedY),b.vx*.045,-b.vy*.045,b.feet.transfer,b.bank,b.stride,first],i*24);
            const actionNow=age<.008 && i-lastAction>=3;
            if(actionNow)lastAction=i;
            const sample=everyTick||i===0||i===ticks-1||i%12===5||actionNow;
            inputRows.set([sample?i:-1,...state],i*33);
            if(!sample)continue;
            c.setTransform(1,0,0,1,0,0);c.clearRect(0,0,canvas.width,canvas.height);c.translate(canvas.width/2,canvas.height/2);c.scale(128*.0369,128*.0369);c.rotate(b.yaw);
            TrialSoldier.paint(c,p);
            const file=key+'-'+i;
            await post('web/'+file+'.png',await new Promise(ok=>canvas.toBlob(ok)));
            const muzzle=g.muzzle();
            shots.push({frame:i,file,actionAge:age,carry:g.carry.phase,ready:b.ready,run:b.run,lock:!!g.aim.target,dash:d.count,
                direction:b.yaw,grip:[(muzzle.gripX-b.x)*.045,-(muzzle.gripY-b.y)*.045],
                muzzle:[(muzzle.x-b.x)*.045,-(muzzle.y-b.y)*.045],heading:muzzle.angle,demand:carryDemand});
        }
        await post(key+'.states',inputRows);await post(key+'.gait',gaitRows);
        manifest.push({key,id,route,ticks,shots});
    }
    for(const id of ids){await record(id,'showcase',192);await record(id,'movement',380);}
    await record('rifle','cover',175);
    if(everyTick){
        await record('rifle','left-turn',360);await record('rifle','right-turn',360);
        for(const id of Object.keys(belts))await record(id,'belt',360);
    }
    for(const [which,side] of [['defences',400],['turret',416],['drone',240]]){
        const key='fx-'+which, shots=[],ticks=116,rows=new Float32Array(ticks*33);
        canvas.width=canvas.height=side;
        for(let i=0;i<ticks;i++){
            const t=i/120, a=Math.min(1,t/.21),open=i<74?a:Math.max(0,1-(i-74)/35),kick=Math.max(0,1-Math.abs(i-54)/18);
            const state=new Float32Array(32);state[0]=t;
            c.setTransform(1,0,0,1,0,0);c.clearRect(0,0,side,side);c.translate(side/2,side/2);c.scale(128*.045,128*.045);
            if(which==='defences'){
                state.set([0,open,kick,.61,open*.95,kick,-.35,t*3],1);
                ArenaEffects.shield(c,{open,kick,impact:.61},{x:0,y:0});ArenaEffects.reflector(c,{open:open*.95,kick,impact:-.35},{x:0,y:0},t*3);
            }else if(which==='turret'){
                state.set([1,t,kick,t*2],1);ArenaEffects.turret(c,{x:0,y:0,age:t,flash:kick,angle:t*2});
            }else{
                state.set([2,t,kick,t*3,-t,Number(i>57)],1);ArenaEffects.drone(c,{x:0,y:0,age:t,flash:kick,angle:t*3,hullYaw:-t},i>57?'attack':'defend');
            }
            const sample=everyTick||i%4===2||i===115;rows.set([sample?i:-1,...state],i*33);
            if(sample){
                const file=key+'-'+i;await post('web/'+file+'.png',await new Promise(ok=>canvas.toBlob(ok)));
                shots.push({frame:i,file});
            }
        }
        await post(key+'.states',rows);manifest.push({key,id:which,route:'field',ticks,shots});
    }
    await post('cases.json',JSON.stringify(manifest));await post('done','');
})().catch(error=>fetch('/error',{method:'POST',body:error.stack||String(error)}));
