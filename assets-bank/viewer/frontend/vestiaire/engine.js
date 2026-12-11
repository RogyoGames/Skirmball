import {createChallengerGeometry} from './geometry.js';

export class StudyMatch {
  async load(){
    const reply=await fetch(new URL('./match.wasm',import.meta.url));
    if(!reply.ok)throw Error('Le moteur de match est indisponible.');
    const rig={
      advance:(seat,ptr)=>{const a=this.actors[seat];a.frame.set(this.view(ptr,32));a.advance();},
      resolve:(seat,ptr)=>{const a=this.actors[seat];a.advance.resolve();this.view(ptr,9).set(a.frame.subarray(32,41));}
    };
    const {instance}=await WebAssembly.instantiate(await reply.arrayBuffer(),{rig,wasi_snapshot_preview1:{fd_close:()=>8,fd_seek:()=>8,fd_write:()=>8}});
    this.api=instance.exports;this.api._initialize();
    this.stations=[[],[]];this.gates=[];
  }
  view(ptr,count){return new Float32Array(this.api.memory.buffer,ptr,count);}
  reset(setup){
    this.setup=structuredClone(setup);this.pilot=setup.pilot;this.api.reset();
    this.actors=setup.seats.map(()=>{const frame=new Float32Array(41);return {frame,advance:createChallengerGeometry(frame.buffer,true)};});
    this.credits=setup.seats.map(s=>s.credits);this.sold=setup.seats.map(()=>[false,false]);this.previous=[0,0,0,0];this.focus=[false,false,false,false];
    this.routes=Array(4).fill(null);this.message=Array(4).fill('');this.detail=[0,0,0,0];this.clock=0;
    for(const [seat,s] of setup.seats.entries()){
      s.kit.forEach((id,slot)=>this.api.equip(seat,slot,id));this.api.select_slot(seat,s.slot);
      if(setup.scenario==='range')this.api.range_seat(seat,this.pilot);
      this.api.start_health(seat,s.health);
    }
    for(let team=0;team<2;team++)for(let i=0;i<4;i++){
      const a=this.view(this.api.station(team,i),4);this.stations[team][i]=[a[0],a[1]];this.gates[team]=[a[2],a[3]];
    }
    if(setup.scenario==='door')this.api.place(this.pilot,0);
    if(setup.scenario==='dual'){this.api.place(this.pilot,1);this.api.place((this.pilot+2)%4,1);}
    this.snapshot();
  }
  snapshot(){
    this.board=this.view(this.api.board(),14).slice();
    this.players=Array.from({length:4},(_,i)=>this.view(this.api.player(i),55).slice());
    this.objects=Array.from({length:4},(_,k)=>Array.from({length:this.board[8+k]},(_,i)=>this.view(this.api.object(k,i),k===2?10:6).slice()));
  }
  switchPilot(seat){this.pilot=seat;this.routes[seat]=null;this.previous.fill(0);this.focus.fill(false);}
  offer(seat){
    const p=this.players[seat];return p[33]&&p[42]>=0?p[42]%2:-1;
  }
  buy(seat){
    const p=this.players[seat], index=this.offer(seat), setup=this.setup.seats[seat];
    if(index<0){this.message[seat]='Approche-toi de ta borne et regarde-la.';return false;}
    const id=setup.offers[index],price=setup.prices[index];
    if(this.sold[seat][index])this.message[seat]='Offre achetée';
    else if(p.subarray(39,42).includes(id))this.message[seat]='Déjà équipé';
    else if(this.credits[seat]<price)this.message[seat]='Crédits insuffisants';
    else {
      this.api.equip(seat,p[38],id);this.sold[seat][index]=true;this.credits[seat]-=price;
      this.message[seat]='Achat effectué';this.snapshot();return true;
    }
    return false;
  }
  walkTo(seat,station){
    if(!this.players[seat][33])return;
    const [x,y]=station<0?[0,-.8]:this.stations[seat>>1][station];
    this.routes[seat]={points:[[0,this.players[seat][35]],[0,y]],face:station<0?0:Math.sign(x)};
    this.message[seat]='';
  }
  route(seat,c){
    const route=this.routes[seat],p=this.players[seat];
    if(!route)return;
    if(c.x||c.y||!p[33]){this.routes[seat]=null;return;}
    while(route.points.length){
      const [x,y]=route.points[0], dx=x-p[34], dy=y-p[35], d=Math.hypot(dx,dy);
      if(d>.15){c.x=dx/Math.max(.5,d);c.y=dy/Math.max(.5,d);return;}
      route.points.shift();
    }
    if(route.face && (this.offer(seat)<0 || p[36]*route.face<.94)){c.x=route.face*.55;return;}
    this.routes[seat]=null;
  }
  tick(controls){
    const pilot=this.pilot;let mask=0;
    for(let seat=0;seat<4;seat++){
      const p=this.players[seat];
      let c=controls[seat]||{x:0,y:0,a:0,b:0,held:0,focus:0,receiver:0};
      if(controls[seat]||seat===pilot||p[33])mask|=1<<seat;
      if(this.setup.scenario==='range'&&!controls[seat]&&seat!==pilot&&!p[33]){
        mask|=1<<seat;
        if(!p[32]&&p[26]>1.8)this.api.range_seat(seat,this.setup.pilot);
        if((seat>>1)!==(pilot>>1)){
          c.y=Math.sin(this.clock*1.2+seat)>0?.68:-.68;
          if(this.setup.returnFire){const target=this.players[pilot],dx=target[1]-p[1],dy=target[2]-p[2],d=Math.hypot(dx,dy)||1;c.a=dx/d;c.b=dy/d;c.held=16;}
        }
      }
      this.route(seat,c);
      const old=this.previous[seat],pressed=c.held&~old,released=old&~c.held;
      if(p[33]&&(pressed&4))this.buy(seat);
      this.api.input(seat,c.x,c.y,c.a,c.b,c.held,pressed,released,c.focus,c.focus>=44&&!this.focus[seat],c.receiver||0);
      this.previous[seat]=c.held;this.focus[seat]=c.focus>=44;
    }
    this.api.step(mask);this.clock+=1/120;this.snapshot();
  }
}
