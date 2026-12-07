import {contains,roomPoint,portalPoint} from './arena-geometry.js';

function requireCheck(ok,message){if(!ok)throw Error(message);}
export function checkLayout(stadium){
  const {scene,stands}=stadium,gates=[...scene.doors,...scene.exploration];
  for(const g of gates){
    for(const seat of stands){
      const p=roomPoint(g,seat);
      requireCheck(!(Math.abs(p.x)<g.clear/2+5 && p.y<1 && p.y>-(g.seatExclusionDepth??83)),'Un siège empiète sur la porte '+(g.name||g.id)+'.');
    }
    if(!g.floors)continue;
    for(const side of [-1,1]){
      const front=portalPoint(g,side*11,18),back=portalPoint(g,side*11,-18);
      requireCheck(contains(front.x,front.y,scene.clearFloor)&&!contains(back.x,back.y,scene.clearFloor),'Le seuil traverse le terrain.');
    }
  }
  for(const f of scene.fixed)requireCheck(f.outline.every(p=>contains(...p,scene.clearFloor)),'Mobilier hors du terrain.');

}
async function raster(svg,width,height){
  svg.setAttribute('width',width);svg.setAttribute('height',height);
  const url=URL.createObjectURL(new Blob([new XMLSerializer().serializeToString(svg)],{type:'image/svg+xml'}));
  try{
    const img=new Image();img.src=url;await img.decode();
    const canvas=document.createElement('canvas');canvas.width=width;canvas.height=height;
    const ctx=canvas.getContext('2d',{willReadFrequently:true});ctx.drawImage(img,0,0,width,height);
    return ctx.getImageData(0,0,width,height).data;
  }finally{URL.revokeObjectURL(url);}
}
export async function inspectStadium(svg,stadium){
  checkLayout(stadium);
  const {scene}=stadium;
  const ids=new Set();
  for(const node of svg.querySelectorAll('[id]')){
    requireCheck(!ids.has(node.id),'Identifiant de dessin dupliqué : '+node.id);ids.add(node.id);
  }
  for(const use of svg.querySelectorAll('use[href^="#"]')){
    requireCheck(ids.has(use.getAttribute('href').slice(1)),'Pièce graphique introuvable.');
  }
  const [left,top,w,h]=scene.bounds,W=720,H=Math.round(W*h/w),sx=W/w,sy=H/h;
  const image=svg.cloneNode(true),noGates=svg.cloneNode(true),noSeats=svg.cloneNode(true);
  noGates.querySelector('#ports').remove();
  noSeats.querySelector('#audience').remove();
  // Rasterize the actual floor and its clipping path separately. A broken clip on the tiles
  // then leaves opaque pixels in the concavities even if the silhouette path itself is correct.
  const floor=svg.cloneNode(false),defs=document.createElementNS(svg.namespaceURI,'defs');
  defs.append(svg.querySelector('#stageCut').cloneNode(true));floor.append(defs,svg.querySelector('#court-surface').cloneNode(true));
  for(const copy of [image,noGates,noSeats,floor])copy.setAttribute('preserveAspectRatio','none');
  const [pixels,bare,emptySeats,mask]=await Promise.all([raster(image,W,H),raster(noGates,W,H),raster(noSeats,W,H),raster(floor,W,H)]);
  const offset=(x,y)=>4*(Math.floor((y-top)*sy)*W+Math.floor((x-left)*sx));
  let inside=0,outside=0,floorColours=0;
  const samples=new Set();
  for(let row=4;row<H-4;row+=5)for(let col=4;col<W-4;col+=5){
    const x=left+(col+.5)/sx,y=top+(row+.5)/sy,expected=contains(x,y,scene.boundary),i=4*(row*W+col);
    if([[-2,-2],[-2,2],[2,-2],[2,2]].some(([dx,dy])=>contains(x+dx/sx,y+dy/sy,scene.boundary)!==expected))continue;
    if(expected){
      inside++;requireCheck(mask[i+3]>245,'Trou visible dans le sol.');
      samples.add([pixels[i],pixels[i+1],pixels[i+2]].join(','));
      if(pixels[i+3]>245&&Math.abs(pixels[i]-pixels[i+1])>9)floorColours++;
    }else{
      outside++;requireCheck(mask[i+3]<8,'Le décor du terrain dépasse du contour.');
    }
  }
  requireCheck(inside>500&&outside>500&&samples.size>50&&floorColours>inside*.4,'Image de stade incomplète.');
  const gates=[...scene.doors,...scene.exploration];
  for(const gate of gates){
    let visible=0;
    for(let x=-gate.clear/2;x<=gate.clear/2;x+=2)for(let y=-7;y<=8;y+=2){
      const p=portalPoint(gate,x,y),i=offset(p.x,p.y);
      if(Math.max(...[0,1,2].map(c=>Math.abs(pixels[i+c]-bare[i+c])))>6)visible++;
    }
    requireCheck(visible>=15,'Porte masquée ou absente · '+(gate.name||gate.id));
  }
  const chairs=svg.querySelectorAll('#audience > [data-row]');
  requireCheck(chairs.length===stadium.stands.length,'Une rangée de sièges est absente.');
  for(const chair of stadium.stands){
    let visible=false;
    for(const dx of [-3,0,3])for(const dy of [-3,0,3]){
      const i=offset(chair.x+dx,chair.y+dy);
      if(Math.max(...[0,1,2].map(c=>Math.abs(pixels[i+c]-emptySeats[i+c])))>5)visible=true;
    }
    requireCheck(visible,'Un siège est masqué à '+Math.round(chair.x)+', '+Math.round(chair.y)+' (rang '+((chair.row??0)+1)+').');
  }
  return {inside,outside,gates:gates.length,seats:stadium.stands.length};
}
