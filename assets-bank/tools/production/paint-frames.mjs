// Trusted offline rasterizer for a finite set of Canvas 2D operations.
import {spawn} from 'node:child_process';
import {readFile,writeFile,mkdtemp,rm} from 'node:fs/promises';
import {createServer} from 'node:http';
import path from 'node:path';import os from 'node:os';
const [work]=process.argv.slice(2);
const scene=JSON.parse(await readFile(path.join(work,'scene.json'),'utf8'));
const server=createServer(async(req,res)=>{
 const match=/^\/image\/(\d+)$/.exec(req.url);
 if(match&&Number(match[1])<scene.textures){
  try{const img=await readFile(path.join(work,'i'+match[1]+'.png'));res.writeHead(200,{'Content-Type':'image/png'});res.end(img);}catch{res.writeHead(404);res.end();}
 }else if(req.url==='/'){res.writeHead(200,{'Content-Type':'text/html','Content-Security-Policy':"default-src 'none'; img-src 'self'"});res.end('<!doctype html><meta charset=utf-8>');}
 else{res.writeHead(404);res.end();}
});
await new Promise(r=>server.listen(0,'127.0.0.1',r));
const profile=await mkdtemp(path.join(work,'chrome-'));
const executable=process.env.CHROME_HEADLESS_SHELL||(process.platform==='win32'?path.join(process.env.LOCALAPPDATA,'Programs','ChromeForTesting','chrome-headless-shell-win64','chrome-headless-shell.exe'):'chrome-headless-shell');
const args=['--remote-debugging-address=127.0.0.1','--remote-debugging-port=0','--disable-background-networking','--enable-unsafe-swiftshader','--user-data-dir='+profile,'--window-size=1280,800'];
if(scene.backend==='swiftshader')args.push('--use-angle=swiftshader');
const child=spawn(executable,[...args,'about:blank'],{stdio:'ignore',windowsHide:true});
const pause=ms=>new Promise(r=>setTimeout(r,ms));
let socket,failed;child.on('error',e=>{failed=e});
try{
 let port;for(let i=0;i<200&&!port;i++){if(failed)throw failed;try{port=Number((await readFile(path.join(profile,'DevToolsActivePort'),'utf8')).split('\n')[0]);}catch{await pause(50);}}
 if(!port)throw Error('Chrome Headless Shell did not start');
 const tab=await (await fetch('http://127.0.0.1:'+port+'/json/new?about:blank',{method:'PUT'})).json();
 socket=new WebSocket(tab.webSocketDebuggerUrl);await new Promise((ok,no)=>{socket.onopen=ok;socket.onerror=no});
 let sequence=0;const waiting=new Map();socket.onmessage=e=>{const m=JSON.parse(e.data);if(m.id&&waiting.has(m.id)){const f=waiting.get(m.id);waiting.delete(m.id);f(m);}};
 async function send(method,params={}){
  const id=++sequence;const r=await new Promise((ok,no)=>{const timeout=setTimeout(()=>{waiting.delete(id);no(Error('Time out: '+method))},60000);waiting.set(id,v=>{clearTimeout(timeout);ok(v)});socket.send(JSON.stringify({id,method,params}));});if(r.error)throw Error(r.error.message);return r.result;
 }
 async function evaluate(expression){const r=await send('Runtime.evaluate',{expression,returnByValue:true,awaitPromise:true});if(r.exceptionDetails)throw Error(r.exceptionDetails.exception?.description||r.exceptionDetails.text);return r.result.value;}
 const origin='http://127.0.0.1:'+server.address().port;await send('Page.navigate',{url:origin+'/'});
 for(let i=0;i<100;i++){if(await evaluate('location.origin')===origin)break;await pause(30);}
 function init(count, layers){
  const methods=new Set('save restore translate rotate scale transform setTransform resetTransform beginPath moveTo lineTo closePath rect roundRect arc ellipse bezierCurveTo quadraticCurveTo setLineDash fillRect clearRect strokeRect'.split(' '));
  const props=new Set('fillStyle strokeStyle globalAlpha globalCompositeOperation lineWidth lineCap lineJoin lineDashOffset miterLimit imageSmoothingEnabled'.split(' '));
  const imgs=Array.from({length:count},(_,i)=>{const x=new Image();x.src='/image/'+i;return x});
  function paint(f,cpu){
   const c=document.createElement('canvas');c.width=f.size[0];c.height=f.size[1];
   const g=c.getContext('2d',{willReadFrequently:cpu});
   const gradients=[];
   for(const [op,...a] of f.ops){
    if(op==='set'){if(!props.has(a[0]))throw Error('Unknown paint property '+a[0]);g[a[0]]=a[1];}
    else if(op==='linearGradient')gradients.push(g.createLinearGradient(...a));
    else if(op==='radialGradient')gradients.push(g.createRadialGradient(...a));
    else if(op==='gradientStop')gradients[a[0]].addColorStop(a[1],a[2]);
    else if(op==='gradientStyle'){
     const [property,index]=a;
     if((property!=='fillStyle'&&property!=='strokeStyle')||!gradients[index])throw Error('Invalid gradient style');
     g[property]=gradients[index];
    }
    else if(op==='drawImage')g.drawImage(imgs[a[0]],...a.slice(1));
    else if(op==='clipSVG')g.clip(new Path2D(a[0]));
    else if(op==='fillSVG')g.fill(new Path2D(a[0]));
    else if(op==='strokeSVG')g.stroke(new Path2D(a[0]));
    else if(op==='clip'||op==='fill'||op==='stroke')g[op](...a);
    else if(methods.has(op))g[op](...a);
    else throw Error('Unknown paint operation '+op);
   }
   return c;
  }
  window.paintFrame=(f,cpu)=>paint(f,cpu).toDataURL('image/png').split(',')[1];
  return Promise.all(imgs.map(x=>x.decode())).then(()=>{
   for(const layer of layers){
    if(layer.ops){imgs[layer.index]=paint(layer,false);continue;}
    const c=document.createElement('canvas');c.width=layer.size[0];c.height=layer.size[1];
    const g=c.getContext('2d');const data=g.createImageData(c.width,c.height);
    const smooth=x=>{const t=Math.max(0,Math.min(1,x));return t*t*(3-2*t)};
    for(let y=0;y<c.height;y++)for(let x=0;x<c.width;x++){
     const dx=(2*x+1)/c.width-1,dy=(2*y+1)/c.height-1,r=Math.hypot(dx,dy);if(r>=1)continue;
     const a=1-smooth((Math.atan2(Math.abs(dy),Math.abs(dx))-layer.angle)/layer.penumbra);
     const radial=1-smooth((r-layer.core)/(1-layer.core)),spill=1-smooth(r/layer.spill);
     const i=4*(y*c.width+x);
     for(let k=0;k<3;k++)data.data[i+k]=Math.round(layer.rgb[k]+layer.radialRGB[k]*radial);
     data.data[i+3]=Math.round(255*(layer.intensity*a*radial+layer.bleed*spill*(1-a)));
    }
    g.putImageData(data,0,0);imgs[layer.index]=c;
   }
   return true;
  });
 }
 await evaluate('('+init.toString()+')('+scene.textures+','+JSON.stringify(scene.layers||[])+')');
 for(let p=0;p<scene.frames.length;p+=6){
  const batch=scene.frames.slice(p,p+6);
  const bytes=await evaluate(JSON.stringify(batch)+'.map(f=>paintFrame(f,'+(scene.backend==='cpu')+'))');
  for(let j=0;j<bytes.length;j++)await writeFile(path.join(work,String(p+j)+'.png'),Buffer.from(bytes[j],'base64'));
 }
}finally{socket?.close();const exit=child.exitCode!==null||child.signalCode!==null?Promise.resolve():new Promise(r=>child.once('exit',r));child.kill();await Promise.race([exit,pause(1500)]);server.closeAllConnections();server.close();await rm(profile,{recursive:true,force:true,maxRetries:3,retryDelay:100});}
