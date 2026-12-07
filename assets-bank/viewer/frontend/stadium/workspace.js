import {ViewerNavigation} from '../scripts/ViewerNavigation.js';
import {ballGeometry, ballPlan, clamp, courtControls, courtEquipment} from './plan.js';
import {StadiumDrawing} from './drawing.js';
import {StadiumSession} from './match/stadium-session.js';
import {StadiumAudience} from './audience.js';
import {portalPoint} from '../level/arena-geometry.js';

async function resource(path) {
  const response=await fetch(new URL(path,import.meta.url));
  if(!response.ok)throw Error('Ressource Stadium indisponible · '+path);
  return response.text();
}

const fixtureInfo={
  goals:'Le filet retient le ballon. Les deux volets au fond de la cage l’évacuent après le but.',
  camps:'Les cages occupent les fonds. Deux bornes de soin encadrent chaque cage.',
  recovery:'Approche une des quatre faces d’une des deux bornes de ton camp pour récupérer de la vie.',
  stations:'Chaque joueur dispose de deux offres personnelles dans son vestiaire.',
  robots:'Deux portes desservent le milieu et deux autres les angles opposés.',
  annexes:'Ton vestiaire est toujours accessible. Le seuil reconnaît ton équipe. Les chevrons signalent les nouvelles offres.',
  covers:'Deux barricades en diagonale, en haut à gauche et en bas à droite. Un petit renfort protège chaque vestiaire.',
  hatches:'Les quatre trappes polyvalentes se commandent séparément.' 
};
const closedSeconds=26,openSeconds=4;

