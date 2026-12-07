import {by,options,editorRoot} from './level-dom.js';
import {ViewerApi} from '../scripts/api.js';
import {newLevelPlan} from './level-model.js';

export class LevelLibrary {
  constructor(host){
    this.host=host;this.key='ils.levels.'+location.pathname+'.';this.summaries=[];this.saving=false;
    this.doc=this.fresh();this.dirty=false;this.api=editorRoot.levelServices?.api||new ViewerApi();
    by('recover').onclick=async()=>{
      try{const id=this.doc.id,remote=await this.api.json('/api/levels/'+encodeURIComponent(id));
        if(this.doc.id!==id)return;if(this.dirty)this.create(true);this.select(remote,false);by('recover').hidden=true;
      }catch(e){this.message(e.message);}
    };
    by('save').onclick=()=>this.save();by('library').onchange=()=>this.open(by('library').value);
    by('duplicate').onclick=()=>this.create(true);by('new-level').onclick=()=>this.create(false);
    by('level-name').oninput=()=>{this.doc.name=by('level-name').value;this.changed();};
    const menu=by('file-tools');
    editorRoot.addEventListener('pointerdown',e=>{if(menu.open&&!menu.contains(e.target))menu.open=false;});
    menu.addEventListener('keydown',e=>{if(e.key==='Escape'){menu.open=false;menu.querySelector('summary').focus();}});
  }
  fresh(){return {schema:1,id:crypto.randomUUID(),name:'Iron Live',revision:null};}
  message(text){by('save-state').textContent=text;}
  local(id){try{return JSON.parse(localStorage.getItem(this.key+id));}catch{return null;}}
  cache(){try{localStorage.setItem(this.key+this.doc.id,JSON.stringify({doc:{...this.doc,plan:this.host.plan()},dirty:this.dirty}));localStorage.setItem(this.key+'active',this.doc.id);}
    catch{this.message('Espace local indisponible. Enregistre le niveau au centre.');}}
  changed(){this.loading=(this.loading||0)+1;this.dirty=true;window.levelEditorDirty=true;this.cache();this.message('Brouillon modifié');this.list();}
  list(){
    const items=new Map(this.summaries.map(v=>[v.id,v.name]));
    try{for(let i=0;i<localStorage.length;i++){const k=localStorage.key(i);if(!k?.startsWith(this.key)||k===this.key+'active')continue;
      const d=this.local(k.slice(this.key.length));if(d?.doc&&(d.dirty||!items.has(d.doc.id)))items.set(d.doc.id,(d.doc.name||'Sans titre')+(d.dirty?' •':''));}}catch{}
    items.set(this.doc.id,(this.doc.name||'Sans titre')+(this.dirty?' •':''));
    options(by('library'),[...items].sort((a,b)=>a[1].localeCompare(b[1])),this.doc.id);
  }
  select(doc,dirty){
    this.host.load(doc.plan);by('recover').hidden=true;this.doc={schema:1,id:doc.id,name:doc.name,revision:doc.revision||null};
    by('level-name').value=doc.name;this.dirty=dirty;window.levelEditorDirty=dirty;this.cache();this.list();
    this.message(dirty?'Brouillon local':doc.revision?'Enregistré':'Nouveau niveau');
  }
  async init(){
    try{if(!this.api.connection){const r=await fetch(new URL('../connection.json',import.meta.url),{cache:'no-store'});this.api.connection=await r.json();}
      this.summaries=(await this.api.json('/api/levels')).levels;
    }catch{this.message('Bibliothèque distante indisponible');}
    let id;try{id=localStorage.getItem(this.key+'active');}catch{}
    if(id&&this.local(id)?.doc){await this.open(id);return;}
    if(this.summaries.length){await this.open(this.summaries.find(d=>d.id==='iron-live')?.id||this.summaries[0].id);return;}
    this.cache();this.list();
  }
  async open(id){
    if(this.saving)return;const serial=this.loading=(this.loading||0)+1;
    const cached=this.local(id),remote=this.summaries.find(v=>v.id===id);
    try{
      const doc=cached&&(cached.dirty||!remote||remote.revision===cached.doc.revision)?cached.doc:await this.api.json('/api/levels/'+encodeURIComponent(id));
      if(this.loading!==serial)return;this.select(doc,Boolean(cached?.dirty));
      if(cached?.dirty&&remote&&remote.revision!==cached.doc.revision){by('recover').hidden=false;this.message('Une autre révision existe. Le rechargement conserve une copie du brouillon.');}
    }catch(e){if(serial===this.loading){this.message(e.message);this.list();}}
  }
  create(duplicate){
    if(this.saving)return;this.loading=(this.loading||0)+1;this.cache();
    const d=this.fresh();d.name=duplicate?(this.doc.name.slice(0,108)+' · copie'):'Nouveau niveau';
    d.plan=duplicate?structuredClone(this.host.plan()):newLevelPlan(this.host.original());
    this.select(d,true);by('file-tools').open=false;
  }
  async save(){
    if(this.saving||!this.doc.name.trim()){if(!this.doc.name.trim())this.message('Donne un nom au niveau.');return;}
    this.saving=true;this.loading=(this.loading||0)+1;this.message('Enregistrement…');by('file-tools').open=false;for(const k of ['save','new-level','duplicate','library'])by(k).disabled=true;
    const payload={...this.doc,plan:structuredClone(this.host.plan())},snapshot=JSON.stringify(payload.plan);
    try{
      const stored=await this.api.write('/api/levels',{level:payload,expected:payload.revision});
      this.doc.revision=stored.revision;this.dirty=snapshot!==JSON.stringify(this.host.plan())||payload.name!==this.doc.name;
      if(!this.dirty){this.doc.name=stored.name;by('level-name').value=stored.name;}
      this.summaries=this.summaries.filter(d=>d.id!==stored.id).concat(stored);window.levelEditorDirty=this.dirty;this.cache();this.list();
      this.message(this.dirty?'Révision enregistrée · modifications locales':'Enregistré au centre');
    }catch(e){this.message(e.message);if(e.status===409)by('recover').hidden=false;}
    finally{this.saving=false;for(const k of ['save','new-level','duplicate','library'])by(k).disabled=false;}
  }
}
