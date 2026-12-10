import { readFile, writeFile } from 'node:fs/promises';

if (!process.argv[2]) throw new Error('Supply the approved Challenger design JSON');
const design = JSON.parse((await readFile(process.argv[2], 'utf8')).replace(/^\uFEFF/, ''));
const lines = ['// Generated from the approved Challenger design by tools/art/export-weapon-design.mjs.'];
const literal = value => {
    if (!Number.isFinite(value)) throw new Error('Non-finite weapon parameter');
    return value.toFixed(7) + 'f';
};
const point = ([x, y]) => '{' + literal(x) + ', ' + literal(-y) + '}';
for (const [id, style] of [['rifle', 0], ['grenade', 1], ['sniper', 2], ['pistol', 6]]) {
    const item = design.capacities.find(capacity => capacity.id === id);
    if (!item || item.keys.length < 2) throw new Error('Incomplete weapon ' + id);
    const name = id[0].toUpperCase() + id.slice(1);
    lines.push('constexpr FWeaponKey ' + name + 'Keys[] = {');
    for (const [time, side, forward, angle] of item.keys) {
        lines.push('    {' + [time, side, -forward, angle].map(literal).join(', ') + '},');
    }
    lines.push('};');
    lines.push('constexpr FWeaponDefinition ' + name + ' {' + [item.interval, item.speed ?? 10, item.lock].map(literal).join(', ')
        + ', ' + point(item.grip) + ', ' + point(item.muzzle) + ', ' + name + 'Keys, ' + item.keys.length + ', ' + style + '};');
}
await writeFile(new URL('../../unreal/Source/Skirmball/Private/Match/WeaponData.inl', import.meta.url), lines.join('\n') + '\n');
