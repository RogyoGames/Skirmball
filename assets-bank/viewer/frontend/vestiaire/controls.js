const keys={Space:16,KeyE:1,KeyR:2,KeyG:4,Enter:4,ShiftLeft:8,ShiftRight:8,KeyC:32,KeyQ:64,KeyB:64,KeyN:128,BracketLeft:64,BracketRight:128};
export class Controls {
  constructor(canvas,game,arena,onDetails){
    this.canvas=canvas;this.game=game;this.arena=arena;this.onDetails=onDetails;
    this.down=new Set();this.buttons=0;this.detailLocks=[0,0,0,0];this.listeners=new AbortController();
    const listen=(target,type,fn)=>target.addEventListener(type,fn,{signal:this.listeners.signal});
    listen(canvas,'keydown',e=>{
      if(e.metaKey||e.ctrlKey||e.altKey)return;
      if(['PageUp','PageDown'].includes(e.code)){e.preventDefault();if(!e.repeat)this.onDetails(this.game.pilot,e.code==='PageDown'?1:-1);return;}
      if(e.code==='Escape'){canvas.blur();return;}
      if(e.code==='Tab')return;
      if(keys[e.code]||/^(Arrow|Key[AWZSDXFTY]|Digit[123])/.test(e.code)){
        e.preventDefault();this.down.add(e.code);
        if(!e.repeat&&e.code.startsWith('Digit'))game.api.select_slot(game.pilot,Number(e.code.at(-1))-1);
      }
    });
    listen(canvas,'keyup',e=>this.down.delete(e.code));listen(canvas,'blur',()=>this.clear());listen(window,'blur',()=>this.clear());
    listen(canvas,'contextmenu',e=>e.preventDefault());
    listen(canvas,'pointermove',e=>{this.point=this.position(e);});
    listen(canvas,'pointerleave',()=>{this.point=null;});
    listen(canvas,'pointerdown',e=>{
      canvas.focus({preventScroll:true});const [x,y]=this.position(e),hit=arena.roomHits?.find(h=>x>=h.x&&x<=h.x+h.w&&y>=h.y&&y<=h.y+h.h);
      if(hit){if(hit.seat===game.pilot||hit.team===(game.pilot>>1))game.walkTo(game.pilot,hit.station);return;}
      this.buttons|=1<<e.button;this.point=[x,y];canvas.setPointerCapture(e.pointerId);
    });
    listen(canvas,'pointerup',e=>{this.buttons&=~(1<<e.button);});listen(canvas,'pointercancel',()=>this.clear());
  }
  position(e){const r=this.canvas.getBoundingClientRect();return [e.clientX-r.left,e.clientY-r.top];}
  clear(){this.down.clear();this.buttons=0;this.point=null;this.detailLocks.fill(0);}
  read(){
    const pilot=this.game.pilot, controls=[],p=this.game.players[pilot],k=this.down;
    const axis=(hi,lo)=>Number(k.has(hi))-Number(k.has(lo));
    // Physical WASD also covers ZQSD on French keyboards.
    const x=Number(k.has('KeyD'))-Number(k.has('KeyA')),y=Number(k.has('KeyW')||k.has('KeyZ'))-Number(k.has('KeyS'));
    let a=axis('ArrowRight','ArrowLeft'),b=axis('ArrowUp','ArrowDown'),held=0;
    for(const code of k){held|=keys[code]||0;}
    if(this.point&&!a&&!b&&this.arena.toField&&!p[33]){
      const [wx,wy]=this.arena.toField(...this.point),dx=wx-p[1],dy=wy-p[2],d=Math.hypot(dx,dy);
      if(d>.15){a=dx/d;b=dy/d;}
    }
    if(this.buttons&1)held|=16;
    controls[pilot]={x,y,a,b,held,focus:k.has('KeyF')||this.buttons&4?255:0,receiver:axis('KeyY','KeyT')};
    const pads=Array.from(navigator.getGamepads?.()||[]).filter(Boolean).slice(0,4);
    pads.forEach((pad,i)=>{
      const seat=(pilot+i)%4,c=controls[seat]||{x:0,y:0,a:0,b:0,held:0,focus:0,receiver:0};
      const pressed=n=>pad.buttons[n]?.pressed,axis=n=>Math.abs(pad.axes[n]||0)>.14?pad.axes[n]:0;
      c.x=axis(0)||c.x;c.y=-axis(1)||c.y;c.a=axis(2)||c.a;c.b=-axis(3)||c.b;
      [1,8,4,2,64,128,0,16].forEach((bit,n)=>{if(pressed(n))c.held|=bit;});
      c.focus=Math.max(c.focus,Math.round((pad.buttons[6]?.value||0)*255));
      c.receiver=Number(pressed(15)||pressed(12))-Number(pressed(14)||pressed(13))||c.receiver;
      if(pressed(11))c.held|=32;
      if(this.game.players[seat][33]){
        const direction=Math.abs(axis(3))>.55?Math.sign(axis(3)):0;
        if(direction&&direction!==this.detailLocks[seat])this.onDetails(seat,direction);
        this.detailLocks[seat]=direction;
      }else this.detailLocks[seat]=0;
      controls[seat]=c;
    });
    return controls;
  }
  dispose(){this.listeners.abort();}
}
