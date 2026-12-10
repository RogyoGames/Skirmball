import {copyFile, readFile, writeFile} from 'node:fs/promises';
import {resolve} from 'node:path';

if (!process.argv[2]) throw new Error('Supply the approved Unity project directory');
const source = resolve(process.argv[2], 'unity/Assets/Resources/Skirmball');
const art = new URL('../../unreal/Content/StadiumMedia/', import.meta.url);
const destination = new URL('../../unreal/Source/Skirmball/Private/Presentation/ShotPalettes.inl', import.meta.url);
const sourceImage = resolve(source, 'ShotPalettes.png');
const png = await readFile(sourceImage);
const width = png.readUInt32BE(16), height = png.readUInt32BE(20);
const palette = JSON.parse((await readFile(resolve(source, 'ShotPalettes.json'), 'utf8')).replace(/^\uFEFF/, ''));
const frames = new Map(palette.frames.map(frame => [frame.id, frame]));
const timelines = new Map(palette.animations.map(animation => [animation.id, animation]));
const styles = ['rifle','grenade','sniper','hostile-red','hostile-violet','drone','pistol','reflection','turret'];
const ids = [...['blue','red'].flatMap(team => styles.map(style => team+'-'+style)), 'neutral-hostile-red', 'neutral-hostile-violet'];
const ranges = [], exposures = [];
for (const name of ids) {
    const animation = timelines.get(name);
    if (animation && animation.mode !== 'once') throw new Error('Unsupported ordnance timeline '+name);
    const steps = animation?.steps ?? [{frame:name,duration:1}];
    ranges.push('    {'+exposures.length+', '+steps.length+'},');
    let elapsed = 0;
    for (const step of steps) {
        const f = frames.get(step.frame);
        if (!f) throw new Error('Missing palette frame '+step.frame);
        const [x,y,w,h] = f.rect, density = palette.pixelsPerUnit;
        if (x<0 || y<0 || x+w>width || y+h>height || density<=0 || step.duration<=0) throw new Error('Invalid palette frame '+step.frame);
        elapsed += step.duration;
        const values = [x/width, y/height, w/width, h/height, w/density, h/density,
            (f.offset[0]+w*.5-f.width*f.pivot[0])/density, (f.offset[1]+h*.5-f.height*f.pivot[1])/density, elapsed];
        exposures.push('    {'+values.map(v=>v.toFixed(8)+'f').join(', ')+'},');
    }
}
await copyFile(sourceImage, new URL('ShotPalettes.png',art));
await writeFile(destination, ['// Generated from the approved ShotPalettes by tools/art/export-shot-palettes.mjs.',
    'constexpr FShotCell Cells[] = {',...exposures,'};','constexpr FShotClip Clips[] = {',...ranges,'};',''].join('\n'));
console.log('Packed '+exposures.length+' exposures across '+ids.length+' team and neutral projectile clips.');
