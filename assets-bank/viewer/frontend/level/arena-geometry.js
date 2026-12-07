export const radians = degrees => degrees * Math.PI / 180;
export function contains(x,y,p) {
  let yes=false;
  for(let i=0,j=p.length-1;i<p.length;j=i++){
    const a=p[i],b=p[j];
    if((a[1]>y)!==(b[1]>y) && x<(b[0]-a[0])*(y-a[1])/(b[1]-a[1])+a[0])yes=!yes;
  }
  return yes;
}
export function portalPoint(g,x,y){
 const a=radians(g.a);return {x:g.x+x*Math.cos(a)-y*Math.sin(a),y:g.y+x*Math.sin(a)+y*Math.cos(a)};
}
export function roomPoint(g,p){
 const a=radians(g.a),x=p.x-g.x,y=p.y-g.y;return {x:x*Math.cos(a)+y*Math.sin(a),y:-x*Math.sin(a)+y*Math.cos(a)};
}
