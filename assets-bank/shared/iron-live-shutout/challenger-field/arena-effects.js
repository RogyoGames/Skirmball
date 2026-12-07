/* Top-down field art. Movement and hit reactions read the same phase and
   radius used by combat; large accents finish before the next decision. */
(() => {
  const tau=Math.PI*2, clamp=n=>Math.max(0,Math.min(1,n)),cache=new Map();
  function shape(c,d,fill,edge='#273e43',w=1.35){
    let path=cache.get(d);if(!path){path=new Path2D(d);cache.set(d,path);}
    if(fill){c.fillStyle=fill;c.fill(path);}if(edge){c.strokeStyle=edge;c.lineWidth=w;c.stroke(path);}
  }
  function dot(c,x,y,r,fill){c.beginPath();c.arc(x,y,r,0,tau);c.fillStyle=fill;c.fill();}
  function turret(c,t){
    const age=t.age,drop=clamp(age/.13),open=clamp((age-.05)/.33),spring=Math.sin(open*Math.PI)*2;
    const spread=open*14+spring,head=clamp((age-.2)/.26),kick=t.flash||0;
    c.save();c.translate(t.x,t.y);c.lineJoin='round';c.lineCap='round';
    c.save();c.translate(1,2);c.scale(1,.78);dot(c,0,0,9+open*10,'#17333355');c.restore();
    for(let i=0;i<3;i++){
      c.save();c.rotate(i*tau/3+.48);c.translate(0,-spread);
      shape(c,'M-3.5 3.2 Q-4.9 .1 -4.5 -2.2 L-3.6 -7.5 Q-3.1 -10 0 -10 Q3.7 -10 3.9 -7.4 L3.1 -1.6 Q2.8 1.7 1.1 3.7 Q-1.6 6.7 -3.5 3.2Z','#395957');
      shape(c,'M-2.5 .8 Q-3 -1.1 -2.7 -4.2 Q-2.4 -7.4 .3 -7 Q1.8 -6.8 1.5 -4.7 L.85 -.1 Q.5 2 -1.3 2.4 Q-2.3 2.3 -2.5 .8Z','#a5d6ad','#395957',.8);
      shape(c,'M-4.1 -7.3 Q-3.8 -10.3 -.3 -10.5 Q2.9 -10.6 4 -8.5 Q5.2 -6 3.2 -5.6 Q.1 -6.3 -3.1 -5.7 Q-4.7 -5.9 -4.1 -7.3Z','#6aa18b');
      dot(c,.5,1.3,1.5,'#eed298');c.restore();
    }
    if(age>=.23&&age<.52){
      const pop=(age-.23)/.29;c.save();c.globalAlpha=(1-pop)*.9;
      for(let j=0;j<3;j++){c.save();c.rotate(j*tau/3+.48);c.translate(0,-17-pop*8);
        shape(c,'M-4 0 L-6 -3 L-2 -2 L-1 -5 L.6 -2 L4 -3 L2 0Z','#dfd1a2',null);c.restore();}c.restore();
    }
    c.scale(.83+.17*drop,.83+.17*drop);
    shape(c,'M-9.2 -1.8 C-8.8 -7.4 -4.3 -9.4 1 -9 C6.4 -9 10.1 -5 9.7 .7 C9.5 6.3 5.3 9.1 -.7 9 C-6.7 8.9 -10 4.7 -9.2 -1.8Z','#40615b');
    c.rotate(t.angle);c.translate(0,-head*1.6);c.scale(1+.14*head,1+.12*head);
    c.save();c.translate(0,kick*3.4);
    shape(c,'M3.3 -6.2 L4.4 -13.1 Q4.7 -15.6 6.1 -15 Q7.2 -14.8 7.1 -12.4 L6.9 -6 Q6.7 -4.6 5.4 -4.7 Q3.1 -4.8 3.3 -6.2Z','#657c78');
    shape(c,'M-2.9 -5.3 L-2.9 -16.9 Q-2.8 -20 0 -20.1 H1.8 Q4.7 -20.1 4.8 -17 L4.25 -6.7 Q4.1 -4.6 2.2 -4.4 H-1.2 Q-2.9 -4.4 -2.9 -5.3Z','#91b6a9');
    shape(c,'M-3.1 -16.2 Q-3.4 -20.1 -.8 -20.3 H2 Q5.1 -20.3 4.9 -17.1 Q4.9 -14.3 3.4 -14.3 H-1.4 Q-3.2 -14.3 -3.1 -16.2Z','#d4e5cf');
    shape(c,'M-.8 -16 Q-.8 -17.7 .6 -17.6 Q1.9 -17.4 1.8 -16 L1.5 -9 Q1.5 -7.9 .2 -8.1 Q-.8 -8.2 -.8 -9.2Z','#469a86',null);
    if(kick>.2){c.globalAlpha=kick;shape(c,'M-2 -20 Q-3 -25 0 -29 Q4 -25 3 -20Z','#c3fff4','#71ddc7',.7);}
    c.restore();
    shape(c,'M-7.5 -2.9 C-7.4 -7.4 -3.5 -9 1.2 -8.3 C5.9 -7.7 8 -4.4 7.1 -.2 C6.7 4.5 3.7 6.7 -1.4 6.5 C-6.2 6.5 -8.1 3 -7.5 -2.9Z','#9ed8ab');
    shape(c,'M-5.8 -3 Q-5.4 -6.5 -2 -6.2 Q.85 -6.3 1 -3.7 Q1.5 -1.1 -1 .2 Q-3.2 1.4 -5.5 .3 Q-6.5 -.3 -5.8 -3Z','#36555a');
    shape(c,'M-4.9 -3.5 Q-4 -5.4 -2.1 -5 Q-.4 -4.6 -1.8 -3.3 Q-3 -2.5 -4.5 -2.7 Q-5.4 -2.8 -4.9 -3.5Z','#d6fff0',null);
    shape(c,'M3.9 -3.5 Q4.3 -4.9 5.3 -4.2 Q6.3 -3.6 5.8 -1.6 L5.3 .8 Q5 2.8 3.6 2.3 Q2.9 2 3.1 .7Z','#d8be85',null);c.restore();
  }
  // Armoured ducted fans carry the hull. The gun and the notched round
  // casting turn together on a separate bearing above the fan bridge.
  function drone(c,u,job){
    if(!u)return;
    const sway=.34*Math.sin(u.age*6.4),chassis=u.hullYaw??u.bearing;
    c.save();c.translate(u.x+1.1,u.y+2.5);c.scale(1,.75);dot(c,0,0,11,'#17333342');c.restore();
    c.save();c.translate(u.x,u.y-1.6+sway);c.rotate(chassis);c.lineJoin=c.lineCap='round';
    shape(c,'M-9 -3 C-5 -5 5 -5 9 -3 L9 3 Q4 5 0 4 Q-5 5 -9 3Z','#667771','#354447',1.25);
    for(const side of [-1,1]){
      c.save();c.translate(side*8,.6);c.rotate(side*.095);
      shape(c,'M-3.85 -3.2 C-3.8 -6.2 -1.7 -7.3 .4 -7.2 C3.1 -7.1 4.1 -5.2 4.1 -2.6 V3 C4 6.1 2.3 7.3 -.1 7.3 C-2.6 7.3 -4.1 5.6 -4 3Z','#919b8d','#3c4b4a',1.22);
      shape(c,'M-2.6 -2.7 Q-2.7 -5.7 .1 -5.7 Q2.7 -5.5 2.7 -2.5 V2.7 Q2.5 5.6 0 5.6 Q-2.6 5.5 -2.6 2.6Z','#4e605c','#495751',.65);
      shape(c,'M-1.75 .25 Q-.1 -.95 1.65 -.3',null,'#a5ad97',.86);
      // Three fixed protective vanes over each impeller.
      for(const y of [-2.65,2.65]){c.save();c.translate(0,y);shape(c,'M-1.75 .25 Q-.1 -.95 1.65 -.3',null,'#a5ad97',.86);c.restore();}
      c.restore();
    }
    c.rotate(u.angle-chassis);
    c.save();c.translate(1.6,-7.0+(u.flash||0)*1.8);
    shape(c,'M-1.65 2.6 V-4.9 Q-1.65 -6.2 -.5 -6.2 H.8 Q1.8 -6.2 1.8 -4.85 V2.6Z','#758682','#344347',.95);
    shape(c,'M-1.9 -5.7 Q0 -6.35 2 -5.7 V-4.1 H-1.9Z','#bac0ac','#3c4d4c',.66);
    if(u.flash>.16){c.globalAlpha=u.flash;shape(c,'M-1.3 -6 Q-1.4 -10 .2 -13 Q2 -10 1.4 -6Z','#ffe3aa',null);}c.restore();
    c.save();c.scale(.151,.151);
    shape(c,'M-16 -46.25 C-12 -47.66 -10 -48 -8 -48 C-2 -48 -5 -34 3 -34 H20 C27 -34 25.5 -43 31 -43 C39 -43 48 -20 48 -1 A48 48 0 0 1 0 47 A48 48 0 0 1 -48 -1 A48 48 0 0 1 -16 -46.25Z','#bcaa7c','#4f554c',8);
    shape(c,'M-38 -19 C-34 -28 -28 -34 -19 -38',null,'#d4c59d',4);
    shape(c,'M-23 -21 Q-24 -28 -16 -29 H5 Q13 -29 14 -21 Q14 -13 7 -12 H-15 Q-23 -12 -23 -21Z','#455754',null);
    shape(c,'M-13 -21 H4',null,job==='attack'?'#ffcd83':'#b0e2d2',6);
    shape(c,'M14 23 l5 -6 M22 23 l5 -6',null,'#616856',3.6);
    shape(c,'M-22 8 h12 M-22 14 h7',null,'#f3e7c7',4);c.restore();c.restore();
  }
  // An opaque, torn silhouette first; the incandescent interior burns out before
  // the smoke rolls apart. Each plume has its own bearing, ignition and lift.
  const plumes=[
    [-.94,.76,.00,1.00],[.18,.81,.018,.84],[1.22,.96,.04,.96],[2.12,.70,.012,.82],
    [3.04,.89,.035,.92],[4.12,.68,.007,.84],[-.38,.20,.016,1.15],[2.3,.08,.04,1.04]
  ];
  const billow='M-14 .8 C-18 -3 -15 -10 -10 -10.6 C-10 -16.3 -3 -17 1 -13 C6 -17 13 -13.1 12 -8.7 C18 -8 19 -1 15.1 2.4 C18 9 10.1 13.1 5.8 11.6 C2.3 16 -4.8 14.2 -6.8 11.3 C-13.2 12.5 -17 6.3 -14 .8Z';
  const smokeLip='M-14 -.8 C-17.5 -6 -11.2 -13.1 -6.5 -11.6 C-2.7 -16.3 5.2 -15.1 6.7 -10.7 C10.4 -11.9 15.4 -8.7 14 -5.2 Q10 -8.2 7.1 -5.5 Q4.6 -11.4 -.8 -8.4 C-3.1 -5.6 -6.2 -7.4 -7.4 -6.3 Q-12.1 -5.9 -14 -.8Z';
  const mantle='M-12 1 C-14 -4 -10 -8 -6.7 -7.1 C-7.7 -12 -1.2 -14 2 -10 C6 -13 11 -9.9 10.2 -6 C15 -5.9 15 1.2 10.5 3.5 C9 8.6 2.5 9.3 -.7 6.1 C-7.7 10 -12.5 6 -12 1Z';
  const flame='M-8.8 2 C-11 -1 -8 -6 -4.8 -5.4 C-4.3 -9 .5 -10.5 2.1 -7.6 C6.3 -9.3 9.5 -5.6 7.9 -2.5 C12 .6 6.4 4.8 3.8 3.9 C.9 8.5 -2.4 3.7 -4.7 4.3 Q-8 5.3 -8.8 2Z';
  function blast(c,b){
    const age=b.age;if(age<0||age>=.70)return;
    const orientation=Math.sin(b.x*.13+b.y*.19)*1.7;
    c.save();c.translate(b.x,b.y);c.rotate(orientation);
    // The first impulse ejects hot tongues past the cloud. They collapse
    // lengthwise, leaving individually tumbling fragments on those bearings.
    if(age<.24){
      const push=1-Math.exp(-age*31),tail=clamp((.24-age)/.13);
      for(const [a,reach,width] of [[-.56,55,1.25],[1.28,48,.85],[3.62,58,1.05]]){
        c.save();c.rotate(a);c.translate(0,-reach*push);c.scale(width*tail,push*tail);
        shape(c,'M-.9 1 C-1.6 -2.4 .3 -3.4 1.65 -.6 C4 3.8 2.5 9.6 4.2 12.4 C7.2 11 8.25 14.5 6.35 18.2 Q3.6 23.8 5.2 30.4 Q.25 34.6 -5.6 32.5 Q-4 26.2 -5.7 21.2 C-7.9 15.8 -4.1 14.2 -3.65 12 Q-.4 8.7 -.9 1Z','#f5a063',null);
        shape(c,'M0 5 Q1.6 10 .8 17 Q3 16 3 18 Q2.2 23 3 27 L-2.8 30 Q-2.9 22 -1.3 18Z','#ffe7a4',null);c.restore();
      }
    }
    // Paint the whole mantle before its highlights so neighbouring lobes
    // share one mass and the front never becomes a necklace of discs.
    const blend=(a,b,t)=>'rgb('+a.map((v,i)=>Math.round(v+(b[i]-v)*t)).join(' ')+')';
    const cool=clamp((age-.17)/.23);
    const soot=blend([168,91,67],[92,106,100],cool),skin=blend([236,137,79],[139,138,117],cool);
    const hot=blend([255,238,167],[255,182,112],clamp(age/.29));
    for(let layer=0;layer<3;layer++)for(let i=0;i<plumes.length;i++){
      const [a,length,delay,mass]=plumes[i],t=age-delay;
      if(t<0)continue;
      const heat=clamp((.36-t)/.17);if(layer===2&&!heat)continue;
      const distance=FieldTools.front(t)*.60*length+Math.min(t,.52)*9;
      const spread=(.20+1.29*(1-Math.exp(-t*18)))*mass;
      c.save();c.translate(Math.sin(a)*distance,-Math.cos(a)*distance);c.rotate(a-.18+t*(i%2?.62:-.43));
      c.scale(spread,spread*(.79+.18*Math.sin(i)));
      c.globalAlpha=clamp((.69-t)/.29)*(layer===2?heat:1);
      if(layer===0)shape(c,billow,soot,null);
      else if(layer===1){shape(c,mantle,skin,null);if(cool>.12){c.globalAlpha*=cool*.73;shape(c,smokeLip,'#9b9d88',null);}}
      else shape(c,flame,hot,null);
      c.restore();
    }
    if(age<.235){
      const size=(.32+Math.min(1,age/.065)*1.44)*clamp((.24-age)/.13);
      c.save();c.scale(size,size);shape(c,billow,'#ffb965',null);shape(c,mantle,'#ffde87',null);shape(c,flame,'#fff6ca',null);c.restore();
    }
    for(let i=0;i<12;i++){
      const t=age-i%4*.014;if(t<=0||t>=.48)continue;
      const a=i*2.399+.17*Math.sin(i*1.6),travel=(1-Math.exp(-t*7))*(43+23*(i%4)/3);
      c.save();c.rotate(a);c.translate(.8*Math.sin(i),-travel);c.rotate(Math.sin(i)*t*5);
      const life=clamp((.48-t)/.2);c.globalAlpha=life;c.scale(.65+life*.35,life*(.6+1.2*Math.sin(i)**2));
      shape(c,'M-1.5 2.8 Q-1.9 1 -.9 -2.4 L.6 -4.9 Q2.2 -3.1 1.4 -.8Z',t<.17?'#ffdda0':'#b58262',null);c.restore();
    }c.restore();
  }
  function shield(c,f,b){
    if(f.open<.015)return;c.save();c.translate(b.x,b.y);c.globalAlpha=f.open;
    const radius=16+9*f.open;
    for(let i=0;i<8;i++){
      const a=i*tau/8+.18,delta=Math.atan2(Math.sin(f.impact-a),Math.cos(f.impact-a)),hit=f.kick*Math.max(0,1-Math.abs(delta)/.8);
      c.save();c.rotate(a);c.translate(0,-radius+hit*5);c.scale(.70+.49*f.open,1);
      shape(c,'M-7.5 .15 Q-7.2 -2.4 -4.6 -2.8 L2.7 -3.5 Q5.1 -3.7 7.25 -1.9 Q8.8 -.5 7.4 1 Q6.8 2 4.9 2.05 L-3.9 2.75 Q-7.2 2.9 -7.5 .15Z',hit>.25?'#d8fbff':'#87c9f49c','#517d9c',.85);
      shape(c,'M-5 -1.5 L3.5 -2.7 L6 -.9','',hit?'#f4fcff':'#c3e6f4',1.05);c.restore();
    }c.restore();
  }
  function reflector(c,f,b,heading){
    if(f.open<.015)return;c.save();c.translate(b.x,b.y);c.rotate(heading);c.globalAlpha=f.open;
    const span=1.33*f.open,impact=Math.atan2(Math.sin(f.impact-heading),Math.cos(f.impact-heading));
    c.beginPath();for(let i=0;i<=28;i++){const a=(2*i/28-1)*span,r=28-6*f.kick*Math.exp(-12*(a-impact)**2),x=Math.sin(a)*r,y=-Math.cos(a)*r;i?c.lineTo(x,y):c.moveTo(x,y);}
    c.strokeStyle='#7853a1';c.lineWidth=5;c.stroke();c.strokeStyle=f.kick>.3?'#faf0ff':'#d7b6ff';c.lineWidth=2.4;c.stroke();
    for(const side of [-1,1]){c.save();c.rotate(side*span);c.translate(0,-27);
      shape(c,'M-2 -2.8 Q-1.4 -4.9 .45 -4.8 Q1.4 -4.65 2.1 -2 L2.8 1 Q3.1 3 .65 4.5 Q-.6 5.2 -1.5 3.7 Q-2.6 1.5 -2 -2.8Z','#c1a0e3');c.restore();}
    c.restore();
  }
  function speedTrails(c,boost,body){
    const traces=boost.trails;
    if(traces.length<2)return;
    c.save();c.lineCap='round';
    for(const side of [-1,1]){
      for(let i=1;i<=traces.length;i++){
        const a=traces[i-1],b=i===traces.length?body:traces[i];
        if(Math.hypot(a.x-b.x,a.y-b.y)>20)continue;
        const fade=clamp(1-a.age/.18);c.globalAlpha=fade*.67;c.lineWidth=.6+1.6*fade;c.strokeStyle=side>0?'#ffc078':'#ffdf95';
        const outletX=(4.3+side*3.4)*TrialMotion.scale,outletY=15*TrialMotion.scale;
        c.beginPath();c.moveTo(a.x+Math.cos(a.yaw)*outletX-Math.sin(a.yaw)*outletY,a.y+Math.sin(a.yaw)*outletX+Math.cos(a.yaw)*outletY);
        c.lineTo(b.x+Math.cos(b.yaw)*outletX-Math.sin(b.yaw)*outletY,b.y+Math.sin(b.yaw)*outletX+Math.cos(b.yaw)*outletY);c.stroke();
      }
    }c.restore();
  }
  globalThis.ArenaEffects={turret,drone,blast,shield,reflector,speedTrails};
})();
