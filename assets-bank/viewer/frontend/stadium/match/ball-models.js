// Coordinates describe the same physical shell in the portrait, glove and court views.
// A layer is [contour, fill, ink, pen width]. Curves use absolute point pairs.
const BallModels=(()=>{
  const suture='M-105 0 C-105 -6 -96 -12 -83 -21 C-56 -41 -30 -56 -2 -57 C25 -58 54 -46 82 -25 C94 -16 105 -8 105 -1 C105 6 95 14 82 24 C54 45 26 58 -1 58 C-28 58 -55 46 -82 26 C-95 16 -105 8 -105 0 Z';
  const hull='M-100 -15 Q-98 -26 -85 -36 C-64 -52 -51 -56 -27 -56 L42 -55 Q65 -54 80 -42 L95 -29 Q103 -22 103 -11 L103 10 Q103 21 93 29 L77 42 Q60 54 42 54 L-28 55 Q-53 56 -74 44 L-91 32 Q-102 24 -102 12 Z';
  const trilobe='M88 -2 C89 15 75 28 54 32 C32 36 17 42 0 53 C-20 66 -42 70 -58 60 C-73 51 -77 36 -74 17 C-72 5 -72 -5 -74 -17 C-78 -37 -73 -51 -60 -60 C-43 -72 -23 -67 -5 -56 C14 -44 30 -38 51 -34 C74 -30 87 -19 88 -2 Z';
  const designs=[
    {id:'reference',name:'Ballon actuel',glow:'#ffe3a3',finish:'duo',
      caption:'La coque du match, avec ses panneaux courbes et sa pointe relevée au pectoral.',
      note:'À la réception, observe la part de coque qui reste visible entre le gant et le casque.'},
    {id:'suture',name:'Suture',glow:'#ffe3a3',caption:'Deux pointes souples, une prise sombre et trois lacets ivoire.',
      note:'La prise court dans la longueur. Même enroulé contre le torse, le ballon garde un détail qui évoque le rugby.',
      span:105,squash:.25, layers:[
        [suture,'#eeb554'],
        ['M-99 5 C-66 26 -41 37 -9 38 C28 39 61 24 98 -2 Q102 -5 102 -1 Q100 8 81 22 C53 43 26 55 -1 55 C-35 54 -72 31 -99 8 Z','#cd8d41'],
        ['M-88 -12 C-58 -30 -33 -43 -3 -46 C26 -48 47 -39 65 -29 C39 -38 19 -40 -3 -38 C-31 -36 -62 -22 -83 -10 Q-90 -7 -88 -12 Z','#fad082'],
        ['M-100 0 Q-76 -1 -48 -8 M47 -9 Q75 -12 99 -5','none','#ac713b',3.3],
        ['M-52 -8 C-30 -19 9 -23 42 -18 Q50 -17 52 -12 Q53 -7 45 -5 C13 -7 -19 -4 -43 4 Q-52 7 -55 1 Q-58 -3 -52 -8 Z','#504839'],
        ['M-28 -12 Q-24 -6 -24 0 M-4 -16 Q1 -10 1 -4 M21 -17 Q26 -12 26 -6','none','#fff1c8',6.8],
        [suture,'none','#503f32',7.4]
      ]},
    {id:'hull',name:'Carène',glow:'#fff0cd',caption:'Une coque ivoire à bouts courts, avec un seul embout orange.',
      note:'L’embout donne un repère de rotation. Le grand panneau ivoire doit rester visible entre les tirs et les traînées.',
      span:103,squash:.22,layers:[
        [hull,'#344e55'],
        ['M-87 -26 Q-66 -49 -41 -50 L40 -50 Q51 -50 61 -46 C42 -35 29 -20 17 -4 Q6 13 -10 20 L-62 33 Q-76 25 -87 15 Q-94 6 -91 -6 Z','#e7e1c8'],
        ['M-56 38 L-10 26 Q13 20 24 2 Q41 -21 62 -39 L75 -37 L89 -24 Q94 -18 94 -12 L91 8 Q76 33 49 43 Q22 48 -20 48 Q-40 48 -56 38 Z','#b3c1b6'],
        ['M-96 -14 Q-90 -27 -71 -37 L-55 -44 Q-47 -46 -45 -41 Q-41 -27 -48 -11 L-62 26 Q-64 32 -70 30 L-86 21 Q-98 13 -96 -1 Z','#e88037'],
        ['M-89 -16 Q-78 -29 -62 -34','none','#ffbc75',4.4],
        ['M42 25 Q62 19 75 4 L83 -7','none','#536d6b',6.4],
        [hull,'none','#293e46',7.4]
      ]},
    {id:'trilobe',name:'Trilobe',glow:'#e3efa0',caption:'Trois coussinets citron autour d’une jonction en Y.',
      note:'Les trois appuis émoussés donnent un rythme au ballon qui tourne. C’est la forme à juger en priorité dans le creux du bras.',
      span:88,squash:.19,layers:[
        [trilobe,'#35483f'],
        ['M-65 -19 C-69 -36 -66 -47 -56 -54 C-43 -63 -28 -60 -10 -49 L16 -35 Q23 -31 17 -25 Q4 -8 -9 -6 L-58 -7 Q-64 -8 -65 -19 Z','#d9e779'],
        ['M-64 13 Q-63 7 -55 7 L-13 7 Q0 9 10 21 L19 32 Q22 37 15 41 L-8 54 Q-37 70 -55 53 Q-69 45 -64 13 Z','#acc452'],
        ['M33 -28 Q39 -32 51 -28 C70 -25 80 -15 81 -4 C83 9 70 21 55 25 L37 30 Q31 31 26 24 L9 6 Q4 -1 11 -9 Z','#e7ef93'],
        ['M-54 -44 Q-45 -53 -34 -50 M48 -22 Q60 -22 67 -15','none','#f8f6c4',4.0],
        [trilobe,'none','#34443c',7.0]
      ]}
  ];
  let selected=designs[0];
  const known=new Map(designs.map(model=>[model.id,model]));
  // The surface shifts slightly towards the near cap as the nose rises.
  // Outlines and seams use the same projection so the ink stays on the shell.
  function project(path,model,lift){
    let axis=0,x=0;
    return path.replace(/-?(?:\d*\.)?\d+/g,word=>{
      const v=Number(word);
      if(axis===0){
        axis=1;x=v;
        return (.1*(x*(1-model.squash*lift)+model.span*.065*lift*(1-(x/model.span)**2))).toFixed(3);
      }
      axis=0;
      return (.1*(v*(1+.018*lift)-.026*lift*x)).toFixed(3);
    });
  }
  const projections=new Map();
  function projected(model,lift){
    const step=Math.round(Math.max(0,Math.min(1,lift))*120),key=model.id+'/'+step;
    if(!projections.has(key)){
      projections.set(key,model.layers.map(([path,fill,edge='none',pen=0])=>{
        const d=project(path,model,step/120);
        return {d,form:new Path2D(d),fill,edge,width:pen/10};
      }));
    }
    return projections.get(key);
  }
  function draw(c,model,x,y,yaw,lift){
    c.save();c.translate(x,y);c.rotate(yaw);c.lineJoin=c.lineCap='round';
    for(const {form,fill,edge,width} of projected(model,lift)){
      if(fill!=='none'){c.fillStyle=fill;c.fill(form);}
      if(width){c.strokeStyle=edge;c.lineWidth=width;c.stroke(form);}
    }
    c.restore();
  }
  return {designs,get selected(){return selected;},select(id){selected=known.get(id)||designs[0];},projected,draw};
})();

export {BallModels};
