// Rasterize the original vector poses once. Seats in every row share this sheet.
const tile=128, worldSize=20, variants=16, columns=variants+1;
const poses=['','-lean','-stand','-cheer'];

export class StadiumAudience {
  constructor(canvas){
    this.canvas=canvas;this.ctx=canvas.getContext('2d',{willReadFrequently:true});
  }
  async prepare(defs){
    const xml=new XMLSerializer(),symbols=[...defs.children].filter(n=>n.id==='stadium-chair'||n.id.startsWith('fan'));
    let tiles='';
    for(const [row,pose] of poses.entries())for(let i=0;i<columns;i++){
      const fan=i===variants?'':'<use href="#fan'+i+pose+'" transform="scale(1.58) translate(0 .35)"/>';
      tiles+='<g transform="translate('+((i+.5)*worldSize)+' '+((row+.5)*worldSize)+')"><use href="#stadium-chair"/>'+fan+'</g>';
    }
    const markup='<svg xmlns="http://www.w3.org/2000/svg" width="'+(tile*columns)+'" height="'+(tile*poses.length)+'" viewBox="0 0 '+worldSize*columns+' '+worldSize*poses.length+'"><defs>'+symbols.map(n=>xml.serializeToString(n)).join('')+'</defs>'+tiles+'</svg>';
    const url=URL.createObjectURL(new Blob([markup],{type:'image/svg+xml'}));
    try{
      const image=new Image();image.src=url;await image.decode();
      this.sheets=[];
      for(const size of [16,32,64,tile]){
        const sheet=document.createElement('canvas');sheet.width=columns*size;sheet.height=poses.length*size;
        const ctx=sheet.getContext('2d',{willReadFrequently:true});ctx.imageSmoothingQuality='high';
        ctx.drawImage(image,0,0,sheet.width,sheet.height);
        this.sheets.push({sheet,size});
      }
    }finally{URL.revokeObjectURL(url);}
  }
  paint(seats){
    const ctx=this.ctx;
    if(!this.sheets)return;
    const transform=ctx.getTransform(),scale=transform.a;
    const {sheet,size}=this.sheets.find(entry=>entry.size>=worldSize*scale)||this.sheets.at(-1);
    ctx.resetTransform();ctx.clearRect(0,0,this.canvas.width,this.canvas.height);
    for(const s of seats){
      const x=transform.e+scale*s.x,y=transform.f+scale*s.y;
      if(x<-20*scale||y<-20*scale||x>this.canvas.width+20*scale||y>this.canvas.height+20*scale)continue;
      ctx.setTransform(scale*s.cos,scale*s.sin,-scale*s.sin,scale*s.cos,x,y);
      const variant=s.full?s.fan:variants;
      ctx.drawImage(sheet,variant*size,poses.indexOf(s.pose)*size,size,size,-worldSize/2,-worldSize/2,worldSize,worldSize);
    }
    ctx.setTransform(transform);
  }
}
