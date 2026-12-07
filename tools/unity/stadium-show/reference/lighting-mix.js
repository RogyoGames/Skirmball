import {neonDefaults} from './neon-wave.js';
import {timing} from './lighting-transition.js';
export const families={
  floor:'Terrain',stands:'Tribunes',heads:'Projecteurs mobiles',rim:'Néon supérieur',walls:'Feux des murs',
  gates:'Portes des robots',annex:'Portes sous les gradins',ground:'Spots au sol',approach:'Feux de seuil',
  lifts:'Trappes ordinaires',sockets:'Socles d’objectif',zones:'Limite de connexion',beacon:'Balise',
  props:'Moniteurs et rampe',ads:'Bandeau publicitaire'
};
export const effects={
  fixtures:'Onde sur les luminaires',floor:'Bain de lumière au sol',tiers:'Éclairage des gradins',
  rings:'Couronnes de lumière',crowd:'Ola du public'
};
export const waveCircuits=['rim','walls','gates','annex','ground','approach'];
const baseColours={
  match:[[90,'#fff4de'],[51,'#bccedd'],[88,'#ffe19b'],[83,'#ffb378'],[62,'#ff6654'],[72,'#ffe0a2'],[56,'#9bedd9'],[60,'#a2e3ca'],[64,'#ff8065'],[88,'#ffe8ac'],[63,'#a4e7cc']],
  night:[[37,'#a4bfda'],[38,'#93a5c1'],[93,'#b7eeff'],[67,'#8bd9df'],[76,'#ff625e'],[76,'#d1b3ff'],[68,'#85e3de'],[76,'#83decd'],[78,'#ff5f55'],[94,'#ffe4a0'],[76,'#a5e5ce']],
  copper:[[56,'#f3c6a9'],[34,'#ab9cc7'],[86,'#ffc177'],[85,'#ff916f'],[58,'#ff7b5b'],[75,'#ffc593'],[58,'#c7c9fa'],[70,'#efc097'],[68,'#ff775e'],[88,'#ffeda6'],[70,'#a6e2d4']]
};
const baseKeys=['floor','stands','heads','rim','walls','gates','ground','lifts','zones','beacon','props'];
export function baseMix(profile){
  const channels={};
  baseKeys.forEach((key,i)=>{
    const [level,color]=baseColours[profile][i];
    channels[key]={level,color,speed:100,depth:key==='rim'?78:52,pattern:'travel'};
  });
  for(const [key,base] of Object.entries({annex:'gates',approach:'ground',sockets:'lifts',ads:'props'}))channels[key]={...channels[base]};
  channels.ads.color='#eab18a';channels.zones.speed={match:100,night:85,copper:110}[profile];channels.zones.depth=85;
  for(const key of ['rim','zones'])Object.assign(channels[key],neonDefaults[key]);
  const makeHead=color=>({on:true,color,level:channels.heads.level,width:18,aim:'sweep',speed:100,x:50,y:50});
  const heads=[makeHead(channels.heads.color),makeHead({match:'#a7e6ed',night:'#f4bdde',copper:'#dfc9ff'}[profile])];
  delete channels.heads;
  const fx={};
  for(const id of Object.keys(effects)){
    fx[id]={on:false,level:100,origin:'beacon',x:50,y:50,speed:20,loop:false,period:7};
  }
  Object.assign(fx.fixtures,{pattern:'travel',beat:1.9,count:2,gap:.69,width:7.8,targets:[...waveCircuits]});
  Object.assign(fx.floor,{color:'#43ee82'});Object.assign(fx.tiers,{color:'#67f5a1'});
  Object.assign(fx.rings,{color:'#8bffae',count:2,gap:.69,width:2.4,clip:true});
  Object.assign(fx.crowd,{hold:2.4});
  return {transition:timing(),channels,heads,fx,direction:1,glow:{match:30,night:37,copper:34}[profile],duration:0};
}

const victoryColours={floor:'#58ee92',stands:'#67f5a1',rim:'#62ff97',walls:'#2cff80',gates:'#79ffa7',
  annex:'#79ffa7',ground:'#65ff95',approach:'#65ff95',lifts:'#8cf4b4',sockets:'#8cf4b4',zones:'#50ff89',beacon:'#d5ffcc',props:'#72ed9c',ads:'#72ed9c'};

// A recall writes the same fields that the operator edits. Renderers only see the resulting mix.
export function broadcastMix(id,base,score){
  const mix=structuredClone(base),ch=mix.channels;
  mix.transition=structuredClone(score.presets[id]);
  mix.fx=baseMix('match').fx;
  const fx=mix.fx;
  if(id==='victory'){
    mix.duration=6.2;
    for(const [key,color] of Object.entries(victoryColours)){
      ch[key].color=color;ch[key].level=Math.min(100,Math.round(ch[key].level*(key==='stands'?1.65:1.24)));
    }
    mix.heads.forEach((h,i)=>{h.aim='player';h.color=i?'#d9ffdb':'#88ffb2';h.level=Math.min(100,Math.round(h.level*1.24));});
    for(const track of Object.values(fx))track.on=true;
  }else if(id==='danger'){
    mix.duration=0;
    for(const [key,color] of Object.entries({zones:'#ff5248',walls:'#ff4943',gates:'#ff765a',annex:'#ff765a',rim:'#de755d'}))ch[key].color=color;
    for(const key of ['floor','stands'])ch[key].level=Math.round(ch[key].level*.66);
    mix.heads.forEach((h,i)=>{h.color=i?'#b6d6ef':'#ffc2a3';});
    Object.assign(fx.fixtures,{on:true,pattern:'pulse'});
  }else if(id==='explosive'){
    mix.duration=5.4;
    for(const [key,color] of Object.entries({zones:'#ffa775',rim:'#ff94bc',walls:'#ffba70',ground:'#f7a7ca',approach:'#f7a7ca'}))ch[key].color=color;
    mix.heads.forEach((h,i)=>{h.aim='action';h.color=i?'#ff8ab7':'#ffe5a0';});
    for(const key of ['fixtures','rings','crowd'])Object.assign(fx[key],{on:true,origin:'player',speed:20.7});
    Object.assign(fx.rings,{color:'#ffa6b7',clip:false});fx.crowd.hold=1.25;
  }else throw Error('Unknown broadcast cue');
  return mix;
}
