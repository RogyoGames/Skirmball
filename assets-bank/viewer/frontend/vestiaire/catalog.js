export const teams = ['Aqua', 'Corail'];
export const colors = ['#37d5dc', '#f7be4f', '#ff84ad', '#85d88d'];
export const teamColors = ['#49d5dc', '#ff8876'];
const entries = [
  ['Fusil auto','Arme','Maintiens le tir pour suivre une cible en rafale.',[['Intervalle','0,121 s'],['Visée assistée','18 m']]],
  ['Impulsion','Projectile','Vise le sol et lance une grenade qui repousse à l’impact.',[['Intervalle','0,72 s'],['Visée au sol','9,54 m']]],
  ['Tourelle','Déploiement','Désigne un point où la tourelle se déploie et ouvre le feu.',[['Présence','14 s'],['Visée au sol','6,75 m']]],
  ['Pistolet','Arme','Tire à cadence modérée à courte distance.',[['Intervalle','0,29 s'],['Visée assistée','13 m']]],
  ['Drone','Déploiement','Déploie le drone. Change de mode pour le guider ou le rappeler.',[['Modes','Suivi / ordre / rappel'],['Visée au sol','11,03 m']]],
  ['Bouclier','Protection','Active le champ pour absorber les dégâts reçus.',[['Réserve','90 pts'],['Durée active','14 s'],['Recharge','8 s']]],
  ['Réflecteur','Protection','Oriente le champ vers les tirs à renvoyer.',[['Réserve','60 pts'],['Durée active','12 s'],['Recharge','8 s']]],
  ['Soin','Soutien','Active la réserve pour regagner progressivement de la vie.',[['Réserve','90 PV'],['Récupération','4,5 PV/s']]],
  ['Propulseur','Mobilité','Active une accélération temporaire pour traverser le terrain.',[['Durée','5 s'],['Recharge','10 s']]],
  ['Sniper','Arme','Ajuste ta visée et tire à longue distance.',[['Intervalle','0,72 s'],['Visée assistée','26 m']]]
];
export const regions = [[28,4,291,220],[360,4,599,220],[692,4,908,220],[994,4,1245,220],[1334,4,1546,220],[48,228,272,444],[366,228,593,444],[682,228,917,444],[1011,228,1229,444],[1305,228,1575,444]];
export const items = entries.map(([name, family, description, stats], id) => ({id, name, family, description, stats}));
export function icon(id) {
  const [x,y,right,bottom]=regions[id];
  return '<svg class="item-icon" aria-hidden="true" viewBox="'+[x,y,right-x,bottom-y].join(' ')+'"><image href="'+new URL('./media/CapacityIcons.png',import.meta.url)+'" width="1600" height="448"/></svg>';
}
export function defaultSetup(){
  return {scenario:'range', pilot:0, returnFire:false, seats:Array.from({length:4},()=>({kit:[0,1,7],slot:0,health:150,credits:10,offers:[2,4],prices:[5,5]}))};
}
export function loadSetup(key){
  try{
    const s=JSON.parse(localStorage.getItem(key));
    if(s && Array.isArray(s.seats)){s.returnFire??=false;for(const p of s.seats)p.health??=150;}
    const between=(v,b)=>Number.isInteger(v)&&v>=0&&v<=b;
    const valid=(a,n,b)=>Array.isArray(a)&&a.length===n&&a.every(v=>between(v,b));
    if(['range','match','door','dual'].includes(s.scenario)&&typeof s.returnFire==='boolean'&&between(s.pilot,3)&&s.seats?.length===4&&
      s.seats.every(p=>valid(p.kit,3,9)&&new Set(p.kit).size===3&&between(p.slot,2)&&between(p.health,150)&&p.health>=1&&between(p.credits,999)&&valid(p.offers,2,9)&&valid(p.prices,2,999)))return s;
  }catch{}
  return defaultSetup();
}