export class StadiumWorkspace {
  constructor(app) {
    this.app=app;this.host=document.createElement('section');this.host.className='level-workspace';
    this.host.innerHTML='<header class="application-bar">'+ViewerNavigation.markup('stadium')+'</header><div class="level-surface stadium-surface"></div>';
    this.root=this.host.lastElementChild.attachShadow({mode:'open'});this.el=id=>this.root.getElementById(id);
    ViewerNavigation.bind(app,this.host);
    this.storageKey='ils.stadium.'+app.namespace+'.ball-court.v1';
    this.lightingKey='ils.stadium.'+app.namespace+'.animatedLighting';
    this.clock=0;this.zoom=1;this.center={x:0,y:0};this.sliders=new Map();
    this.gateSeconds=closedSeconds;this.annexAvailable=false;this.testTeam='a';
    this.onVisibility=()=>{this.startFrames();this.scheduleGates();};
    document.addEventListener('visibilitychange',this.onVisibility);
  }
  refresh(){}
  resume(){
    this.active=true;this.session?.resume();
    this.loading??=this.mount().catch(error=>{this.app.notify(error);this.loading=null;});
    this.loading.then(()=>{if(this.active&&this.desk){this.show.resize();this.startFrames();this.scheduleGates();}});
  }
  suspend(){this.active=false;this.session?.resume();this.startFrames();this.scheduleGates();}
  dispose(){this.suspend();this.session?.dispose();this.art?.goalReplay.dispose();this.observer?.disconnect();document.removeEventListener('visibilitychange',this.onVisibility);}
  async mount(){
    const [page,panel,sprites,score,{LightingDesk},{StadiumShow}]=await Promise.all([
      resource('./stadium.html'),resource('./lighting.html'),resource('../level/arena.svg'),resource('./shutout-lighting-score.json'),
      import('./lighting-desk.js'),import('./show.js')
    ]);
    this.root.innerHTML=page;this.el('deskMount').innerHTML=panel;
    const css=document.createElement('link');css.rel='stylesheet';css.href=new URL('./stadium.css',import.meta.url);
    const styled=new Promise((resolve,reject)=>{css.onload=resolve;css.onerror=()=>reject(Error('Style Stadium indisponible.'));});
    this.root.prepend(css);await styled;
    let saved;
    try{saved=JSON.parse(localStorage.getItem(this.storageKey));}catch{/* A fresh draft still works when storage is unavailable. */}
    this.plan=ballPlan(saved);
    if(saved?.version===1)this.el('saved').textContent='Tracé enregistré sur cet appareil';
    this.svg=this.el('map');this.art=new StadiumDrawing(this.svg,new DOMParser().parseFromString(sprites,'image/svg+xml'));
    this.addSliders('outlineControls',Object.keys(courtControls));
    this.rebuild();
    const lighting=this.el('animatedLighting');
    try{lighting.checked=localStorage.getItem(this.lightingKey)!=='off';}catch{/* Use the default when preferences are unavailable. */}
    const applyLighting=()=>{
      this.el('ambient').hidden=this.el('light').hidden=!lighting.checked;
      if(lighting.checked)this.show?.resize();
      else if(this.show){this.show.goalCue=null;this.show.kickoffTime=null;}
      this.startFrames();
    };
    applyLighting();
    lighting.onchange=()=>{
      applyLighting();
      try{localStorage.setItem(this.lightingKey,lighting.checked?'on':'off');}catch{/* The toggle still applies for this session. */}
    };
    const audience=new StadiumAudience(this.el('audience'));
    await audience.prepare(this.art.defs);
    this.show=new StadiumShow(this.art,audience,this.el('ambient'),this.el('light'));
    this.desk=new LightingDesk(this.root,null,JSON.parse(score),()=>this.art.heads.map(head=>head.aim),this.g.rim.total);
    this.show.desk=this.desk;
    this.session=new StadiumSession(this,await resource('../level/annex-art.svg'));
    this.bindNavigation();this.bindMap();
    this.observer=new ResizeObserver(()=>{if(this.active){this.show.resize();this.art.goalReplay.resize();}});
    this.observer.observe(this.svg);
  }
  addSliders(group,keys){
    for(const key of keys){
      const [name,low,high,,unit]=courtControls[key],label=document.createElement('label');
      label.className='slider';label.htmlFor='plan-'+key;label.textContent=name;
      const input=document.createElement('input'),output=document.createElement('output');
      input.id=label.htmlFor;input.type='range';input.min=low;input.max=high;input.step=1;
      output.htmlFor=input.id;label.append(output,input);this.el(group).append(label);
      this.sliders.set(key,{input,output,unit});this.updateSlider(key);
      input.oninput=()=>{this.setValue(key,input.valueAsNumber);this.persist();};
    }
  }
  updateSlider(key){
    const {input,output,unit}=this.sliders.get(key);
    input.value=this.plan[key];output.value=this.plan[key]+(unit?' '+unit:'');
  }
  setValue(key,value){
    const [,low,high]=courtControls[key],next=clamp(Math.round(value),low,high);
    if(this.plan[key]===next)return;
    this.plan[key]=next;this.updateSlider(key);
    if(key==='coverArm')this.updateEquipment();else this.rebuild();
  }
  persist(){
    try{
      localStorage.setItem(this.storageKey,JSON.stringify({...this.plan,version:1}));
      this.el('saved').textContent='Tracé enregistré sur cet appareil';
    }catch{this.el('saved').textContent='Enregistrement local indisponible';}
  }
  resetPlan(){
    if(this.drag && this.svg.hasPointerCapture(this.drag.id))this.svg.releasePointerCapture(this.drag.id);
    this.drag=null;
    this.plan=ballPlan();
    this.el('scoreA').textContent=this.el('scoreB').textContent='0';
    this.el('owner').textContent='';this.show.goalCue=null;this.show.kickoffTime=null;this.show.selected=this.show.lastAction=1;this.el('rigAnchor').value=1;
    this.art.resetHatches();this.updateFieldButtons();
    this.art.editing=false;this.el('editTrace').setAttribute('aria-pressed','false');this.el('dragHint').hidden=true;
    this.art.testPlayers.clear();this.art.openRobotGates.clear();this.updateRobotButtons();this.selectTestTeam('a');
    this.setAnnexAvailability(false);this.focus(null);
    for(const key of this.sliders.keys())this.updateSlider(key);
    this.zoom=1;
    this.rebuild();
    try{
      localStorage.removeItem(this.storageKey);
      this.el('saved').textContent='Tracé de départ';
    }catch{this.el('saved').textContent='Enregistrement local indisponible';}
  }
  rebuild(){
    this.g=ballGeometry(this.plan);this.art.rebuild(this.g,this.plan);
    this.updateDoorStatus();
    const b=this.svg.viewBox.baseVal;this.extent={w:b.width,h:b.height};this.setView();
    if(this.desk)this.desk.rimLength=this.g.rim.total;
    this.updateInventory();
  }
  updateEquipment(){
    Object.assign(this.g,courtEquipment(this.plan,this.g));
    this.art.drawFloor();this.art.drawHandles();this.updateInventory();
  }
  updateInventory(){
    this.el('measure').textContent='Stade '+this.plan.length+' × '+(2*this.g.outerHeight/9).toFixed(1)+' m · '+(2*this.g.goalLine/9).toFixed(0)+' m entre les buts · '+this.art.people.length.toLocaleString('fr-FR')+' spectateurs';
    this.el('stationCount').textContent=this.plan.players*4;
    this.el('coverCount').textContent=this.g.covers.length;
    this.root.querySelector('[data-kind=covers]').disabled=!this.plan.withCover;
    this.sliders.get('coverArm').input.disabled=!this.plan.withCover;
    for(const b of this.root.querySelectorAll('[data-cover]'))b.setAttribute('aria-pressed',String((b.dataset.cover==='on')===this.plan.withCover));
    for(const b of this.root.querySelectorAll('[data-players]'))b.setAttribute('aria-pressed',String(Number(b.dataset.players)===this.plan.players));
  }
  setView(){
    const {w,h}=this.extent,vw=w/this.zoom,vh=h/this.zoom;
    this.center.x=clamp(this.center.x,(vw-w)/2,(w-vw)/2);this.center.y=clamp(this.center.y,(vh-h)/2,(h-vh)/2);
    this.svg.setAttribute('viewBox',[this.center.x-vw/2,this.center.y-vh/2,vw,vh].join(' '));
    this.svg.dataset.interactive=String(this.zoom>1||!!this.art.editing);
    this.el('minus').disabled=this.zoom<=1;this.el('plus').disabled=this.zoom>=4;this.art.goalReplay.resize();this.show?.resize();
  }
  bindNavigation(){
    this.el('resetPlan').onclick=()=>this.resetPlan();
    for(const button of this.root.querySelectorAll('[data-mode]'))button.onclick=()=>{
      this.focus(null);
      const mode=button.dataset.mode,rig=mode==='lighting',playing=mode==='play';
      this.el('deskPanel').hidden=!rig;this.el('planPanel').hidden=mode!=='plan';this.el('playPanel').hidden=!playing;
      if(playing){
        const selector=this.el('pilot');selector.replaceChildren();
        for(let i=0;i<2*this.plan.players;i++){
          const opt=new Option((i<this.plan.players?'A':'B')+(1+i%this.plan.players),String(i));selector.add(opt);
        }
        selector.onchange=()=>{const id=Number(selector.value);this.session.pick(Number(id>=this.plan.players),id%this.plan.players+1);};
        this.session.start().catch(error=>this.app.notify(error));
      }else this.session.stop();
      this.el('editTrace').setAttribute('aria-pressed','false');this.art.editing=false;this.el('dragHint').hidden=true;this.art.drawHandles();this.setView();
      for(const b of this.root.querySelectorAll('[data-mode]'))b.setAttribute('aria-pressed',String(b===button));
      this.root.querySelector('.inspector').scrollTop=0;
    };
    this.el('visitLocker').onclick=()=>this.session.approach();
    this.el('restartMatch').onclick=()=>this.session.start().catch(error=>this.app.notify(error));
    this.el('editTrace').onclick=()=>{
      this.art.editing=!this.art.editing;this.el('editTrace').setAttribute('aria-pressed',String(this.art.editing));
      this.el('dragHint').hidden=!this.art.editing;this.art.drawHandles();this.setView();
    };
    for(const b of this.root.querySelectorAll('[data-players]'))b.onclick=()=>{
      this.plan.players=Number(b.dataset.players);this.updateEquipment();this.persist();
    };
    for(const b of this.root.querySelectorAll('[data-cover]'))b.onclick=()=>{
      this.plan.withCover=b.dataset.cover==='on';
      if(!this.plan.withCover&&this.kind==='covers')this.focus(null);
      this.updateEquipment();this.persist();
    };
    for(const b of this.root.querySelectorAll('[data-kind]'))b.onclick=()=>this.focus(this.kind===b.dataset.kind?null:b.dataset.kind);
    for(const b of this.root.querySelectorAll('[data-field-hatch]'))b.onclick=()=>{
      const side=b.dataset.fieldHatch;
      this.art.setFieldHatch(side,!this.art.openHatches.has(side));this.updateFieldButtons();
    };
    this.focus(null);
    for(const button of this.root.querySelectorAll('[data-robot-gate]'))button.onclick=()=>this.toggleRobotGate(Number(button.dataset.robotGate));
    for(const button of this.root.querySelectorAll('[data-test-team]'))button.onclick=()=>this.selectTestTeam(button.dataset.testTeam);
    for(const button of this.root.querySelectorAll('[data-approach]'))button.onclick=()=>{
      const gate=this.g.annexes.find(g=>g.team===button.dataset.approach);
      this.placeTestPlayer(gate?portalPoint(gate,0,10):null);
    };
    this.updateRobotButtons();
    this.el('cycleGate').onclick=()=>{this.focus('annexes');this.setAnnexAvailability(true);};
    this.setAnnexAvailability(false);
    this.el('rigAnchor').onchange=e=>{this.show.selected=Number(e.target.value);};
    this.el('kickoff').onclick=()=>{
      this.show.kickoff();this.el('rigAnchor').value=1;this.el('owner').textContent='Engagement au centre.';
    };
    for(const team of ['a','b'])this.el('team'+team.toUpperCase()).onclick=()=>{
      const receiving=team==='a'?'b':'a';
      this.show.goalCue=null;
      this.art.deliveryStart=null;
      this.art.goalReplay.play(receiving,()=>{
        const score=this.el('score'+team.toUpperCase());score.textContent=Number(score.textContent)+1;
        this.show.goal(team);this.el('rigAnchor').value=this.show.selected;
        this.el('owner').textContent='But de '+team.toUpperCase()+' dans la cage '+receiving.toUpperCase()+'.';
      });
      this.art.animateBallDelivery();
    };
    for(const [id,factor] of [['minus',1/1.5],['plus',1.5],['fit',0]])this.el(id).onclick=()=>{
      if(this.session.running){this.session.setCamera(factor?this.session.magnification*factor:1);return;}
      this.zoom=clamp(this.zoom*factor,1,4);this.setView();
    };
  }
  focus(kind){
    this.kind=kind;this.art.focus(kind);
    for(const b of this.root.querySelectorAll('[data-kind]'))b.setAttribute('aria-pressed',String(b.dataset.kind===kind));
    this.el('fixtureInfo').hidden=!kind;this.el('fixtureInfo').textContent=fixtureInfo[kind]||'';
    this.el('hatchControls').hidden=kind!=='hatches';
    this.el('robotControls').hidden=kind!=='robots';
    this.el('annexControls').hidden=kind!=='annexes';
  }
  updateFieldButtons(){
    for(const b of this.root.querySelectorAll('[data-field-hatch]')){
      const side=b.dataset.fieldHatch,open=this.art.openHatches.has(side);
      b.setAttribute('aria-pressed',String(open));b.textContent=(open?'Fermer':'Ouvrir')+' · '+({n:'aile haute',s:'aile basse',a:'demi-terrain A',b:'demi-terrain B'}[side]);
    }
  }
  toggleRobotGate(number){
    const gates=this.art.openRobotGates;
    if(gates.has(number))gates.delete(number);else gates.add(number);
    this.art.updateGates();this.updateRobotButtons();
  }
  updateRobotButtons(){
    for(const button of this.root.querySelectorAll('[data-robot-gate]')){
      const number=Number(button.dataset.robotGate),open=this.art.openRobotGates.has(number);
      button.setAttribute('aria-pressed',String(open));
      button.setAttribute('aria-label',(open?'Fermer':'Ouvrir')+' la porte robot '+number);
    }
  }
  selectTestTeam(team){
    this.testTeam=team;
    for(const button of this.root.querySelectorAll('[data-test-team]'))button.setAttribute('aria-pressed',String(button.dataset.testTeam===team));
  }
  placeTestPlayer(point){
    if(point)this.art.testPlayers.set(this.testTeam,{x:point.x,y:point.y,team:this.testTeam});
    else this.art.testPlayers.delete(this.testTeam);
    this.art.drawTestPlayers();this.art.updateGates();this.updateDoorStatus();
  }
  updateDoorStatus(){
    const text=this.art.gateViews.filter(({gate})=>gate.kind==='annex').map(({gate,node})=>
      'Porte '+gate.team.toUpperCase()+(node.dataset.open==='true'?' ouverte':' fermée')).join(' · ');
    const out=this.el('doorStatus');
    if(out.textContent!==text)out.textContent=text;
  }
  setAnnexAvailability(available){
    this.annexAvailable=available;this.gateSeconds=available?openSeconds:closedSeconds;
    if(available)this.session?.refreshOffers();
    this.art.annexAvailable=available;this.art.updateGates();this.updateDoorStatus();this.updateGateStatus();this.scheduleGates();
  }
  updateGateStatus(){
    const out=this.el('gateStatus');
    out.dataset.available=String(this.annexAvailable);
    out.textContent=(this.annexAvailable?'Nouvelles offres · ':'Renouvellement dans ')+this.gateSeconds+' s';
    this.el('cycleGate').textContent='Renouveler les offres';
  }
  scheduleGates(){
    clearTimeout(this.gateTimer);
    if(!this.active||!this.show||document.hidden)return;
    this.gateTimer=setTimeout(()=>{
      if(--this.gateSeconds<=0)this.setAnnexAvailability(!this.annexAvailable);
      else{this.updateGateStatus();this.scheduleGates();}
    },1000);
  }
  bindMap(){
    const local=(x,y)=>new DOMPoint(x,y).matrixTransform(this.svg.getScreenCTM().inverse());
    this.svg.onpointerdown=e=>{
      if(e.button!==0||this.drag)return;
      const handle=e.target.closest('[data-handle]')?.dataset.handle;
      const fixture=e.target.closest('[data-fixture]'),kind=fixture?.dataset.fixture;
      const place=this.kind==='annexes'&&!this.el('planPanel').hidden&&!handle;
      if(!handle&&this.zoom===1&&!kind&&!place)return;
      this.drag={id:e.pointerId,kind,number:Number(fixture?.dataset.number),handle,place,startX:e.clientX,startY:e.clientY,lastX:e.clientX,lastY:e.clientY,moved:false};
      this.svg.setPointerCapture(e.pointerId);
    };
    this.svg.onpointermove=e=>{
      const drag=this.drag;
      if(drag?.id!==e.pointerId)return;
      drag.moved||=Math.hypot(e.clientX-drag.startX,e.clientY-drag.startY)>3;
      if(!drag.moved)return;
      const p=local(e.clientX,e.clientY),{w,h}=this.g,key=drag.handle;
      if(key){
        const values={shoulder:100*p.x/w,end:-100*p.y/h,camp:(w+p.x)/9};
        this.setValue(key,values[key]);
      }else if(this.zoom>1){
        const last=local(drag.lastX,drag.lastY);this.center.x+=last.x-p.x;this.center.y+=last.y-p.y;this.setView();
      }
      drag.lastX=e.clientX;drag.lastY=e.clientY;
    };
    const finish=e=>{
      const drag=this.drag;if(drag?.id!==e.pointerId)return;
      this.drag=null;
      if(this.svg.hasPointerCapture(e.pointerId))this.svg.releasePointerCapture(e.pointerId);
      if(drag.handle&&drag.moved)this.persist();
      if(e.type!=='pointerup'||drag.moved||drag.handle||this.el('planPanel').hidden)return;
      if(drag.place&&(!drag.kind||drag.kind==='annexes'))this.placeTestPlayer(local(e.clientX,e.clientY));
      else if(drag.kind){
        this.focus(drag.kind);
        if(drag.kind==='robots')this.toggleRobotGate(drag.number);
      }
    };
    this.svg.onpointerup=this.svg.onpointercancel=finish;
  }
  startFrames(){
    cancelAnimationFrame(this.frame);this.previous=null;
    this.art?.goalReplay.setVisible(this.active&&!document.hidden);
    if(!this.active||!this.desk||!this.el('animatedLighting').checked||document.hidden)return;
    const render=now=>{
      if(this.previous===null||now-this.previous>=32){
        const dt=this.previous===null?0:Math.min(.18,(now-this.previous)/1000);
        this.previous=now;this.clock+=dt;this.desk.tick(this.clock);this.show.draw(dt);
      }
      this.frame=requestAnimationFrame(render);
    };
    this.frame=requestAnimationFrame(render);
  }
}
