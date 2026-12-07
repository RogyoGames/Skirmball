/* Sample the original canvas at the same instants, pivots and world scale as the bank clips. */
(async () => {
    const rows = [];
    const paths = window.capturedPaths, recipes = new Map();
    function capture(c, operations) {
        return new Proxy(c, {
            set(target,key,value) {
                operations.push(['set',key,value]);
                target[key]=value;
                return true;
            },
            get(target,key) {
                const value=Reflect.get(target,key,target);
                if (typeof value !== 'function') return value;
                return (...args) => {
                    const path=paths.get(args[0]);
                    operations.push(path ? [key+'SVG',path] : [key,...args]);
                    return value.apply(target,args);
                };
            }
        });
    }
    async function frame(group, id, units, draw, native = false) {
        const canvas = document.createElement('canvas');
        const size = native ? units : Math.round(units * 0.045 * 128);
        canvas.width = canvas.height = size;
        const operations=[];
        const canvasContext=canvas.getContext('2d',{willReadFrequently:true});
        const c = native ? canvasContext : capture(canvasContext,operations);
        if (!native) {
            c.translate(size / 2, size / 2);
            c.scale(size / units, size / units);
        }
        draw(c);
        if (!native) {
            if (!recipes.has(group)) recipes.set(group,[]);
            recipes.get(group).push({id,size:[size,size],ops:operations});
        }
        const blob = await new Promise(resolve => canvas.toBlob(resolve));
        const response = await fetch('/web/'+group+'-'+id+'.png', {method:'POST', body:blob});
        if (!response.ok) throw Error('Failed to save '+id);
        rows.push({group,id});
    }
    for (const [id,radius,speed] of [['rifle',2.55,293],['pistol',4.7,255],['sniper',3.2,560],['turret',2.1,245],['drone',2.7,245],['reflection',3.4,275]]) {
        const ages = ['rifle','sniper'].includes(id) ? [.004,.012,.022,.035,.05,.067,.085,.12] : [.12];
        for (const [i,age] of ages.entries()) {
            await frame('ordnance',id+'-'+i,86,c=>ReviewInk.drawPlayerBolt(c,{x:0,y:0,age,item:id,vx:0,vy:-speed,radius}));
        }
    }
    for (const [kind,lifetime] of [['normal',.16],['critical',.18],['blocked',.14]]) {
        for (let i=0;i<10;i++) await frame('ordnance',kind+'-'+i,104,c=>ReviewInk.drawBoltContact(c,{
            kind,age:(i+.3)*lifetime/10,contactX:0,contactY:0,boltRadius:2.55,direction:-Math.PI/2,angle:0,lane:0
        }));
    }
    for (let i=0;i<42;i++) await frame('field','blast-'+i,156,c=>ArenaEffects.blast(c,{age:(i+.3)/60,x:0,y:0}));
    for (const [id,image] of [['pressure-front',ReviewInk.makePressureFront()],['muzzle-light',ReviewInk.makeMuzzleLight()]]) {
        await frame('ordnance',id,image.width,c=>c.drawImage(image,0,0),true);
    }
    for (const [group,frames] of recipes) {
        const commands=[], indices=new Map();
        const indexed=frames.map(({id,size,ops})=>({id,size,draw:ops.map(op=>{
            const key=JSON.stringify(op);
            if(!indices.has(key)){indices.set(key,commands.length);commands.push(op);}
            return indices.get(key);
        })}));
        const body=JSON.stringify({schema:1,backend:'cpu',textures:[],commands,frames:indexed});
        await fetch('/'+group+'-recipe.json',{method:'POST',body});
    }
    await fetch('/ordnance.json',{method:'POST',body:JSON.stringify(rows)});
    await fetch('/done',{method:'POST'});
})().catch(error=>fetch('/error',{method:'POST',body:String(error.stack||error)}));
