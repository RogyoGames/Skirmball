/* Grip displacement is measured in Challenger drawing units. The last channel
   drives the moving part on the item. Durations are independent of locomotion. */
const CapacityPoses = (() => {
  const profiles = {
    rifle: { label:'Fusil automatique', short:'Auto', color:'#eeb875', help:'Maintiens le tir pour suivre une cible en rafale, même en dash.', stowTime:.43, drawTime:.35, via:[20,7.6], dockAngle:1.36, support:[-3.1,-8.7], muzzle:[0,-24.8], lockMetres:12, cooldown:.121, grip:[8.1,-8.8] },
    sniper: { label:'Sniper à rails', short:'Sniper', color:'#e7eee2', help:'Un appui tire immédiatement. Anticipe la traversée du Rapide. Accroche jusqu’à 23 m dans le cadre commun.', stowTime:.48, drawTime:.36, via:[21,5], dockAngle:1.17, support:[-2.6,-14], muzzle:[0,-38], lockMetres:23, cooldown:.78, grip:[7.6,-8.5] },
    grenade: { label:'Lance-grenades à impulsion', short:'Impulsion', color:'#ff9678', help:'Sous L2, déplace le point de chute au stick droit. Tire par-dessus un couvert pour repousser un groupe.', stowTime:.46, drawTime:.36, via:[21,9], dockAngle:1.62, support:[-5,-6.8], muzzle:[0,-19.4], lockMetres:0, cooldown:.85, grip:[8.7,-9] },
    turret: { label:'Tourelle déployable', short:'Tourelle', color:'#73e5b3', help:'Choisis un sol libre sous L2 et lance le disque. Ta tourelle précédente assure le relais jusqu’à l’atterrissage.', stowTime:.32, drawTime:.24, via:[18,1], dockAngle:2.9, support:null, muzzle:[0,-3], lockMetres:0, cooldown:1.35, grip:[13,-9] },
    parry: { label:'Renvoyeur frontal', short:'Renvoi', color:'#c7a2ff', help:'L2 allume ou coupe l’arc frontal. Reprends ton arme pour diriger les renvois. Réserve de 40 points, 12 s de fonctionnement.', stowTime:.33, drawTime:.25, via:[16,4], dockAngle:2.65, support:null, muzzle:[0,-9], lockMetres:12, cooldown:1.8, grip:[10,-13] }
  };
  Object.assign(profiles,{
    pistol:{label:'Pistolet à plasma',short:'Pistolet',color:'#87d7f0',help:'R2 en semi-auto. Une boule ronde, un coup de poignet et une nouvelle occasion de te replacer.',stowTime:.30,drawTime:.23,via:[18,4],dockAngle:2.8,support:null,muzzle:[0,-15],grip:[11,-11],lockMetres:9,cooldown:.28},
    drone:{label:'Mini-robot ailier',short:'Ailier',color:'#ffca69',help:'L2 choisit Défensif, Offensif ou Rappel. R2 confirme. En offensif, déplace la zone au stick droit. Le dernier ordre continue avec ton arme en main.',stowTime:.34,drawTime:.22,via:[17,2],dockAngle:2.8,support:null,muzzle:[0,-5],grip:[12,-10],lockMetres:0,cooldown:.18},
    shield:{label:'Bouclier à plaques',short:'Bouclier',color:'#80bbff',help:'L2 allume ou coupe les plaques. Protection tout autour, 60 points et 14 s disponibles. Couper conserve les réserves. Recharge après épuisement.',stowTime:.37,drawTime:.29,via:[18,6],dockAngle:2.5,support:null,muzzle:[0,-6],grip:[10,-12],lockMetres:0,cooldown:8},
    heal:{label:'Kit de soin continu',short:'Soin',color:'#a7e887',help:'L2 ouvre ou ferme la fiole fixée au harnais. Elle rend 3 PV par seconde, même sous le feu. La réserve de 60 PV se conserve à l’arrêt.',stowTime:.34,drawTime:.26,via:[17,5],dockAngle:2.3,support:null,muzzle:[0,-7],grip:[11,-9],lockMetres:0,cooldown:1},
    boost:{label:'Booster de vitesse',short:'Booster',color:'#ffad56',help:'L2 déclenche 5 s de survitesse. Change de capacité et continue ta course. Recharge de 10 s après la poussée.',stowTime:.33,drawTime:.26,via:[18,4],dockAngle:2.55,support:null,muzzle:[0,-8],grip:[10,-10],lockMetres:0,cooldown:10}
  });
  // Each board has its own beat, silhouette and mechanical response.
  const boards = {
    rifle:{ labels:['Épauler','Percussion','Rappel','Reprise'], keys:[[0,0,0,0,0],[.022,0,2.4,.013,1],[.060,0,1.2,0,.4],[.121,0,0,0,0]] },
    sniper:{ labels:['Aligner','Recul sur rail','Amortir','Réaligner'], keys:[[0,0,0,0,0],[.048,1.2,7,.065,1],[.20,1,4.2,.045,.85],[.45,-.5,-.4,-.014,.18],[.78,0,0,0,0]] },
    grenade:{ labels:['Caler','Éjection','Indexer le barillet','Ressaisir'], keys:[[0,0,0,0,0],[.075,2.3,4,.23,.12],[.23,1.5,2,.29,.45],[.46,-1.2,-1,-.07,1],[.76,0,0,0,0]] },
    turret:{ labels:['Armer le bras','Lâcher le disque','Accompagner','Saisir le suivant'], keys:[[0,2,2,.32,0],[.095,5,4,.77,.24],[.18,-4,-7,-.60,1],[.29,-3,-5,-.43,.68],[.52,0,0,0,0]] },
    parry:{ labels:['Présenter','Ouvrir les ailettes','Encaisser','Rabattre'], keys:[[0,0,0,0,0],[.12,-4,-3,-.25,.64],[.24,-6,-5,-.36,1],[.42,-6,-5,-.36,1]] }
  };
  Object.assign(boards,{
    pistol:{labels:['Pointer','Fouetter','Absorber','Reprendre'],keys:[[0,0,0,0,0],[.04,2,4.6,.27,1],[.13,1,1.3,-.08,.32],[.27,0,0,0,0]]},
    drone:{labels:['Présenter','Désigner','Transmettre','Relâcher'],keys:[[0,1,0,.09,0],[.10,-3,-5,-.36,.55],[.23,-4,-7,-.45,1],[.45,0,0,0,0]]},
    shield:{labels:['Saisir','Armer','Emboîter','Relâcher'],keys:[[0,0,0,0,0],[.12,-4,-1,-.28,.25],[.28,-2,-4,-.17,1],[.49,0,0,0,.25]]},
    heal:{labels:['Présenter','Amorcer','Pomper','Relâcher'],keys:[[0,0,0,0,0],[.14,-3,3,-.25,.25],[.29,-4,1,-.31,1],[.47,0,0,0,0]]},
    boost:{labels:['Saisir','Enclencher','Pousser','Libérer'],keys:[[0,0,0,0,0],[.05,2,2,.19,.3],[.13,-2,-4,-.35,1],[.33,0,0,0,0]]}
  });
  function sample(id,age){
    const keys=boards[id].keys;
    if(!Number.isFinite(age))return [0,0,0,0];
    const end=keys.findIndex(k=>k[0]>=age);
    if(end<0)return keys.at(-1).slice(1);
    if(end===0)return keys[0].slice(1);
    const a=keys[end-1],b=keys[end],u=(age-a[0])/(b[0]-a[0]),t=u*u*(3-2*u);
    return a.slice(1).map((v,i)=>v+(b[i+1]-v)*t);
  }
  return {profiles,boards,sample};
})();

export {CapacityPoses};
