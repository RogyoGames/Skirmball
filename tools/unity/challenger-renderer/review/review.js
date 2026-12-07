const byId=id=>document.getElementById(id);
const names={rifle:'Fusil automatique',sniper:'Sniper',grenade:'Lance-grenades',turret:'Tourelle',parry:'Renvoyeur',pistol:'Pistolet',drone:'Ailier',shield:'Bouclier',heal:'Soin',boost:'Booster',cover:'Couvert',fx:'Effet'};
const cases={'left-turn':'virage continu à gauche','right-turn':'virage continu à droite',belt:'changements de capacité en mouvement',cover:'appui, sortie et retour',movement:'déplacements et dash',showcase:'prise en main et activation',defences:'bouclier et renvoi',turret:'déploiement et recul',drone:'ailerons et tir'};
const groups=new Map();
for(const frame of window.results.frames){
    if(!groups.has(frame.case))groups.set(frame.case,[]);
    groups.get(frame.case).push(frame);
}
const sequence=byId('sequence'),slider=byId('frame');
const sheets=new Map();
for(const key of groups.keys()){
    const cut=key.indexOf('-'),item=key.slice(0,cut),action=key.slice(cut+1);
    sequence.add(new Option((names[item]||item)+(action?' · '+(cases[action]||action):''),key));
}
function loadPair(key,group){
    const address=key+(group?'-'+group:'');
    if(!sheets.has(address)){
        const pair=Promise.all(['web','unity'].map(async side=>{
            const sheet=new Image();
            sheet.src=side+'/'+address+'.webp';
            await sheet.decode();
            return sheet;
        }));
        sheets.set(address,pair);
        if(sheets.size>3)sheets.delete(sheets.keys().next().value);
    }
    return sheets.get(address);
}
let requestNumber=0;
async function selectFrame(){
    const frames=groups.get(sequence.value);
    slider.max=frames.length-1;
    const frame=frames[Number(slider.value)];
    const key=sequence.value,index=Number(slider.value),token=++requestNumber;
    const [width,height,left,top,w,h,columns,groupSize]=window.results.dimensions[key];
    const group=Math.floor(index/groupSize),tile=index%groupSize;
    try{
        const pair=await loadPair(key,group);
        if(token!==requestNumber)return;
        for(const [which,side] of ['web','unity'].entries()){
            const surface=byId(side);
            if(surface.width!==width||surface.height!==height){surface.width=width;surface.height=height;}
            const context=surface.getContext('2d');
            context.clearRect(0,0,width,height);
            context.drawImage(pair[which],tile%columns*w,Math.floor(tile/columns)*h,w,h,left,top,w,h);
        }
        byId('time').textContent=(index+1)+' / '+frames.length;
        if(groupSize*(group+1)<frames.length)loadPair(key,group+1).catch(()=>{});
    }catch(error){
        if(token===requestNumber){stopPlayback();byId('metrics').textContent='Impossible de charger cette planche.';}
        return;
    }
    byId('metrics').textContent=(frame.equipped?names[frame.equipped]+' · ':'')+'Recouvrement de la silhouette '+(100*frame.iou).toFixed(2)+' % · Recouvrement pondéré par l’opacité '+(100*frame.alpha_iou).toFixed(2)+' %'+(frame.case.startsWith('fx-')?'':' · Écart du canon '+Number(frame.muzzle_px).toFixed(3)+' px');
}
const play=byId('play');
let timer,started,firstIndex,playSession=0;
function stopPlayback(){
    playSession++;
    cancelAnimationFrame(timer);
    play.setAttribute('aria-pressed','false');
    play.textContent='Lire';
}
async function scheduleNext(){
    const session=playSession,now=performance.now();
    const frames=groups.get(sequence.value);
    const next=(firstIndex+Math.floor((now-started)*120/1000))%frames.length;
    if(next!==Number(slider.value)){
        slider.value=next;
        await selectFrame();
        if(session!==playSession)return;
        const loadingTime=performance.now()-now;
        if(loadingTime>1000/30)started+=loadingTime;
    }
    timer=requestAnimationFrame(scheduleNext);
}
play.onclick=()=>{
    if(play.getAttribute('aria-pressed')==='true'){stopPlayback();return;}
    play.setAttribute('aria-pressed','true');play.textContent='Pause';started=performance.now();firstIndex=Number(slider.value);scheduleNext();
};
sequence.onchange=()=>{stopPlayback();slider.value=0;selectFrame();};
slider.oninput=()=>{stopPlayback();selectFrame();};selectFrame();
const capacity=byId('capacity');
for(const row of window.arenaReview.actions)capacity.add(new Option(names[row.capacity]||row.capacity,row.capacity));
function showAction(){
    const row=window.arenaReview.actions.find(item=>item.capacity===capacity.value);
    byId('action').textContent=row.action==='True'&&row.world_state==='True'?'Action déclenchée et effet observé dans l’arène':'Contrôle incomplet';
    byId('arena').src='arena/'+row.capacity+'-world.jpg';
}
capacity.onchange=showAction;showAction();
const models={artillerie:'Artillerie',barricade:'Barricade',diffuseur:'Diffuseur',epicentre:'Épicentre',frappeur:'Frappeur',lourd:'Lourd',porteur:'Porteur',rapide:'Rapide',support:'Support'};
const robot=byId('robot');
for(const key of window.arenaReview.fleet)robot.add(new Option(models[key]||key,key));
function showRobot(){byId('fleet').src='arena/'+robot.value+'.jpg';}
robot.onchange=showRobot;showRobot();
