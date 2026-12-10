import {readFile, writeFile} from 'node:fs/promises';

const art = new URL('../../unreal/Content/StadiumMedia/', import.meta.url);
const destination = new URL('../../unreal/Source/Skirmball/Private/Presentation/FleetFrames.inl', import.meta.url);
const artilleryRecords = new URL('Artillery.json', art);
const graphite = JSON.parse(await readFile(new URL('Graphite.json', art), 'utf8'));
const artillery = JSON.parse(await readFile(artilleryRecords, 'utf8'));
const clips = [...graphite.clips, ...artillery.clips];
const number = value => {
    if (!Number.isFinite(value)) throw new Error('Invalid animation coordinate');
    return value.toFixed(7) + 'f';
};
const frames = [], ranges = [];
for (const clip of clips) {
    const png = await readFile(new URL('Fleet/' + clip.id + '.png', art));
    const w = png.readUInt32BE(16), h = png.readUInt32BE(20);
    const start = frames.length;
    for (const f of clip.frames) {
        if (f.x < 0 || f.y < 0 || f.x + f.w > w || f.y + f.h > h) throw new Error('Frame outside '+clip.id);
        const values = [f.x/w, (h-f.y-f.h)/h, f.w/w, f.h/h, f.w/clip.ppu, f.h/clip.ppu, f.dx, f.dy, f.yaw || 0];
        frames.push('    {'+values.map(number).join(', ')+'},');
    }
    ranges.push('    {TEXT("Fleet/'+clip.id+'.png"), '+[start, clip.frames.length, number(clip.duration), clip.loop].join(', ')+'},');
}
const roles = ['lourd','rapide','artillerie','diffuseur','epicentre','barricade','porteur','nettoyeur'];
const poses = ['move','attack','guard','empty','deploy'];
const lookup = roles.map(role => {
    const index = pose => clips.findIndex(c => c.id === role+'-'+pose);
    if (index('move') < 0) throw new Error('Missing movement for '+role);
    return '    {'+poses.map(pose => index(pose) >= 0 ? index(pose) : index('move')).join(', ')+'},';
});
await writeFile(destination, ['// Generated from Graphite.json and Artillery.json by tools/art/export-fleet-frames.mjs.',
    'enum class EFleetClip : uint8 { '+clips.map(c => c.id.split('-').map(word=>word[0].toUpperCase()+word.slice(1)).join('')).join(', ')+' };',
    'constexpr FFleetFrame Frames[] = {',...frames,'};','constexpr FFleetClip Clips[] = {',...ranges,'};',
    'constexpr uint8 RolePoses[][5] = {',...lookup,'};',''].join('\n'));
