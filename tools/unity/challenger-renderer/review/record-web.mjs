import {createServer} from 'node:http';
import {spawn} from 'node:child_process';
import {readFile, writeFile, mkdir, mkdtemp, rm} from 'node:fs/promises';
import {fileURLToPath} from 'node:url';
import path from 'node:path';

const [studyArgument, outputArgument] = process.argv.slice(2);
if (!studyArgument || !outputArgument) throw Error('Usage: node record-web.mjs STUDY_DIRECTORY OUTPUT_DIRECTORY');
const study = path.resolve(studyArgument), output = path.resolve(outputArgument);
await mkdir(path.join(output, 'web'), {recursive:true});
const index = await readFile(path.join(study, 'index.html'), 'utf8');
const scripts = [...index.matchAll(/<script defer src="([^"]+)"/g)].map(match=>match[1]).filter(name=>name !== 'app.js');
const ordnance = process.argv.includes('--ordnance');
const everyTick = process.argv.includes('--every-tick');
const recorder = await readFile(fileURLToPath(new URL(ordnance ? './web-ordnance.js' : './web-poses.js', import.meta.url)));
const profile = await mkdtemp(path.join(output, 'browser-'));
const allowed = new Set(scripts);
let finish, reject;
const done = new Promise((ok,no)=>{finish=ok;reject=no;});
const server=createServer(async(req,res)=>{
    try {
        const name = decodeURIComponent(new URL(req.url,'http://localhost').pathname.slice(1));
        if(req.method === 'GET' && (!name || name==='recorder.js' || allowed.has(name))) {
            let data = !name ?  '<!doctype html><meta charset="utf-8">'+(everyTick ? '<script>window.reviewEveryTick=true;</script>' : '')+(ordnance ? '<script>window.capturedPaths=new WeakMap();window.Path2D=class extends Path2D{constructor(d){super(d);capturedPaths.set(this,d);}}</script>' : '')+[...scripts,'recorder.js'].map(x=>'<script defer src="'+x+'"></script>').join('') :
                name==='recorder.js'?recorder:await readFile(path.join(study,name));
            if (ordnance && name === 'render.js') {
                const end = 'globalThis.TrialRender={Renderer,load}';
                if (!data.toString().includes(end)) throw Error('Could not expose the reference effects');
                data = data.toString().replace(end,'globalThis.ReviewInk={drawPlayerBolt,drawBoltContact,makeMuzzleLight,makePressureFront};'+end);
            }
            res.writeHead(200,{'Content-Type':name?'text/javascript':'text/html'});res.end(data);return;
        }
        if(req.method !== 'POST' || !/^(?:web\/[a-z0-9-]+\.png|[a-z0-9-]+\.(?:states|gait)|(?:cases|pose-input-v2|ordnance|field-recipe|ordnance-recipe)\.json|done|error)$/.test(name)){res.writeHead(404);res.end();return;}
        const chunks=[]; for await(const part of req)chunks.push(part);
        const data=Buffer.concat(chunks);
        if(name==='error')reject(Error(data.toString('utf8')));
        else if(name==='done')finish();
        else await writeFile(path.join(output,name),data);
        res.writeHead(204);res.end();
    }catch(error){res.writeHead(500);res.end();reject(error);}
});
await new Promise(ok=>server.listen(0,'127.0.0.1',ok));
const executable=process.env.CHROME_HEADLESS_SHELL||path.join(process.env.LOCALAPPDATA,'Programs','ChromeForTesting','chrome-headless-shell-win64','chrome-headless-shell.exe');
const child=spawn(executable,['--user-data-dir='+profile,'--disable-background-networking','--window-size=800,600','http://127.0.0.1:'+server.address().port+'/'],{stdio:'ignore',windowsHide:true});
child.on('error',reject);child.once('exit',code=>reject(Error('Browser exited '+code)));
const timeout=setTimeout(()=>reject(Error('Timed out waiting for the web rehearsal')),everyTick ? 900000 : 120000);
try {await done;console.log('Reference poses recorded in '+output);}
finally{clearTimeout(timeout);child.kill();server.closeAllConnections();server.close();await new Promise(ok=>setTimeout(ok,250));await rm(profile,{recursive:true,force:true,maxRetries:5,retryDelay:120});}
