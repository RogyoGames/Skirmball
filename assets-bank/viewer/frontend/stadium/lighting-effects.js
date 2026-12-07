import {effects,families,waveCircuits} from './lighting-mix.js';

const fields={
  level:['Intensité',0,100,1,'%'],color:['Couleur','color'],
  origin:['Départ',{beacon:'Repère sportif',player:'Repère sélectionné',action:'Dernier but',centre:'Centre du terrain',point:'Point fixe'}],
  x:['Position horizontale',0,100,1,'%'],y:['Position verticale',0,100,1,'%'],
  speed:['Vitesse',2,45,.1,'m/s'],pattern:['Mouvement',{travel:'Propagation',pulse:'Pulsation simultanée'}],
  count:['Nombre de crêtes',1,5,1,''],gap:['Intervalle entre crêtes',.1,2.5,.01,'s'],
  width:['Largeur de la crête',.5,16,.1,'m'],beat:['Période de pulsation',.4,8,.1,'s'],
  hold:['Acclamation par rangée',.2,8,.1,'s'],clip:['Limiter les couronnes au terrain','checkbox'],
  loop:['Répéter cet effet','checkbox'],period:['Intervalle entre départs',1,30,.1,'s']
};
const byEffect={
  fixtures:['level','pattern','origin','x','y','speed','count','gap','width','beat','loop','period','targets'],
  floor:['level','color','origin','x','y','speed','loop','period'],tiers:['level','color','origin','x','y','speed','loop','period'],
  rings:['level','color','origin','x','y','speed','count','gap','width','clip','loop','period'],
  crowd:['level','origin','x','y','speed','hold','loop','period']
};
export class EffectPanel{
  constructor(desk){
    this.desk=desk;this.kind='fixtures';this.refs={};
    const el=desk.el,holder=el('fxParams');
    for(const [id,title] of Object.entries(effects))el('fxKind').add(new Option(title,id));
    el('fxKind').onchange=e=>{this.kind=e.target.value;this.sync();};
    el('fxOn').onclick=()=>{const f=this.current;desk.edit(()=>{f.on=!f.on;desk.restart(this.kind);});};
    el('fxReplay').onclick=()=>desk.edit(()=>desk.restart(this.kind));
    for(const [key,[title,kind,max,step,unit]] of Object.entries(fields)){
      const label=document.createElement('label'),id='fx-'+key;
      label.htmlFor=id;label.append(title);const select=typeof kind==='object';
      const input=document.createElement(select?'select':'input');input.id=id;
      let output=null;
      if(select){for(const [v,title] of Object.entries(kind))input.add(new Option(title,v));}
      else if(typeof kind==='number'){
        input.type='range';input.min=kind;input.max=max;input.step=step;
        output=document.createElement('output');label.className='range';label.append(output);
      }else input.type=kind;
      if(input.type==='color')label.className='tint';
      if(select||output){holder.append(label,input);}else{label.append(input);holder.append(label);}
      input.addEventListener(select||input.type==='checkbox'?'change':'input',()=>{
        const f=this.current;
        desk.edit(()=>{f[key]=input.type==='range'?Number(input.value):input.type==='checkbox'?input.checked:input.value;});
      });
      this.refs[key]={label,input,output,unit};
    }
    const group=document.createElement('fieldset');group.id='fxTargets';const legend=document.createElement('legend');legend.textContent='Circuits participants';group.append(legend);
    // Stadium uses the score's ground fixtures for its sports markings.
    this.targets={};for(const key of waveCircuits.filter(k=>['rim','walls','ground'].includes(k))){
      const label=document.createElement('label'),input=document.createElement('input');input.type='checkbox';
      label.append(input,key==='ground'?'Marquages sportifs':families[key]);group.append(label);this.targets[key]=input;
      input.onchange=()=>desk.edit(()=>{desk.mix.fx.fixtures.targets=waveCircuits.filter(k=>this.targets[k]?.checked??desk.mix.fx.fixtures.targets.includes(k));});
    }
    holder.append(group);this.group=group;
  }
  get current(){return this.desk.mix.fx[this.kind];}
  sync(){
    const f=this.current,el=this.desk.el,keys=byEffect[this.kind],pulse=this.kind==='fixtures'&&f.pattern==='pulse';
    el('fxKind').value=this.kind;el('fxOn').setAttribute('aria-pressed',String(f.on));
    el('fxOn').textContent=f.on?'Activé':'Activer';el('fxReplay').disabled=!f.on;
    for(const [key,{label,input,output,unit}] of Object.entries(this.refs)){
      const visible=keys.includes(key)&&!(['x','y'].includes(key)&&f.origin!=='point')&&!(key==='period'&&!f.loop)&&!(key==='beat'&&!pulse)&&
        !(pulse&&['origin','x','y','speed','count','gap','width','loop','period'].includes(key))&&!(key==='gap'&&f.count===1);
      label.hidden=!visible;input.hidden=!visible;if(!visible)continue;
      if(input.type==='checkbox')input.checked=f[key];else input.value=f[key];
      if(output)output.value=f[key].toLocaleString('fr-FR')+(unit?' '+unit:'');
    }
    this.group.hidden=!keys.includes('targets');
    if(!this.group.hidden)for(const [k,input] of Object.entries(this.targets))input.checked=f.targets.includes(k);
  }
}
