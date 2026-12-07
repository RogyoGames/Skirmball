const entrance={"interior":[[1.0,-13.0],[1.0,-11.4],[3.9,-11.4],[5.05,-10.25],[5.05,-3.55],[3.9,-2.4],[2.33,-2.4],[2.33,-0.65],[-2.33,-0.65],[-2.33,-2.4],[-3.9,-2.4],[-5.05,-3.55],[-5.05,-10.25],[-3.9,-11.4],[-1.0,-11.4],[-1.0,-13.0]],"mouthY":-13,"sillY":-0.65};

export const firstRouteNumber=10234;
export function routeNumber(text){
  return /^\d{1,6}$/.test(String(text)) && Number(text)>0 ? Number(text) : null;
}

// Trace the union on the exact rectangle boundaries, keeping the open floor on the right.
function floorContours(rectangles){
  const sorted=values=>[...new Set(values)].sort((a,b)=>a-b);
  const xs=sorted(rectangles.flatMap(r=>[r[0],r[2]])),ys=sorted(rectangles.flatMap(r=>[r[1],r[3]]));
  const stride=xs.length+1,occupied=new Set(),edges=new Map();
  for(const [left,top,right,bottom] of rectangles){
    for(let row=ys.indexOf(top);row<ys.indexOf(bottom);row++){
      for(let col=xs.indexOf(left);col<xs.indexOf(right);col++)occupied.add(row*stride+col);
    }
  }
  for(const cell of occupied){
    if(!occupied.has(cell-stride))edges.set(cell,cell+1);
    if(!occupied.has(cell+1))edges.set(cell+1,cell+1+stride);
    if(!occupied.has(cell+stride))edges.set(cell+1+stride,cell+stride);
    if(!occupied.has(cell-1))edges.set(cell+stride,cell);
  }
  const rings=[];
  while(edges.size){
    const first=edges.keys().next().value,ring=[];
    let vertex=first;
    do{
      ring.push([xs[vertex%stride],ys[Math.floor(vertex/stride)]]);
      const next=edges.get(vertex);edges.delete(vertex);vertex=next;
    }while(vertex!==first);
    rings.push(ring.filter(([x,y],i)=>{
      const prev=ring[(i+ring.length-1)%ring.length],next=ring[(i+1)%ring.length];
      return !(prev[0]===x && next[0]===x || prev[1]===y && next[1]===y);
    }));
  }
  return rings;
}

const worlds=[
  {id:'glass',label:'Serre',items:['Kit de soin','Gilet renforcé']},
  {id:'saloon',label:'Saloon',items:['Blindage','Pistolet lourd']},
  {id:'ice',label:'Halle',items:['Servomoteurs','Culasse rapide']}
];

