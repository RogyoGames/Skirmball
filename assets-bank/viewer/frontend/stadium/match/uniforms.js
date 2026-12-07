class ChallengerUniforms {
  // The original uses the renderer's own materials, including its ivory shoulder plates.
  static presets = new Map([
    ['original', {label:'Bleu-gris d’origine', colors:null}],
    ['graphite', {label:'Graphite', colors:{helmet:'#27262f',shell:'#bd884d',cloth:'#51515c',clothDark:'#383642',stripe:'#efa94c'}}],
    ['ivory', {label:'Ivoire', colors:{helmet:'#e9e5d6',shell:'#c8c0ab',cloth:'#878c7d',clothDark:'#596459',stripe:'#a39171'}}],
    ['carmine', {label:'Carmin', colors:{helmet:'#b5283b',shell:'#ece2cb',cloth:'#bd474c',clothDark:'#79383e',stripe:'#ffbcaa'}}],
    ['coral', {label:'Corail', colors:{helmet:'#ffa99b',shell:'#ffc3af',cloth:'#bc5e57',clothDark:'#813e44',stripe:'#fff1d2'}}],
    ['tangerine', {label:'Mandarine', colors:{helmet:'#dc6919',shell:'#424954',cloth:'#ae6032',clothDark:'#754534',stripe:'#ffe0a6'}}],
    ['lemon', {label:'Citron', colors:{helmet:'#eeed55',shell:'#52615e',cloth:'#80835d',clothDark:'#565c49',stripe:'#777441'}}],
    ['lime', {label:'Anis', colors:{helmet:'#9cc747',shell:'#e0ecbc',cloth:'#648547',clothDark:'#475e45',stripe:'#eef6c9'}}],
    ['jade', {label:'Jade', colors:{helmet:'#258c60',shell:'#9ed9b7',cloth:'#459b73',clothDark:'#32684f',stripe:'#d9f1d0'}}],
    ['glacier', {label:'Glacier', colors:{helmet:'#86ddeb',shell:'#41647b',cloth:'#438eaa',clothDark:'#365e72',stripe:'#e1fbff'}}],
    ['cobalt', {label:'Cobalt', colors:{helmet:'#355cd0',shell:'#8eb7ce',cloth:'#587da9',clothDark:'#384c77',stripe:'#dce7ff'}}],
    ['amethyst', {label:'Améthyste', colors:{helmet:'#a381dd',shell:'#e0d9eb',cloth:'#8166a2',clothDark:'#50415e',stripe:'#f2e6ff'}}],
    ['plum', {label:'Prune', colors:{helmet:'#773577',shell:'#875875',cloth:'#ad8196',clothDark:'#693c58',stripe:'#ebc6d9'}}],
    ['fuchsia', {label:'Fuchsia', colors:{helmet:'#f054a6',shell:'#a24d73',cloth:'#bd5e91',clothDark:'#724361',stripe:'#ffe1e8'}}]
  ]);
  static storageKey='iron-live.ball-study.uniforms.v1';

  constructor(){
    this.teams=['original','coral'];
    try {
      const saved=JSON.parse(localStorage.getItem(ChallengerUniforms.storageKey));
      if(Array.isArray(saved)){
        this.teams=this.teams.map((fallback,i)=>ChallengerUniforms.presets.has(saved[i])?saved[i]:fallback);
      }
    } catch { /* Private previews can run without storage. */ }
  }
  get(team){
    return ChallengerUniforms.presets.get(this.teams[team]);
  }
  select(team,id){
    this.teams[team]=id;
    try { localStorage.setItem(ChallengerUniforms.storageKey,JSON.stringify(this.teams)); }
    catch { /* The active session still keeps its selection. */ }
  }
}

export {ChallengerUniforms};
