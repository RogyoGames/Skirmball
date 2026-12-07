const BallFinishes=[
  {id:'plain',name:'Bord à bord',caption:'Le jaune doré rejoint le jaune paille sur un grand arc continu.',panel:'#f5e5b5',width:0},
  {id:'fine',name:'Filet gris',caption:'Un filet gris chaud souligne la courbure des deux panneaux.',panel:'#f5e5b5',width:.43},
  {id:'joint',name:'Joint large',caption:'La même courbe avec un joint gris presque aussi épais que le contour.',panel:'#f5e5b5',width:.88},
  {id:'pearl',name:'Blanc ivoire',caption:'Le joint large sur un ivoire plus clair, pour comparer les deux teintes.',panel:'#f5f0e1',width:.88}
];

// Walk the lower half of the actual four cubic shell edges, starting at its
// right side in camera space. Only the coloured panels rotate with the ball.
function lowerShellShade(contour,lift,yaw){
  const coords=contour.flat.map((v,i)=>v+(contour.tilted[i]-v)*lift);
  const start=Math.atan2(-5.85*Math.sin(yaw),(9.55-2.5*lift)*Math.cos(yaw));
  const points=[];
  for(let i=0;i<=24;i++){
    const turn=(2+(start+Math.PI*i/24)/(Math.PI/2)+4)%4;
    const edge=Math.floor(turn),k=edge*6,t=turn-edge,s=1-t;
    const coordinate=n=>s*s*s*coords[k+n]+3*s*s*t*coords[k+n+2]+3*s*t*t*coords[k+n+4]+t*t*t*coords[k+n+6];
    points.push([coordinate(0),coordinate(1)]);
  }
  const [right]=points,left=points.at(-1),belly=points[12];
  const bend=right.map((n,i)=>.28*(n+left[i])*.5+.72*belly[i]);
  const pair=p=>p.map(n=>n.toFixed(3)).join(' ');
  return 'M'+points.map(pair).join(' L')+' Q'+pair(bend)+' '+pair(right)+'Z';
}

export {BallFinishes, lowerShellShade};
