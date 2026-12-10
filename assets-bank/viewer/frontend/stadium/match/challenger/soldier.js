import {between, heading} from '../athlete.js';
import {CapacityArt} from './capacity-art.js';
import {TrialEquipment} from './equipment.js';
import {TrialRig} from './rig.js';
import {SuitHardware} from './suit-hardware.js';
import {Handling} from '../handling.js';
/* One overhead vector drawing for game, magnifier and Illustrator boards. */
const TrialSoldier = (() => {
  const shapeCache=new Map();
  const colors={edge:'#283b42',cloth:'#607783',clothDark:'#475d65',glove:'#737369',gloveEdge:'#334346',
    shell:'#c9bfa5',helmet:'#405d68',stripe:'#b2b4a1',rim:'#414e50',steel:'#708685',steelEdge:'#34464b',rubber:'#344047',amber:'#c99161'};
  const rotate=(a,t)=>[a[0]*Math.cos(t)-a[1]*Math.sin(t),a[0]*Math.sin(t)+a[1]*Math.cos(t)];
  const add=(a,b)=>[a[0]+b[0],a[1]+b[1]];
  const mix=(a,b,t)=>[a[0]+(b[0]-a[0])*t,a[1]+(b[1]-a[1])*t];
  // Rounded drawing coordinates recur across limbs and animation frames.
  const decimals=[];
  function N(n){
    const value=Math.round(n*100),index=value+6400;
    if(index<0||index>12800)return String(value/100);
    return decimals[index]??(decimals[index]=String(value/100));
  }
  const P=p=>N(p[0])+' '+N(p[1]);

  // The sleeve tapers between circular cross-sections. Its straight sides
  // meet both circles tangentially, including when a link is foreshortened.
  function armLink(start,end,startRadius,endRadius){
    const dx=end[0]-start[0],dy=end[1]-start[1],length=Math.hypot(dx,dy);
    const arc=(radius,large,point)=>' A'+N(radius)+' '+N(radius)+' 0 '+large+' 1 '+P(point);
    if(length<=Math.abs(startRadius-endRadius)+.005){
      const center=startRadius>=endRadius?start:end,radius=Math.max(startRadius,endRadius);
      const left=[center[0]-radius,center[1]],right=[center[0]+radius,center[1]];
      return 'M'+P(left)+arc(radius,0,right)+arc(radius,0,left)+'Z';
    }
    const ux=dx/length,uy=dy/length;
    const along=(startRadius-endRadius)/length,across=Math.sqrt(1-along*along);
    const near=[along*ux+across*uy,along*uy-across*ux];
    const far=[along*ux-across*uy,along*uy+across*ux];
    const point=(center,radius,normal)=>[center[0]+radius*normal[0],center[1]+radius*normal[1]];
    const startNear=point(start,startRadius,near);
    return 'M'+P(startNear)+' L'+P(point(end,endRadius,near))+
      arc(endRadius,Number(endRadius>startRadius),point(end,endRadius,far))+
      ' L'+P(point(start,startRadius,far))+arc(startRadius,Number(startRadius>endRadius),startNear)+'Z';
  }

  // The receiver, ribbed fore-end and stock follow the bank's rifle-01 silhouette.
  const riflePaths=[
    ['M-2.7 2 H2.7 L4 9.5 L2.9 11 H-3.1 L-3.8 9.5Z','#b68658',1.45],
    ['M-1.6 -23.6 H1.6 V-11.4 H-1.6Z','#788f91',1.35],
    ['M-2.65 -24.8 H2.65 V-21.7 H-2.65Z','#becbc3',1.25],
    ['M-3.25 -16.3 L-1.8 -17.2 H1.9 L3.25 -16.2 L3.7 -5.2 H-3.7Z','#bf955d',1.45],
    ['M-2.4 -14.1 H2.4 M-2.6 -11.9 H2.6','none',.85],
    ['M-3.4 -7.2 L-2 -8.2 H2 L4 -6.6 V2.5 L2.7 4.1 H-2.8 L-4 2.7Z','#697e84',1.45],
    ['M-1.3 -6.1 H1.3 V.7 H-1.3Z','#88e0d1',.66],
    ['M-2.8 8.3 H2.8','none',1.05]
  ];
  const soleContour=new Float64Array([
    -3.75,3.46,
    -3.82,1.01,-4.59,-1.69,-4.60,-4.70,
    -4.60,-7.76,-3.25,-9.87,-.80,-9.97,
    1.84,-10.07,4.27,-8.24,4.56,-5.27,
    4.81,-2.61,3.89,.38,3.78,3.35,
    3.70,5.87,2.78,7.36,.10,7.40,
    -2.51,7.44,-3.67,6.04,-3.75,3.46
  ]);
  const toeContour=new Float64Array([
    -3.14,-5.15,
    -3.26,-6.76,-2.29,-8.33,-.80,-8.51,
    .74,-8.68,2.47,-7.65,2.98,-6.11,
    3.16,-5.53,3.05,-5.06,2.60,-5.22,
    .79,-5.89,-1.11,-5.89,-2.60,-4.94,
    -2.86,-4.78,-3.11,-4.83,-3.14,-5.15
  ]);
  const heelContour=new Float64Array([
    -2.48,4.59,
    -2.48,4.25,-2.22,4.17,-1.89,4.33,
    -.95,4.75,.48,4.84,1.47,4.56,
    1.81,4.46,2.00,4.59,1.94,4.89,
    1.74,5.59,.94,6.02,-.12,6.01,
    -1.44,6.00,-2.45,5.51,-2.48,4.59
  ]);
  const discharge={
    pistol:{reach:23,halfSpan:15},rifle:{reach:31,halfSpan:12},
    sniper:{reach:49,halfSpan:6}, grenade:{reach:19,halfSpan:13}, turret:{reach:0,halfSpan:0}, parry:{reach:0,halfSpan:0}
  };
  // Only fully open/closed poses have fixed contours. Intermediate grips keep their authored shape.
  const endpointGloves=new Array(4);
  function gloveContours(cup,held){
    const fixed=(cup===0||cup===1)&&(held===0||held===1);
    const index=2*cup+held;
    if(fixed&&endpointGloves[index])return endpointGloves[index];
    const point=(x,y,bentX,bentY)=>N(x+(bentX-x)*cup)+' '+N(y+(bentY-y)*cup);
    const hand='M-1.72 2.25'+
      ' C'+point(-2.10,1.98,-2.06,2.02)+' '+point(-2.16,1.22,-2.07,1.21)+' '+point(-2.48,.65,-1.96,.48)+
      ' C'+point(-3.17,.02,-1.75,-.82)+' '+point(-3.35-.18*held,-.92,-2.05,-2.03)+' '+point(-2.92-.18*held,-1.87,-2.83,-2.88)+
      ' C'+point(-2.56,-2.68,-3.50,-3.60)+' '+point(-1.75,-3.71,-4.25,-3.86)+' '+point(-.94,-3.94+.28*held,-4.16,-4.55)+
      ' C'+point(-.03,-4.22+.28*held,-4.06,-5.20)+' '+point(1.31,-4.29+.28*held,-3.32,-5.66)+' '+point(2.01,-3.65+.28*held,-2.58,-5.47)+
      ' C'+point(2.86,-2.91,-.64,-4.97)+' '+point(3.02,-1.10,1.65,-3.56)+' '+point(2.78,.26,2.43,-1.56)+
      ' C'+point(2.58,1.38,2.91,-.28)+' '+point(2.10,2.20,2.30,1.84)+' 1.30 2.46'+
      ' C.44 2.74 -1.03 2.73 -1.72 2.25Z';
    // The knuckle pad turns with the fingers. Its round ends sit inside
    // the glove ink even while the left palm opens to release the ball.
    const pad='M'+point(-1.73,-1.28,-2.48,-4.20)+
      ' C'+point(-1.42,-2.14,-1.76,-4.32)+' '+point(-.53,-3.05,.08,-3.31)+' '+point(.54,-3.09,.48,-2.44)+
      ' C'+point(1.15,-3.12,.73,-1.93)+' '+point(1.61,-2.83,.43,-1.57)+' '+point(1.64,-2.44,.02,-1.69)+
      ' C'+point(1.66,-2.09,-.63,-1.89)+' '+point(1.35,-2.01,-1.46,-2.98)+' '+point(.89,-1.99,-2.12,-3.29)+
      ' C'+point(-.08,-1.96,-2.68,-3.54)+' '+point(-.94,-1.39,-2.89,-4.04)+' '+point(-1.36,-1.05,-2.48,-4.20)+
      ' Q'+point(-1.80,-.81,-2.48,-4.20)+' '+point(-1.73,-1.28,-2.48,-4.20)+'Z';
    const result={hand,pad,fixed};
    if(fixed)endpointGloves[index]=result;
    return result;
  }

  function draw(s,emit,weapon=true){
    const R=s.solvedRig||TrialRig.solve(s),C=s.teamCloth?{...colors,...s.teamCloth}:colors;
    const muzzle=R.muzzle;
    const heat=Math.min(1,(s.flash||0)*1.45);
    const activePorts=heat?'rgb('+Math.round(51+158*heat)+' '+Math.round(80+172*heat)+' '+Math.round(88+167*heat)+')':'#335058';
    let layerName='body',widthScale=1;
    function put(d,fill,stroke,width,at=[0,0],rotation=0,scale=1,dynamic=false,layer=layerName){
      if(emit.placedPath){
        emit.placedPath(d,fill,stroke,width,at[0],at[1],rotation,scale,widthScale,dynamic);
        return;
      }
      emit({d,fill,stroke,width,x:at[0],y:at[1],rotation,scale,widthScale,dynamic,layer});
    }
    function link(a,b,r,s,fill,edge,width){
      if(emit.taperedLink){emit.taperedLink(a,b,r,s,fill,edge,width,widthScale);return;}
      put(armLink(a,b,r,s),fill,edge,width,[0,0],0,1,true);
    }
    function line(a,b,width,color){
      if(emit.inkLine){emit.inkLine(a,b,width,color,widthScale);return;}
      put('M'+P(a)+' L'+P(b),'none',color,width,[0,0],0,1,true);
    }
    function sleeve(a,b,start,end,fill,edge,width){
      const vx=b[0]-a[0],vy=b[1]-a[1],L=Math.hypot(vx,vy)||1,ux=vx/L,uy=vy/L;
      const side=(p,r)=>[p[0]-uy*r,p[1]+ux*r];
      const tip=(p,k)=>[p[0]+ux*k,p[1]+uy*k];
      const left=side(a,start),top=tip(a,-start*1.48),right=side(a,-start);
      const farRight=side(b,-end),bottom=tip(b,end*1.48),farLeft=side(b,end);
      if(emit.sleeve){emit.sleeve(left,top,right,farRight,bottom,farLeft,fill,edge,width,widthScale);return;}
      put('M'+P(left)+' Q'+P(top)+' '+P(right)+' L'+P(farRight)+' Q'+P(bottom)+' '+P(farLeft)+' Z',
        fill,edge,width,[0,0],0,1,true);
    }
    // Draw the sole and both inserts in the same boot coordinates. Foreshortening
    // happens around the ankle; the toe rolls inward as the foot leaves the floor.
    function boot(at,yaw,scale,fold,lift,side,ankle){
      const passing=lift*(.42+.58*fold);
      const toeScale=1-.17*fold-.24*passing,heelScale=1-.32*fold;
      const pivot=rotate([ankle[0]-at[0],ankle[1]-at[1]],-yaw);
      const dx=side*pivot[0]*(1/scale-1),dy=pivot[1]*(1/scale-heelScale);
      function contour(points,fill,edge,width){
        if(emit.foldedContour){
          emit.foldedContour(points,fill,edge,width,at,yaw,scale,side,dx,dy,passing,toeScale,heelScale);
          return;
        }
        const point=i=>{
          const x=points[i],y=points[i+1];
          return N(x+dx+Math.min(0,y)*.12*passing)+' '+N(y*(y<0?toeScale:heelScale)+dy);
        };
        let path='M'+point(0);
        for(let i=2;i<points.length;i+=6)path+=' C'+point(i)+' '+point(i+2)+' '+point(i+4);
        put(path+'Z',fill,edge,width,at,yaw,scale,true);
      }
      widthScale=side;
      contour(soleContour,C.rubber,'#222e32',1.52);
      contour(toeContour,'#84928b','none',0);
      contour(heelContour,'#bd9068','none',0);
      widthScale=1;
    }
    function clothedArm(a,side){
      const {shoulder,elbow,wrist}=a;
      // Fill the union in ink, then inset the same union for the cloth.
      // Both links share one elbow disk, so their end caps leave no seam.
      function sleeveSkin(margin,fill){
        const r=4.1+margin,s=3.45+margin,t=2.35+margin;
        if(emit.joinedLinks){emit.joinedLinks(shoulder,elbow,wrist,r,s,t,fill,widthScale);return;}
        put(armLink(shoulder,elbow,r,s)+armLink(elbow,wrist,s,t),fill,'none',0,[0,0],0,1,true);
      }
      sleeveSkin(.60,C.edge);
      sleeveSkin(-.55,C.cloth);
      let outside=rotate([side,0],R.chestYaw);
      if(a.triggerWeight){
        // Wrap the cloth inset around the forearm, even with the gun diagonal
        // across the body. A chest-aligned inset can turn edge-on into a hairline.
        const dx=wrist[0]-elbow[0],dy=wrist[1]-elbow[1],length=Math.hypot(dx,dy,1);
        outside=mix(outside,[-dy/length,dx/length],a.triggerWeight);
      }
      const panel=(t,edge)=>P([elbow[0]+(wrist[0]-elbow[0])*t+outside[0]*edge,
        elbow[1]+(wrist[1]-elbow[1])*t+outside[1]*edge]);
      put('M'+panel(-.03,1.00)+' Q'+panel(.04,2.52)+' '+panel(.21,2.39)+' L'+panel(.68,1.82)+
        ' Q'+panel(.48,.98)+' '+panel(.26,1.04)+' Q'+panel(.10,1.12)+' '+panel(-.03,1.00)+'Z',
        '#829598','none',0,[0,0],0,1,true);
      const cuff=mix(elbow,wrist,.70);
      sleeve(cuff,wrist,2.72,2.38,'#485d62',C.edge,.85);
      const held=side>0?1-R.release:R.supportWeight;
      const cup=side<0?(s.sport?.palmCup??(s.sport?.possessed?s.sport.tucked:0)):0;
      const turn=cup?R.ball.normal+Math.PI-a.handYaw:0;
      const yaw=cup?a.handYaw+cup*Math.atan2(Math.sin(turn),Math.cos(turn)):a.handYaw;
      widthScale=side;
      // The mitt narrows at the cuff. The tucked thumb joins the grouped
      // knuckles along one edge. The same palm wraps sideways around the shell.
      const contours=gloveContours(cup,held);
      put(contours.hand,C.glove,C.gloveEdge,1.12,wrist,yaw,1,!contours.fixed);
      put(contours.pad,'#aa9e83','none',0,wrist,yaw,1,!contours.fixed);
      widthScale=1;
    }
    function spar(a,b,side,upper){
      // These vertices are stored in the link's rest coordinates, then
      // projected. Their width axis is orthogonal to the real 3-D bone.
      const d=b.map((v,i)=>v-a[i]),len=Math.hypot(...d),unit=d.map(v=>v/len);
      const widthAxis=[side*(1-unit[0]**2),-side*unit[0]*unit[1],-side*unit[0]*unit[2]];
      const m=Math.hypot(...widthAxis)||1,n=widthAxis.map(v=>v/m);
      const xy=(u,h)=>P([a[0]+u*d[0]+h*n[0],a[1]+u*d[1]+h*n[1]]);
      const w=upper?2.45:1.82;
      const outline='M'+xy(.045,-w*.76)+' Q'+xy(.10,-w)+' '+xy(.24,-w)+
        ' L'+xy(.90,-w*.60)+' Q'+xy(1.02,-w*.56)+' '+xy(1.01,0)+
        ' Q'+xy(1.02,w*.64)+' '+xy(.89,w*.73)+' L'+xy(.22,w*1.10)+
        ' Q'+xy(.02,w*1.16)+' '+xy(0,w*.60)+' Q'+xy(-.035,0)+' '+xy(.045,-w*.76)+'Z';
      put(outline,upper?C.shell:C.steel,C.steelEdge,upper?1.38:1.28,[0,0],0,1,true);
    }
    for(const l of R.legs){
      layerName='body';
      const {side,foot}=l,at=foot.slice(0,2);
      const fleshHip=add(l.hip,[-side*3.1,-.35]),knee=add(l.knee,[-side*3.2,.35]);
      sleeve(fleshHip,knee,4.35,3.8,C.clothDark,C.edge,1.6);
      sleeve(knee,at,3.65,3.0,'#506068','#34434a',1.45);
      const bootScale=1-foot[3]*(.07+.08*s.run);
      boot(at,foot[2],bootScale,s.gesture[side<0?'foldLeft':'foldRight'],foot[3],side,l.ankle);
      // The cuff wraps the calf under the outer rail. Both ends enter the
      // same casting, even when the shin points directly at the camera.
      layerName='frame';
      const cuff=mix(l.knee,l.end,.65);
      const strapEnd=mix(knee,at,.65);
      link(add(strapEnd,[-side*2.7,.3]),cuff,1.95,1.85,'#88938a','#3e4c4e',1.03);
      spar(l.knee,l.end,side,false);spar(l.top,l.knee,side,true);
      const {base,pin,gland}=l.strut;
      // The casing is a solid part. Only the exposed polished rod length
      // varies as its pin moves with the shin. The brackets share its pins.
      line(mix(l.knee,l.top,14.75/20.8),base,2.1,'#455555');
      line(mix(l.knee,l.end,4.5/19.8),pin,2.0,'#455555');
      line(gland,pin,2.0,'#435353');
      // The polished shaft starts inside the collar and stops before the
      // bearing. End caps must not turn it into a bright dot at full compression.
      const shaft=Math.hypot(pin[0]-gland[0],pin[1]-gland[1]);
      if(shaft>2.65){
        const reveal=Math.min(1,(shaft-2.65)/1.20);
        line(mix(gland,pin,1.72/shaft),mix(gland,pin,1-.93/shaft),1.05*reveal,'#d7e1d3');
      }
      link(base,gland,1.58,1.46,'#738784','#3a4b4c',.94);
      // A low-profile knee guard covers the outside bearing. The shoe clamp
      // shares the actual end joint rather than a second decorative socket.
      widthScale=side;
      put('M-2.46 -.95 Q-2.45 -2.44 -.55 -2.76 Q1.29 -3.1 2.56 -1.96 Q3.47 -.98 2.96 .66 Q2.43 2.39 .47 2.58 Q-1.11 2.63 -2.08 1.64 Q-2.63 .74 -2.46 -.95Z',
        '#a9a08c','#4d5150',1.08,l.knee,foot[2]);
      put('M-.98 -1.05 Q.35 -1.77 1.52 -1.37','none','#ded0ad',.78,l.knee,foot[2]);
      put('M-2.90 -.57 C-2.65 -1.70 -1.89 -2.34 -.71 -2.39 C.61 -2.45 1.24 -1.94 1.31 -.91 C1.38 -.08 .98 .38 .12 .51 C-.78 .64 -2.02 .69 -2.57 .40 C-2.95 .20 -3.01 -.17 -2.90 -.57Z',
        '#87948e',C.steelEdge,1,l.end,foot[2]);
      widthScale=1;
    }
    layerName='body';
    put('M-9.96 -2.69 Q-10.00 -3.92 -8.91 -4.37 Q-4.71 -5.98 0 -5.50 Q4.77 -5.90 8.88 -4.05 Q10.01 -3.54 10.01 -2.37 L9.97 4.77 Q9.95 8.17 5.29 8.74 Q.09 9.16 -5.12 8.74 Q-9.91 8.21 -9.93 5.39Z','#4a5b60',C.edge,1.70,R.hip,R.pelvisYaw);
    put('M-11.65 -.72 Q-11.87 -1.55 -10.96 -2.03 L-9.46 -2.81 Q-8.75 -3.18 -7.91 -2.94 Q.04 -.84 7.94 -2.94 Q8.83 -3.18 9.67 -2.79 L11.01 -2.17 Q11.90 -1.75 11.63 -.71 L10.25 3.84 Q10.01 4.65 9.00 4.94 Q.10 7.47 -9.24 4.95 Q-10.21 4.67 -10.43 3.83Z','#727b70','#35474a',1.50,R.hip,R.pelvisYaw);
    widthScale=R.breadth;
    put('M-13.65 -6.5 Q-11 -10.3 -4 -10.7 L4.9 -10.5 Q10 -10.6 13.7 -6.2 L12.4 1.5 Q9.5 6.7 6.3 8.2 Q.8 9.5 -5.6 8.4 Q-10.4 6.6 -12.9 2.4Z',C.cloth,C.edge,2,R.chest,R.chestYaw);
    widthScale=1;
    // Flexible shoulder webbing ends at one lumbar drive, which belongs
    // to the pelvis. It can twist across the jersey during independent aim.
    layerName='frame';
    for(const [i,arm] of R.arms.entries()){
      const side=i*2-1;
      const a=add(arm.shoulder,rotate([-side*1.12,-.55],arm.plateYaw));
      const b=add(R.hip,rotate([side*7.45,3.65],R.pelvisYaw));
      sleeve(a,b,1.7,1.55,'#495657','#35464a',.9);
    }
    // One die-cast pelvic yoke spans the two upper bearings. The dark
    // opening exposes the harness between the two driven hip housings.
    put('M-11.75 -.9 Q-11.86 -2.82 -9.60 -3.18 Q-7.03 -3.60 -6.68 -.79 L-6.26 1.60 Q-5.78 4.52 -3.18 4.65 H3.18 Q5.78 4.52 6.26 1.60 L6.68 -.79 Q7.03 -3.60 9.60 -3.18 Q11.86 -2.82 11.75 -.9 L11.22 3.42 Q10.89 5.42 8.85 6.65 L6.28 8.22 Q4.50 9.31 2.95 9.31 H-2.95 Q-4.50 9.31 -6.28 8.22 L-8.85 6.65 Q-10.89 5.42 -11.22 3.42Z',
      '#a4aaa0','#38494b',1.55,R.hip,R.pelvisYaw);
    for(const side of [-1,1]){
      const origin=add(R.hip,rotate([side*9.15,1.1],R.pelvisYaw));
      widthScale=side;
      put('M-2.57 -2.62 Q-2.43 -4.62 -.35 -4.70 Q1.85 -4.96 2.77 -2.86 Q3.50 -1.02 3.08 1.30 Q2.81 3.70 .90 4.04 Q-1.70 4.36 -2.36 2.20 Q-3.13 -.02 -2.57 -2.62Z','#667b7a','#344549',1.32,origin,R.pelvisYaw);
      put('M.48 -2.86 Q1.72 -2.42 1.88 -.95','none','#ccbb94',1.02,origin,R.pelvisYaw);
      widthScale=1;
    }
    const pack=add(R.hip,rotate([0,5.7],R.pelvisYaw));
    put('M-5.2 -.70 Q-5.2 -3.55 -2.86 -3.73 H2.86 Q5.2 -3.55 5.2 -.70 V.86 Q5.08 3.56 2.75 3.60 H-2.75 Q-5.08 3.56 -5.2 .86Z','#566967','#344548',1.22,pack,R.pelvisYaw);
    put('M-3.35 -.8 H3.35 M-2.85 .85 H2.85','none','#95a599',.78,pack,R.pelvisYaw);
    const attachedHeal=s.healMount>.001,attachedBoost=s.thrust>.035;
    // The flask clips to the left belt bearing. The paired outlets sit on the
    // other side of the lumbar drive; the helmet and both arms pass over them.
    function mounted(origin,heading,scale){
      return (d,fill,edge,width,x,y,turn)=>put(d,fill,edge,width,
        add(origin,rotate([x*scale,y*scale],heading)),heading+turn,scale,true);
    }
    if(attachedHeal){
      const offset=rotate([-10.1,6.45],R.pelvisYaw);
      const socket=add(R.hip,offset),endYaw=R.pelvisYaw-.25;
      const progress=s.item==='heal'?s.healMount:1,ease=progress*progress*(3-2*progress);
      const at=mix(R.grip,socket,ease),heading=R.weaponAngle+ease*Math.atan2(Math.sin(endYaw-R.weaponAngle),Math.cos(endYaw-R.weaponAngle));
      SuitHardware.vial(mounted(at,heading,1-.11*ease),s.dose,s.healPulse,Math.sin(R.roll));
    }
    if(attachedBoost){
      const at=add(R.hip,rotate([4.3,8.35],R.pelvisYaw));
      SuitHardware.turbine(mounted(at,R.pelvisYaw,.99),s.thrust,s.move);
    }
    if(R.holster){
      put('M-3.5 -4.7 Q-5.3 -4.7 -5.3 -2.7 V1.1 Q-5.3 2.8 -3.4 2.8 H3.3 Q5.15 2.8 5.15 1.1 V-2.7 Q5.15 -4.7 3.3 -4.7Z',
        '#516764',C.steelEdge,1.05,R.holster.grip,R.holster.angle);
    }
    layerName='body';
    function equipment(){
      const {item,grip,weaponAngle:heading,travel:tucked}=R;
      if(item==='rifle'){
        for(const [d,fill,width] of riflePaths)put(d,fill,'#283d42',width,grip,heading,1,false,'rifle');
        if(heat)put('M-1.85 -24.05 H-.55 V-22.45 H-1.85Z M.55 -24.05 H1.85 V-22.45 H.55Z',activePorts,'none',0,grip,heading,1,false,'rifle');
      }else{
        const replenish=item==='turret'&&s.actionAge>=.155&&s.actionAge<.26?TrialEquipment.windowWeight(s.actionAge,.155,.26):1;
        if(replenish<.02)return;
        const inHand=(path,fill,edge,width,x,y,turn)=>{
          put(path,fill,edge,width,add(grip,rotate([x,y],heading)),heading+turn,replenish,false,item);
        };
        if(item==='heal'&&attachedHeal||item==='boost'&&attachedBoost){
          if(tucked<.75)SuitHardware.switchPad(inHand,item==='heal'?'#add28c':'#eeaf6a');
        }else CapacityArt.draw(item,s.action?.[3]||0,inHand,item==='heal'?s.dose:s.reserve);
      }
    }
    for(const [i,a] of R.arms.entries())clothedArm(a,i*2-1);
    // Both palms support the drawn weapon from below; the shoulder plates and helmet sit above it.
    if(weapon)equipment();
    if(R.holster){
      // The spring keeper belongs to the harness. The muzzle slides behind
      // its lip while the rear of the grip remains exposed for the draw.
      put('M-4.55 -2.7 Q-5 -2.7 -5 -.95 Q-5 .6 -4.1 .7 L-1.25 .65 Q-.45 .6 -.42 -.58 Q-.4 -1.8 -1.2 -1.98Z',
        '#9aa698',C.steelEdge,.8,R.holster.grip,R.holster.angle);
    }
    for(const [i,a] of R.arms.entries()){
      const side=i*2-1;
      widthScale=side;
      put('M-3.2 -2.10 Q-3.25 -4.0 -.85 -4.44 Q2.55 -4.97 4.05 -2.78 Q5.18 -.88 4.08 2.10 Q2.63 4.68 .15 4.62 Q-2.36 4.65 -2.76 2.25Z','#697b78','#34474a',1.18,a.shoulder,R.chestYaw);
      put('M-3.18 -2.83 Q-3.14 -4.19 -2.00 -4.60 L.12 -5.27 Q1.86 -5.69 3.45 -4.08 C4.82 -2.85 5.22 -1.23 4.47 .05 Q3.87 1.19 2.29 2.14 L.68 2.99 Q-.70 3.64 -1.96 2.53 Q-3.04 1.53 -3.12 .14Z',C.shell,C.rim,1.30,a.shoulder,a.plateYaw);
      put('M3.55 -2.71 Q4.63 -.80 2.89 .54 L1.50 1.46','none','#9c9886',.72,a.shoulder,a.plateYaw);
      widthScale=1;
    }
    // At chest height the carried ball is in front of the shoulder plates.
    // The helmet can still cross its near edge as the runner leans.
    Handling.drawHeld(s,R,put);
    const headYaw=s.twist+R.chestYaw*.34-s.twist*.34;
    const crown='M-9.23 -.67 C-9.35 -6.45 -6.71 -9.57 -2.04 -10.12 C2.23 -10.72 6.79 -9.46 8.47 -6.10 C9.33 -4.42 9.52 -1.51 9.43 1.73 C9.28 6.88 6.21 9.18 .85 9.47 C-4.56 9.70 -8.56 7.67 -9.13 3.56 Q-9.36 1.56 -9.23 -.67Z';
    const neck=add(R.head,[-3.5*Math.sin(R.roll),.82]);
    widthScale=R.breadth;
    // The lower helmet rim stays with the neck. As the crown rolls
    // inward its far cheek becomes visible in the overhead projection.
    put(crown,'#536c73','#2d434b',1.45,neck,headYaw);
    put(crown,C.helmet,'#293d45',1.85,R.head,headYaw);
    put('M-7.54 -1.01 C-7.12 -4.43 -5.08 -7.05 -2.17 -8.05 Q-.72 -8.57 .08 -8.10 Q.32 -7.76 -.79 -7.12 C-3.38 -5.90 -5.17 -3.54 -6.58 -.88 Q-7.50 .48 -7.54 -1.01Z','#223d49','none',0,R.head,headYaw);
    put('M-4.64 -.72 C-4.36 -2.53 -3.01 -4.56 -.94 -5.37 Q-.09 -5.66 .23 -5.20 Q.39 -4.76 -.30 -4.29 C-1.94 -3.16 -2.99 -1.67 -3.83 -.61 Q-4.65 .23 -4.64 -.72Z',C.stripe,'none',0,R.head,headYaw);
    widthScale=1;
    return {grip:R.grip,muzzle,restMuzzle:R.muzzle,weaponAngle:R.weaponAngle,elbow:R.arms[0].elbow,hand:R.arms[0].wrist,shoulder:R.arms[0].shoulder};
  }
  // Construct moving contours once per displayed pose. The two cameras
  // reuse the same vector paths at their own resolution.
  function prepare(pose){
    const paths=[];
    const {muzzle,restMuzzle,weaponAngle}=draw(pose,p=>{
      let form=p.dynamic?null:shapeCache.get(p.d);
      if(!form){form=new Path2D(p.d);if(!p.dynamic)shapeCache.set(p.d,form);}
      paths.push({...p,form});
    });
    return {paths,muzzle,restMuzzle,weaponAngle,discharge:discharge[pose.item||'rifle']??discharge.parry};
  }
  function paintPaths(ctx,paths,frameOnly=false){
    ctx.lineCap=ctx.lineJoin='round';
    function paintPath(p){
      const transformed=p.x!==0||p.y!==0||p.rotation!==0||p.scale!==1||p.widthScale!==1;
      if(transformed){
        ctx.save();ctx.translate(p.x,p.y);ctx.rotate(p.rotation);ctx.scale(p.scale*p.widthScale,p.scale);
      }
      if(p.fill!=='none'){ctx.fillStyle=p.fill;ctx.fill(p.form);}
      if(p.width){ctx.lineWidth=p.width;ctx.strokeStyle=p.stroke;ctx.stroke(p.form);}
      if(transformed)ctx.restore();
    }
    if(!frameOnly){paths.forEach(paintPath);return;}
    ctx.save();ctx.globalAlpha=.13;
    for(const p of paths)if(p.layer==='body')paintPath(p);
    ctx.restore();
    for(const p of paths)if(p.layer==='frame')paintPath(p);
  }
  function paint(ctx,pose,frameOnly=false){paintPaths(ctx,prepare(pose).paths,frameOnly);}
  return {riflePaths,draw,prepare,paintPaths,paint,landmarks:TrialRig.core};
})();

export {TrialSoldier};
