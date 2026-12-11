import {ViewerNavigation} from '../scripts/ViewerNavigation.js';
import {items,colors,teams,icon,loadSetup} from './catalog.js';
import {Controls} from './controls.js';

let fontPromise;
function loadFonts(){
  fontPromise??=Promise.all([['BarlowLab','Barlow-SemiBold.ttf'],['BarlowCond','BarlowCondensed-Bold.ttf']].map(async ([name,file])=>{
    const font=new FontFace(name,'url('+new URL('./media/'+file,import.meta.url)+')');
    document.fonts.add(await font.load());
  }));
  return fontPromise;
}
const scenarios={range:'Cibles mobiles',match:'Match 2 contre 2',door:'Devant la porte',dual:'Deux vestiaires ouverts'};
const list=(values,selected)=>values.map(([id,name])=>'<option value="'+id+'" '+(String(id)===String(selected)?'selected':'')+'>'+name+'</option>').join('');
const choices=id=>list(items.map(i=>[i.id,i.name]),id);
const stats=item=>item.stats.map(([name,value])=>'<div><dt>'+name+'</dt><dd>'+value+'</dd></div>').join('');
const clock=t=>Math.floor(t/60)+':'+String(Math.floor(t)%60).padStart(2,'0');
export class VestiaireWorkspace{
  constructor(app){
    this.app=app;this.host=document.createElement('section');this.host.className='level-workspace';
    this.host.innerHTML='<header class="application-bar">'+ViewerNavigation.markup('vestiaire')+'</header><div class="level-surface"></div>';
    ViewerNavigation.bind(app,this.host);this.root=this.host.lastElementChild.attachShadow({mode:'open'});
    this.key='skirmball.vestiaire.'+app.namespace+'.v1';this.draft=loadSetup(this.key);this.editor=this.draft.pilot;this.inspect=this.draft.seats[this.editor].kit[0];
    this.game=null;this.active=false;this.running=true;this.lastHud='';this.session=0;
    this.$=s=>this.root.querySelector(s);
    this.visibility=()=>{this.controls?.clear();this.schedule();};
    document.addEventListener('visibilitychange',this.visibility);
  }
  refresh(){}
  resume(){this.active=true;this.loading??=this.mount().catch(e=>{this.loading=null;this.root.innerHTML='<p role="alert">Impossible d’ouvrir le Vestiaire.</p>';this.app.notify(e);});this.loading.then(()=>this.schedule());}
  suspend(){this.active=false;this.controls?.clear();this.schedule();}
  dispose(){this.suspend();this.controls?.dispose();document.removeEventListener('visibilitychange',this.visibility);}
  async mount(){
    this.root.innerHTML=`<link rel="stylesheet" href="${new URL('./study.css',import.meta.url)}">
    <main><header class="top"><div><p class="eyebrow">ATELIER DES CAPACITÉS</p><h1>Vestiaire</h1></div>
      <div class="top-actions"><button data-act="help" aria-expanded="false">Commandes</button><button data-act="wide" aria-pressed="false">Vue terrain</button></div></header>
    <div class="desk"><section class="play"><div class="scene-head"><div class="scene-name"><i></i><strong id="scenario-name">Terrain d’essai</strong></div><div class="transport"><button data-act="pause" disabled>Pause</button><button data-act="restart" disabled>Rejouer</button></div></div>
    <div class="stage"><canvas tabindex="0" aria-label="Stade jouable. Déplacer le joueur avec ZQSD ou WASD, viser à la souris ou aux flèches."></canvas><div class="loading" role="status">Chargement du stade…</div></div>
    <div class="matchbar"><span id="live"></span><strong id="score"></strong><span id="time"></span></div>
    <div class="cards" id="cards"></div>
    <div class="tip">Clique dans le stade pour jouer. <b>ZQSD / WASD</b> déplacement · <b>Souris</b> visée · <b>Clic gauche</b> tir · <b>F</b> visée / activation</div>
    <section id="help" hidden><h2>Commandes</h2><table><thead><tr><th>Action</th><th>Clavier / souris</th><th>Manette standard</th></tr></thead><tbody>
    <tr><td>Déplacement / visée</td><td>ZQSD ou WASD / souris ou flèches</td><td>Stick gauche / droit</td></tr>
    <tr><td>Tirer ou déployer</td><td>Clic gauche ou espace</td><td>R2 / RT</td></tr><tr><td>Viser ou activer une protection, le soin, le boost</td><td>Clic droit ou F</td><td>L2 / LT</td></tr>
    <tr><td>Dash</td><td>Maj</td><td>Rond / B</td></tr><tr><td>Passe / passe en profondeur</td><td>E / R</td><td>Croix / A · Triangle / Y</td></tr>
    <tr><td>Tir au but (maintenir, relâcher) / achat à la borne</td><td>G ou Entrée</td><td>Carré / X</td></tr>
    <tr><td>Dégagement / choix du receveur</td><td>C / T ou Y</td><td>R3 / croix directionnelle</td></tr><tr><td>Emplacement actif</td><td>1, 2, 3 ou B / N</td><td>L1 / R1</td></tr><tr><td>Détails à la borne</td><td>Page ↑ / ↓ ou bouton Détails</td><td>Stick droit ↑ / ↓</td></tr></tbody></table>
    <p>Les portes marquées V se trouvent en bas à gauche pour Aqua, en haut à droite pour Corail. Entre sans le ballon. Dans le vestiaire, marche face à une de tes bornes ou clique dessus. Rejoins la sortie en bas pour retourner au stade.</p></section></section>
    <aside><div class="aside-head"><h2>Préparation</h2></div><div class="settings" id="prep"></div>
    <div class="apply"><button data-act="apply" class="primary" disabled>Lancer cet essai <b>→</b></button><span id="draft-status" role="status"></span></div></aside></div>
    <section class="library"><header><h2>Catalogue des capacités</h2><span>10 capacités</span></header><div class="library-grid"><div class="items" id="items"></div><article id="inspect"></article></div></section></main>`;
    const [{StudyMatch},{Arena}]=await Promise.all([import('./engine.js'),import('./arena.js')]);
    this.game=new StudyMatch();this.canvas=this.$('canvas');this.arena=new Arena(this.canvas);
    this.prep();this.catalog();this.bind();
    await Promise.all([this.game.load(),this.arena.load(),loadFonts()]);
    this.controls=new Controls(this.canvas,this.game,this.arena,(seat,d)=>this.details(seat,d));
    this.reset(this.draft);this.$('.loading').hidden=true;
    for(const b of this.root.querySelectorAll('.transport button, .apply button'))b.disabled=false;
  }
  prep(){
    const s=this.draft.seats[this.editor];
    this.$('#prep').innerHTML=`<label>Situation<select data-field="scenario">${list(Object.entries(scenarios),this.draft.scenario)}</select></label>
    ${this.draft.scenario==='range'?'<label class="check"><input type="checkbox" data-field="returnFire" '+(this.draft.returnFire?'checked':'')+'> Riposte des cibles</label>':''}
    <label>Joueur à préparer et à piloter<select data-field="pilot">${list([0,1,2,3].map(i=>[i,'J'+(i+1)+' · '+teams[i>>1]]),this.editor)}</select></label>
    <fieldset><legend>Inventaire de départ</legend>${s.kit.map((id,i)=>`<div class="kitrow"><button type="button" class="slot ${s.slot===i?'on':''}" aria-label="Activer l’emplacement ${i+1}" aria-pressed="${s.slot===i}" data-slot="${i}">${i+1}</button><select data-field="kit" data-i="${i}" aria-label="Capacité de l’emplacement ${i+1}">${choices(id)}</select></div>`).join('')}</fieldset>
    <label class="money">PV de départ<input type="number" min="1" max="150" data-field="health" value="${s.health}"></label>
    <label class="money">Crédits de départ<input type="number" min="0" max="999" step="1" data-field="credits" value="${s.credits}"></label>
    <fieldset><legend>Offres au vestiaire</legend>${s.offers.map((id,i)=>`<div class="offerrow"><b>${i?'B':'A'}</b><select data-field="offers" data-i="${i}" aria-label="Offre ${i?'B':'A'}">${choices(id)}</select><label class="price"><input type="number" data-field="prices" data-i="${i}" min="0" max="999" value="${s.prices[i]}" aria-label="Prix de l’offre ${i?'B':'A'}"> cr.</label></div>`).join('')}</fieldset>`;
  }
  catalog(){
    const item=items[this.inspect];
    this.$('#items').innerHTML=items.map(i=>`<button data-item="${i.id}" aria-pressed="${i.id===item.id}">${icon(i.id)}<span>${i.name}</span></button>`).join('');
    this.$('#inspect').innerHTML=`<span class="eyebrow">${item.family}</span><h3>${item.name}</h3><p>${item.description}</p><dl>${stats(item)}</dl><button data-act="use">Préparer dans l’emplacement ${this.draft.seats[this.editor].slot+1}</button>`;
  }
  store(){try{localStorage.setItem(this.key,JSON.stringify(this.draft));}catch{}this.$('#draft-status').textContent='Préparation modifiée';}
  changeKit(slot,id){
    const s=this.draft.seats[this.editor],other=s.kit.indexOf(id);
    if(other>=0)s.kit[other]=s.kit[slot];
    s.kit[slot]=id;this.inspect=id;
  }
  bind(){
    this.root.addEventListener('change',e=>{
      const el=e.target,f=el.dataset.field;if(!f)return;
      const s=this.draft.seats[this.editor],n=Number(el.value),i=Number(el.dataset.i);
      if(f==='scenario')this.draft.scenario=el.value;
      if(f==='returnFire')this.draft.returnFire=el.checked;
      if(f==='health')s.health=Math.max(1,Math.min(150,Math.round(n)||1));
      if(f==='pilot')this.editor=this.draft.pilot=n;
      if(f==='kit')this.changeKit(i,n);
      if(f==='offers'){s.offers[i]=n;this.inspect=n;}
      if(f==='credits'||f==='prices'){
        const v=Math.max(0,Math.min(999,Math.round(n)||0));if(f==='credits')s.credits=v;else s.prices[i]=v;
      }
      this.prep();this.catalog();this.store();
    });
    this.root.addEventListener('click',e=>{
      const b=e.target.closest('button');if(!b)return;
      if(b.hasAttribute('data-slot')){this.draft.seats[this.editor].slot=Number(b.dataset.slot);this.prep();this.catalog();this.store();return;}
      if(b.hasAttribute('data-item')){this.inspect=Number(b.dataset.item);this.catalog();return;}
      const seat=Number(b.dataset.seat);
      switch(b.dataset.act){
        case 'help': {const el=this.$('#help');el.hidden=!el.hidden;b.setAttribute('aria-expanded',String(!el.hidden));if(!el.hidden)el.scrollIntoView({block:'nearest'});break;}
        case 'wide': {const wide=this.$('main').classList.toggle('wide');b.setAttribute('aria-pressed',String(wide));b.textContent=wide?'Afficher la préparation':'Vue terrain';if(this.game.players)this.arena.draw(this.game);break;}
        case 'use':this.changeKit(this.draft.seats[this.editor].slot,this.inspect);this.prep();this.catalog();this.store();break;
        case 'apply':this.reset(this.draft);this.$('#draft-status').textContent='Préparation appliquée';this.canvas.focus({preventScroll:true});break;
        case 'restart':this.reset(this.game.setup);this.canvas.focus({preventScroll:true});break;
        case 'pause':this.running=!this.running;this.controls.clear();this.updateHud();this.schedule();break;
        case 'pilot':this.game.switchPilot(seat);this.controls.clear();this.updateHud();this.canvas.focus({preventScroll:true});break;
        case 'details':this.details(seat,1);break;
        case 'buy':if(this.running)this.game.buy(seat);this.updateHud();break;
        case 'exit':this.game.walkTo(seat,-1);this.canvas.focus({preventScroll:true});break;
      }
    });
  }
  reset(setup){this.game.reset(setup);this.arena.reset();this.controls?.clear();this.running=true;this.session++;this.lastHud='';this.updateHud();this.arena.draw(this.game);this.schedule();}
  details(seat,direction){
    if(this.game.offer(seat)<0)return;
    this.game.detail[seat]=(this.game.detail[seat]+direction+2)%2;this.updateHud();
  }
  updateHud(){
    const g=this.game;if(!g?.players)return;
    this.$('#scenario-name').textContent=scenarios[g.setup.scenario];this.$('[data-act=pause]').textContent=this.running?'Pause':'Reprendre';
    this.$('#live').textContent=this.running?'● En jeu':'Ⅱ En pause';this.$('#time').textContent=clock(g.board[0]);
    this.$('#score').innerHTML='<em>Aqua</em> '+g.board[1]+' <span>–</span> '+g.board[2]+' <em>Corail</em>';
    const html=g.players.map((p,i)=>{
      const offer=g.offer(i),owned=items[p[9]],has=offer>=0,setup=g.setup.seats[i],o=has?items[setup.offers[offer]]:null;
      const detail=g.detail[i]&&has,disabled=has&&(g.sold[i][offer]||g.credits[i]<setup.prices[offer]||p.subarray(39,42).includes(o.id));
      let content='';
      if(p[33]){
        content='<div class="room-card"><strong>'+(has?o.name:'Vestiaire '+teams[i>>1])+'</strong><span>'+(has?(detail?o.stats.map(([name,value])=>{const before=owned.stats.find(a=>a[0]===name)?.[1];return name+' '+(before&&before!==value?before+' → ':'')+value;}).join(' · '):o.description):'Rejoins une borne J'+(i+1)+'.')+'</span>'+
          (g.message[i]&&!has?'<small>'+g.message[i]+'</small>':'')+(has?'<small>'+(g.sold[i][offer]?'Dans ton inventaire':'Remplace '+owned.name+' · '+setup.prices[offer]+' cr.')+'</small>':'')+'</div><div class="card-action">'+
          (has?'<button data-act="buy" data-seat="'+i+'" '+(disabled||!this.running?'disabled':'')+'>'+(g.sold[i][offer]?'Acheté':p.subarray(39,42).includes(o.id)?'Équipé':disabled?'Crédits insuffisants':'Acheter')+'</button><button data-act="details" data-seat="'+i+'">'+(detail?'Effet':'Détails')+'</button>':'')+
          '<button data-act="exit" data-seat="'+i+'">Sortir</button></div>';
      }else content='<div class="hudkit">'+[...p.subarray(39,42)].map((id,j)=>'<div class="'+(p[38]===j?'selected':'')+'" title="'+items[id].name+'">'+icon(id)+'<small>'+items[id].name+'</small></div>').join('')+'</div>';
      return '<article style="--seat:'+colors[i]+'" class="player '+(g.pilot===i?'pilot':'')+'" data-player="'+i+'" data-room="'+p[33]+'"><button class="player-head" data-act="pilot" data-seat="'+i+'" aria-pressed="'+(g.pilot===i)+'"><b>J'+(i+1)+'</b><strong>'+teams[i>>1]+'</strong><span>'+p[32]+' PV · '+g.credits[i]+' cr.</span></button><div class="hp" title="'+p[32]+' / 150 PV"><i style="width:'+p[32]/1.5+'%"></i></div>'+content+'</article>';
    }).join('');
    if(html!==this.lastHud){this.$('#cards').innerHTML=html;this.lastHud=html;}
  }
  schedule(){
    cancelAnimationFrame(this.raf);this.last=0;this.debt=0;
    if(!this.active||document.hidden||!this.game?.players||!this.running)return;
    const frame=now=>{
      if(!this.active||!this.running||document.hidden)return;
      try{
        this.debt+=this.last?Math.min(.1,(now-this.last)/1000):0;this.last=now;
        while(this.debt>=1/120){this.game.tick(this.controls.read());this.debt-=1/120;}
        this.arena.draw(this.game);
        if(!this.hudTime||now-this.hudTime>110){this.updateHud();this.hudTime=now;}
        this.raf=requestAnimationFrame(frame);
      }catch(e){this.running=false;this.updateHud();this.app.notify(e);}
    };
    this.raf=requestAnimationFrame(frame);
  }
}
