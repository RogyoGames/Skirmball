import {go} from './court.js';
class StudyControls {
  constructor(canvas,view){
    this.canvas=canvas;this.view=view;this.keys=new Set();this.touch={};this.buttons={};this.pointer=null;this.mouse={};this.padName='';
    this.root=canvas.getRootNode();this.active=false;this.abort=new AbortController();
    const listen=(node,type,handler)=>node.addEventListener(type,handler,{signal:this.abort.signal});
    const keys=['KeyW','KeyA','KeyS','KeyD','KeyZ','KeyQ','ArrowUp','ArrowDown','ArrowLeft','ArrowRight','ShiftRight','ShiftLeft','Space','KeyX','KeyT','KeyF','KeyG','KeyE','KeyR','KeyI','KeyJ','KeyK','KeyL','KeyC','KeyV','BracketLeft','BracketRight','KeyB','KeyN','Enter'];
    listen(document,'keydown',e=>{if(!this.active||!keys.includes(e.code)||e.ctrlKey||e.altKey||e.metaKey||e.target.matches('select,input,textarea'))return;
      e.preventDefault();this.keys.add(e.code);});
    listen(document,'keyup',e=>this.keys.delete(e.code));
    listen(window,'blur',()=>this.clear());listen(document,'visibilitychange',()=>{if(document.hidden)this.clear();});
    canvas.addEventListener('contextmenu',e=>e.preventDefault());
    canvas.addEventListener('pointermove',e=>{if(e.pointerType==='mouse')this.pointer=[e.clientX,e.clientY];});
    canvas.addEventListener('pointerdown',e=>{if(!this.active||e.pointerType!=='mouse')return;e.preventDefault();canvas.focus();canvas.setPointerCapture(e.pointerId);this.pointer=[e.clientX,e.clientY];this.mouse[e.button]=true;});
    listen(window,'pointerup',e=>{if(e.pointerType==='mouse')this.mouse[e.button]=false;});
    canvas.addEventListener('pointercancel',()=>{this.mouse={};});
    for(const button of this.root.querySelectorAll('[data-pad]')){
      const key=button.dataset.pad;button.addEventListener('pointerdown',e=>{e.preventDefault();button.setPointerCapture(e.pointerId);this.buttons[key]=true;button.classList.add('held');});
      const release=()=>{this.buttons[key]=false;button.classList.remove('held');};
      button.addEventListener('lostpointercapture',release);button.addEventListener('pointercancel',release);
    }
    this.stick('movePad','move');this.stick('aimPad','aim');
  }
  stick(id,key){
    const elt=this.root.getElementById(id);if(!elt)return;const knob=elt.querySelector('i');let finger=null;
    const update=e=>{const box=elt.getBoundingClientRect(),r=box.width*.41;
      let x=(e.clientX-box.left-box.width/2)/r,y=(e.clientY-box.top-box.height/2)/r;const d=Math.hypot(x,y);
      if(d>1){x/=d;y/=d;}this.touch[key]={x,y};knob.style.left=(50+x*31)+'%';knob.style.top=(50+y*31)+'%';};
    elt.addEventListener('pointerdown',e=>{if(finger!==null)return;e.preventDefault();finger=e.pointerId;elt.setPointerCapture(finger);update(e);});
    elt.addEventListener('pointermove',e=>{if(e.pointerId===finger)update(e);});
    elt.addEventListener('lostpointercapture',()=>{finger=null;this.touch[key]=null;knob.style.left=knob.style.top='50%';});
  }
  clear(){this.keys.clear();this.mouse={};this.touch={};this.buttons={};this.root.querySelectorAll('.held').forEach(e=>e.classList.remove('held'));}
  sample(p){
    let pad;try{pad=Array.from(navigator.getGamepads?.()||[]).find(q=>q?.connected);}catch{}
    this.padName=pad?'Manette connectée':'';
    const k=(...names)=>names.some(key=>this.keys.has(key));
    const axis=(i)=>{
      const pair=i<2?0:2,ax=pad?.axes[pair]||0,ay=pad?.axes[pair+1]||0;
      return Math.hypot(ax,ay)<.14?0:(i%2?ay:ax);
    };
    const btn=(i)=>pad?.buttons[i]?.pressed||false;
    let x=Number(k('ArrowRight','KeyD'))-Number(k('ArrowLeft','KeyA','KeyQ')),y=Number(k('ArrowDown','KeyS'))-Number(k('ArrowUp','KeyW','KeyZ'));
    const l=Math.hypot(x,y);if(l){const n=k('ShiftLeft','ShiftRight')?.54:1;x=x/l*n;y=y/l*n;}else{x=this.touch.move?.x??axis(0);y=this.touch.move?.y??axis(1);}
    let rx=this.touch.aim?.x??axis(2),ry=this.touch.aim?.y??axis(3);
    const combat=this.mouse[0]||this.mouse[2],world=this.pointer?this.view.world(...this.pointer):null;
    if(combat&&world){const v=go(world.x-p.x,world.y-p.y);rx=v.x;ry=v.y;}
    const hx=Number(k('KeyL'))-Number(k('KeyJ')),hy=Number(k('KeyK'))-Number(k('KeyI'));if(hx||hy){rx=hx;ry=hy;}
    const assist=this.mouse[2]||k('KeyV')||this.touch.aim;
    const pressure=Math.max(pad?.buttons[6]?.value||0,assist?1:0,(hx||hy)?0.55:0);
    return {x,y,rx,ry,use:btn(0)||k('Enter')||!!this.buttons.use,pressure:Math.max(pressure,this.buttons.activate?1:0),
      kit:Number(btn(5)||k('BracketRight','KeyN')||!!this.buttons.kit)-Number(btn(4)||k('BracketLeft','KeyB')),
      fire:!!(btn(7)||this.buttons.fire||this.mouse[0]||k('KeyC')),pass:!!(btn(0)||k('KeyX')||this.buttons.pass),
      dash:!!(btn(1)||k('Space')||this.buttons.dash),shot:!!(btn(2)||k('KeyF')||this.buttons.shot),
      through:!!(btn(3)||k('KeyT')||this.buttons.through),
      clear:!!(btn(11)||k('KeyG')||this.buttons.clear),
      next:(btn(15)||btn(13)||k('KeyE')||this.buttons.next?1:0)-(btn(14)||btn(12)||k('KeyR')?1:0)};
  }
}

export {StudyControls};
