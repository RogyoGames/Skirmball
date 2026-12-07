function pathLine(c,pts,color,width=1){
  c.beginPath();pts.forEach(([x,y],i)=>i?c.lineTo(x,y):c.moveTo(x,y));c.strokeStyle=color;c.lineWidth=width;c.stroke();
}
function oval(c,x,y,rx,ry,fill){
  c.beginPath();c.ellipse(x,y,Math.max(.1,rx),Math.max(.1,ry),0,0,Math.PI*2);c.fillStyle=fill;c.fill();
}
function rounded(c,x,y,w,h,r,fill,edge,width=1){
  c.beginPath();c.roundRect(x,y,w,h,r);if(fill){c.fillStyle=fill;c.fill();}if(edge){c.strokeStyle=edge;c.lineWidth=width;c.stroke();}
}
const palette=['#83f0d2','#ff967f'];
const go=(x,y,n=1)=>{const length=Math.hypot(x,y)||1;return {x:x/length*n,y:y/length*n};};

export {pathLine, oval, rounded, palette, go};