export function generateRoute(number){
  if(routeNumber(number)!==number)throw Error('Invalid route number');
  let state=number;
  function integer(low,high){
    state=(state+0x6d2b79f5)>>>0;
    let bits=Math.imul(state^(state>>>15),1|state);
    bits^=bits+Math.imul(bits^(bits>>>7),61|bits);
    return low+Math.floor(((bits^(bits>>>14))>>>0)/4294967296*(high-low+1));
  }
  function shuffle(values){
    const result=[...values];
    for(let i=result.length-1;i>0;i--){
      const j=integer(0,i);[result[i],result[j]]=[result[j],result[i]];
    }
    return result;
  }
  const xs=[-integer(18,25),0,integer(18,25)],front=-integer(20,25);
  const middle=front-integer(16,23),ys=[front,middle,middle-integer(17,24)];
  const nodes=ys.flatMap(y=>xs.map(x=>[x,y]));
  const candidates=[];
  for(let i=0;i<nodes.length;i++){
    if(i%3<2)candidates.push([i,i+1]);
    if(i<6)candidates.push([i,i+3]);
  }
  // Connect every junction before adding one or two shortcuts.
  const components=nodes.map((_,i)=>i),links=[],spares=[];
  for(const [a,b] of shuffle(candidates)){
    const old=components[b],next=components[a];
    if(old===next){spares.push([a,b]);continue;}
    links.push([a,b]);
    components.forEach((value,i)=>{if(value===old)components[i]=next;});
  }
  links.push(...spares.slice(0,integer(1,2)));
  const widths=shuffle(links.map((_,i)=>i<2?integer(5,7):i===2?4:integer(2,3)));
  const passages=links.map(([a,b],i)=>({from:nodes[a],to:nodes[b],width:widths[i]}));
  passages.unshift({from:[0,entrance.mouthY],to:nodes[1],width:2});
  const degree=nodes.map((_,i)=>links.filter(link=>link.includes(i)).length);
  const places=shuffle(nodes.map((_,i)=>i).filter(i=>i!==1 && degree[i]<4));
  places.sort((a,b)=>Number(degree[b]===1)-Number(degree[a]===1));
  const sizes=shuffle([[integer(6,7),integer(5,7)],[integer(9,11),integer(7,9)],[integer(12,15),integer(10,13)]]);
  const rooms=shuffle(worlds).map((theme,i)=>{
    const node=places[i],[x,y]=nodes[node],[width,height]=sizes[i];
    const exits=links.filter(pair=>pair.includes(node)).map(([a,b])=>nodes[a===node?b:a]);
    const wall=[[0,-1],[1,0],[-1,0],[0,1]].find(([nx,ny])=>
      !exits.some(([u,v])=>Math.sign(u-x)===nx && Math.sign(v-y)===ny));
    return {...theme,x,y,width,height,wall};
  });
  const rectangles=rooms.map(r=>[r.x-r.width/2,r.y-r.height/2,r.x+r.width/2,r.y+r.height/2]);
  for(const passage of passages){
    const {from:[x,y],to:[u,v]}=passage;
    for(const room of rooms){
      if((room.x===x && room.y===y)||(room.x===u && room.y===v)){
        passage.width=Math.min(passage.width,(x===u?room.width:room.height)-1);
      }
    }
    const half=passage.width/2;
    rectangles.push(x===u?[x-half,Math.min(y,v),x+half,Math.max(y,v)]:
                          [Math.min(x,u),y-half,Math.max(x,u),y+half]);
  }
  for(const node of nodes){
    if(rooms.some(r=>r.x===node[0] && r.y===node[1]))continue;
    const half=Math.max(...passages.filter(p=>p.from===node || p.to===node).map(p=>p.width))/2;
    rectangles.push([node[0]-half,node[1]-half,node[0]+half,node[1]+half]);
  }
  // Bevel turns in the visible floor and its colliders together; keep the two jambs exact.
  const rings=floorContours(rectangles).map(ring=>ring.flatMap(([x,y],i)=>{
    if(y===entrance.mouthY)return [[x,y]];
    const [px,py]=ring[(i+ring.length-1)%ring.length],[nx,ny]=ring[(i+1)%ring.length];
    const bevel=Math.min(.65,Math.hypot(px-x,py-y)/3,Math.hypot(nx-x,ny-y)/3);
    return [[x+Math.sign(px-x)*bevel,y+Math.sign(py-y)*bevel],
            [x+Math.sign(nx-x)*bevel,y+Math.sign(ny-y)*bevel]];
  }));
  const boundary=rings.find(r=>r.some(([x,y])=>x===-1 && y===entrance.mouthY));
  const at=boundary.findIndex(([x,y])=>x===-1 && y===entrance.mouthY);
  const direction=boundary[(at+1)%boundary.length][1]===entrance.mouthY?-1:1;
  const branch=boundary.map((_,i)=>boundary[(at+direction*i+boundary.length)%boundary.length]);
  const closeWith=chain=>branch.concat(chain.slice(1,-1));
  const outline=closeWith(entrance.interior),islands=rings.filter(r=>r!==boundary);
  const left=Math.min(...outline.map(p=>p[0]))-2,top=Math.min(...outline.map(p=>p[1]))-2;
  const right=Math.max(...outline.map(p=>p[0]))+2;
  const crates=rooms.map(r=>{
    const [nx,ny]=r.wall;
    const x=r.x+(nx?-nx:1)*r.width*.19,y=r.y+(ny?-ny:-1)*r.height*.18;
    return {id:r.id,at:[x,y],items:r.items};
  });
  const furniture=rooms.filter(r=>r.width>=9).map(r=>[r.id==='saloon'?'spool':'cabinet',r.x-r.width/2+1.6,r.y+r.height/2-1.6]);
  return {number,name:'Parcours n° '+number,color:'#b8d3bc',sillY:entrance.sillY,outline,islands,
    rooms,passages,lanes:passages.map(p=>[p.from,p.to]),crates,furniture,
    signs:[[0,-7,'Sas'],...rooms.map(r=>[r.x,r.y-1,r.label])],mapBox:[left,top,right-left,5-top]};
}
