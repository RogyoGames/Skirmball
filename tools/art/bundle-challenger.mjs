import {readFile,writeFile,mkdir} from 'node:fs/promises';
const root=new URL('../../assets-bank/viewer/frontend/stadium/match/',import.meta.url);
const dest=new URL('../../unreal/Content/StadiumMedia/',import.meta.url);
const order=['ball-models','shell-finishes','pass-motion','handling','challenger/locomotion-poses','challenger/capacity-poses','challenger/equipment','challenger/motion','challenger/dash','challenger/suit-hardware','challenger/rig','challenger/capacity-art','challenger/soldier','uniforms','ball-art'];
const sources=await Promise.all(order.map(async name=>(await readFile(new URL(name+'.js',root),'utf8')).replace(/^import .*?;\s*$/gm,'').replace(/^export \{[^}]*\};?\s*$/gm,'')));
await mkdir(dest,{recursive:true});
await writeFile(new URL('Challenger.txt',dest),sources.join('\n')+'\n'+await readFile(new URL('sport-pose.js',import.meta.url),'utf8'));
