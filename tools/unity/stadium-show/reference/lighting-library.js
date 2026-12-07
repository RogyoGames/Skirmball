import {neonDefaults} from './neon-wave.js';
import {timing,trackIds} from './lighting-transition.js';
import {baseMix,waveCircuits} from './lighting-mix.js';

const prefix='bct.iron-live.shutout.mix.v1.';
const kinds={aim:['sweep','player','beacon','action','point'],origin:['beacon','player','action','centre','point'],pattern:['travel','pulse','steady']};
const ranges={base:[0,100],crests:[1,8],span:[5,100],softness:[0,100],duty:[5,95],level:[0,100],depth:[0,100],glow:[0,100],duration:[0,Number.MAX_SAFE_INTEGER],count:[1,5],x:[0,100],y:[0,100],period:[1,30],gap:[.1,2.5],hold:[.2,8],beat:[.4,8]};
// Rebuild imported data from the desk schema before it reaches drawing code.
function checked(value,model,key='',path=''){
  if(Array.isArray(model)){
    if(key==='targets'){
      if(!Array.isArray(value)||!value.every(v=>waveCircuits.includes(v)))throw Error();
      return [...new Set(value)];
    }
    if(!Array.isArray(value)||value.length!==model.length)throw Error();
    return model.map((v,i)=>checked(value[i],v,String(i),path));
  }
  if(model&&typeof model==='object'){
    if(!value||typeof value!=='object')throw Error();
    return Object.fromEntries(Object.entries(model).map(([k,v])=>[k,checked(value[k],v,k,path+'.'+k)]));
  }
  const neon=path.startsWith('.channels.rim.')||path.startsWith('.channels.zones.');
  if(typeof model!==typeof value)throw Error();
  if(typeof value==='number'){
    const range=neon&&key==='period'?[.4,8]:neon&&key==='speed'?[0,200]:key==='speed'?(path.startsWith('.fx.')?[2,45]:path.startsWith('.heads')?[10,220]:[20,200]):
      key==='width'?(path.startsWith('.heads')?[10,26]:[.5,16]):ranges[key];
    if(!Number.isFinite(value)||range&&(value<range[0]||value>range[1])||['direction','travelDirection'].includes(key)&&Math.abs(value)!==1||['count','crests'].includes(key)&&!Number.isInteger(value))throw Error();
  }
  if(key==='color'&&!/^#[a-f0-9]{6}$/i.test(value)||key==='shape'&&!['bell','comet','band'].includes(value)||kinds[key]&&!kinds[key].includes(value)&&!(neon&&key==='pattern'&&value==='blink')||key==='pattern'&&path.startsWith('.fx.')&&value==='steady')throw Error();
  return value;
}
function decode(data){
  if(![1,2,3].includes(data?.schema)||typeof data.name!=='string'||!data.name.trim())throw Error();
  const model=baseMix('match');delete model.transition;
  for(const [key,defaults] of Object.entries(neonDefaults)){
    const c=data.mix?.channels?.[key];if(!c||typeof c!=='object')throw Error();
    if(data.schema<3)data.mix.channels[key]={...defaults,...c};
  }
  const mix=checked(data.mix,model),seconds=n=>typeof n==='number'&&Number.isFinite(n)&&n>=0;
  mix.transition=timing(0,0);
  if(data.schema>=2){
    const p=data.mix.transition;
    if(!p||!seconds(p.enter)||!seconds(p.exit)||!p.tracks||typeof p.tracks!=='object'||Array.isArray(p.tracks))throw Error();
    const allowed=trackIds(mix),plan=timing(p.enter,p.exit);
    for(const [key,overrides] of Object.entries(p.tracks)){
      if(!allowed.includes(key)||!overrides||typeof overrides!=='object'||Array.isArray(overrides))throw Error();
      const entry={};
      for(const [edge,window] of Object.entries(overrides)){
        if(!['enter','exit'].includes(edge)||!window||typeof window!=='object'||Array.isArray(window))throw Error();
        entry[edge]={};
        for(const [field,n] of Object.entries(window)){
          if(!['delay','fade'].includes(field)||!seconds(n))throw Error();
          entry[edge][field]=n;
        }
      }
      plan.tracks[key]=entry;
    }
    mix.transition=plan;
  }
  return {schema:3,name:data.name.trim(),mix};
}
export class MixLibrary{
  constructor(desk){
    this.desk=desk;this.entries=new Map();const el=desk.el;
    try{for(let i=0;i<localStorage.length;i++){const key=localStorage.key(i);if(key?.startsWith(prefix))this.read(key);}}catch{}
    window.addEventListener('storage',e=>{if(e.key?.startsWith(prefix)){this.read(e.key);this.list();}});
    el('saveMix').onclick=()=>this.save(false);el('updateMix').onclick=()=>this.save(true);
    el('mixLibrary').addEventListener('toggle',()=>{if(el('mixLibrary').open)desk.holdLive();});
    el('customCue').onchange=()=>desk.sync();
    el('playCustom').onclick=()=>desk.play(el('customCue').value);
    el('exportMix').onclick=()=>{
      const name=el('mixName').value.trim()||this.entries.get(desk.profile)?.name||el('profile').selectedOptions[0]?.textContent||'Shutout';
      const blob=new Blob([JSON.stringify({schema:3,name,mix:desk.mix},null,2)],{type:'application/json'});
      const a=document.createElement('a'),url=URL.createObjectURL(blob);a.href=url;a.download=name.replace(/[\\/:*?"<>|]+/g,'-')+'.json';a.click();setTimeout(()=>URL.revokeObjectURL(url),2000);
    };
    el('importMix').onclick=()=>el('mixFile').click();
    el('mixFile').onchange=async e=>{
      const file=e.target.files[0];if(!file)return;
      try{const entry=decode(JSON.parse(await file.text()));const name=entry.name,names=new Set([...this.entries.values()].map(v=>v.name));let i=2;
        while(names.has(entry.name)){entry.name=name+' ('+i+')';i++;}
        this.add(entry);}
      catch{el('libraryStatus').textContent='Ce fichier ne contient pas une ambiance Shutout valide.';}
      e.target.value='';
    };
    this.list();
  }
  read(key){
    const id=key.slice(prefix.length);
    try{const raw=localStorage.getItem(key);if(raw)this.entries.set(id,decode(JSON.parse(raw)));else this.entries.delete(id);}catch{this.entries.delete(id);}
  }
  list(){
    const el=this.desk.el,selected=el('customCue').value;
    let group=el('profile').querySelector('optgroup');if(!group){group=document.createElement('optgroup');group.label='Mes ambiances';el('profile').append(group);}
    group.replaceChildren();el('customCue').replaceChildren();
    for(const [id,p] of [...this.entries].sort((a,b)=>a[1].name.localeCompare(b[1].name,'fr'))){
      group.append(new Option(p.name,id));el('customCue').add(new Option(p.name,id));
    }
    group.hidden=!this.entries.size;el('personalCues').hidden=!this.entries.size;
    if(this.entries.has(selected))el('customCue').value=selected;
    if(this.desk.profile?.startsWith('user-')&&!this.entries.has(this.desk.profile))this.desk.profile='match';
    el('profile').value=this.desk.profile||'match';el('updateMix').hidden=!this.entries.has(this.desk.profile);
  }
  save(update){
    const d=this.desk,el=d.el,existing=this.entries.get(d.profile);
    if(update&&!existing)return;
    const name=el('mixName').value.trim()||(update?existing.name:'');
    if(!name){el('libraryStatus').textContent='Donne un nom à cette ambiance.';el('mixName').focus();return;}
    if([...this.entries].some(([id,p])=>p.name.toLocaleLowerCase()===name.toLocaleLowerCase()&&(!update||id!==d.profile))){
      el('libraryStatus').textContent='Ce nom existe déjà. Choisis un autre nom ou mets à jour l’ambiance sélectionnée.';return;
    }
    this.add({schema:3,name,mix:structuredClone(d.mix)},update?d.profile:undefined,false);
  }
  add(entry,id='user-'+(crypto.randomUUID?.()||Array.from(crypto.getRandomValues(new Uint32Array(4)),x=>x.toString(16)).join('-')),recall=true){
    this.entries.set(id,entry);const d=this.desk,el=d.el;
    try{localStorage.setItem(prefix+id,JSON.stringify(entry));el('libraryStatus').textContent='Enregistrée sur cet appareil.';}
    catch{el('libraryStatus').textContent='Disponible pour cette session. Exporte le fichier pour la conserver.';}
    this.list();
    if(recall)d.recall(id);else{d.profile=id;d.live=null;d.change();}
    el('mixName').value=entry.name;el('customCue').value=id;
  }
}
