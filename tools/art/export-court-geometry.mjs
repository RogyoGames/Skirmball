import { readFile, writeFile } from 'node:fs/promises';

const root = new URL('../../', import.meta.url);
const court = JSON.parse(await readFile(new URL('unreal/Content/StadiumMedia/Court.json', root), 'utf8'));
const literal = value => {
    if (!Number.isFinite(value)) throw new Error('Invalid court coordinate');
    return value.toFixed(7) + 'f';
};
const point = p => '{' + literal(p.x) + ', ' + literal(p.y) + '}';
const tables = ['// Generated from the Stadium export by tools/art/export-court-geometry.mjs.'];
const end = Math.max(...court.border.map(p => p.x));
tables.push('constexpr float CourtEnd = ' + literal(end) + ';');
const heights = [];
for (let i = 0; i <= Math.ceil(end * 32); i++) {
    const x = Math.min(end - .0005, -end + i / 16 + .0002);
    let height = 0;
    for (let j = 0; j < court.border.length; j++) {
        const a = court.border[j], b = court.border[(j + 1) % court.border.length];
        if ((a.x <= x && x < b.x) || (b.x <= x && x < a.x)) {
            height = Math.max(height, a.y + (b.y - a.y) * (x - a.x) / (b.x - a.x));
        }
    }
    heights.push(literal(height));
}
tables.push('constexpr float EdgeHeights[] = {');
for (let i = 0; i < heights.length; i += 8) tables.push('    ' + heights.slice(i, i + 8).join(', ') + ',');
tables.push('};','constexpr FBarrier Barriers[] = {');
for (const wall of court.walls) {
    for (let i = 1; i < wall.points.length; i++) {
        tables.push('    {' + point(wall.points[i-1]) + ', ' + point(wall.points[i]) + ', ' + literal(wall.radius) + '},');
    }
}
tables.push('};','constexpr FPoint Stations[] = {' + court.stations.map(point).join(', ') + '};');
tables.push('constexpr FPoint Hatches[] = {' + court.hatches.map(point).join(', ') + '};');
tables.push('constexpr FPoint Gates[] = {' + court.doors.map(point).join(', ') + '};');
tables.push('constexpr FPoint GateDirections[] = {' + court.doors.map(d => point({x: Math.sin(d.angle * Math.PI / 180), y: -Math.cos(d.angle * Math.PI / 180)})).join(', ') + '};');
await writeFile(new URL('unreal/Source/Skirmball/Private/Match/CourtData.inl', root), tables.join('\n')+'\n');
