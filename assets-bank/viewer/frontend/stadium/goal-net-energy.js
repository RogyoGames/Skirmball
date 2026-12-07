// Distances are measured along actual cords from the collision barycentre.
// Material choice only changes the drawing of the cached physical frames.
export function prepareNetPulse({mesh,rail},shot){
  const lengths=mesh.edges.map(([a,b])=>{
    const p=mesh.nodes[a],q=mesh.nodes[b];
    return Math.hypot(p.x-q.x,p.y-q.y,p.z-q.z);
  });
  const neighbours=mesh.nodes.map(()=>[]);
  mesh.edges.forEach(([a,b],e)=>{neighbours[a].push([b,lengths[e]]);neighbours[b].push([a,lengths[e]]);});
  const railStations=[0];
  for(let i=1;i<rail.length;i++)railStations.push(railStations[i-1]+Math.hypot(rail[i][0]-rail[i-1][0],rail[i][1]-rail[i-1][1]));
  const fastenings=[];
  mesh.nodes.forEach((p,node)=>{
    if(!p.pin || p.x<.5)return;
    let nearest=0;
    for(let i=1;i<rail.length;i++)if(Math.hypot(rail[i][0]-p.x,rail[i][1]-p.y)<Math.hypot(rail[nearest][0]-p.x,rail[nearest][1]-p.y))nearest=i;
    fastenings.push({node,station:railStations[nearest]});
  });
  const edge=shot.contactId,origin=shot.impact.u,[first,last]=mesh.edges[edge];
  const distances=mesh.nodes.map(()=>Infinity),visited=new Set();
  distances[first]=origin*lengths[edge];distances[last]=(1-origin)*lengths[edge];
  while(visited.size<distances.length){
    let next=-1;
    for(let i=0;i<distances.length;i++)if(!visited.has(i) && (next<0||distances[i]<distances[next]))next=i;
    visited.add(next);
    for(const [to,length] of neighbours[next])distances[to]=Math.min(distances[to],distances[next]+length);
  }
  const parts=[];
  for(const [i,[a,b]] of mesh.edges.entries()){
    const n=Math.max(2,Math.ceil(lengths[i]/.7));
    const boundaries=Array.from({length:n+1},(_,j)=>j/n);
    // A tiny contiguous piece on each side of the impact is present even in
    // the first paused contact image, independently of tessellation phase.
    if(i===edge){
      for(const offset of [-.65,-.27,0,.27,.65]){
        const u=origin+offset/lengths[i];if(u>0&&u<1)boundaries.push(u);
      }
      boundaries.sort((u,v)=>u-v);
    }
    for(let j=1;j<boundaries.length;j++){
      const start=boundaries[j-1],end=boundaries[j],mid=(start+end)/2;
      if(end-start<.00001)continue;
      let distance=Math.min(distances[a]+mid*lengths[i],distances[b]+(1-mid)*lengths[i]);
      if(i===edge)distance=Math.min(distance,Math.abs(mid-origin)*lengths[i]);
      parts.push({i,a:a*3,b:b*3,start,end,mid,distance,source:i===edge});
    }
  }
  const railParts=[];
  for(let i=1;i<rail.length;i++){
    const s=(railStations[i-1]+railStations[i])/2;
    const distance=Math.min(...fastenings.map(f=>distances[f.node]+Math.abs(s-f.station)));
    railParts.push({p:rail[i-1],q:rail[i],distance});
  }
  const strength=shot.power/100,speed=104+48*strength;
  function emission(age,distance,stretch=0,source=false){
    if(age<0||age>1.3)return 0;
    const local=age-distance/speed;
    const seed=source && distance<.66?(1-.47*distance/.66)*Math.exp(-age/.047):0;
    if(local<0)return seed;
    const gain=(.70+.30*strength)*Math.exp(-distance/160);
    const front=Math.exp(-local/(.034+.047*strength));
    const after=Math.min(.55,stretch*1.6)*Math.exp(-local/(.12+.09*strength));
    return Math.min(1,Math.max(seed,gain*(front+after)));
  }
  return {parts,railParts,distances,speed,emission,contact:shot.events.contact};
}
