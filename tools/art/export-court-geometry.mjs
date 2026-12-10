import { readFile, writeFile } from 'node:fs/promises';

const root = new URL('../../', import.meta.url);
const court = JSON.parse(await readFile(new URL('unreal/Content/StadiumMedia/Court.json', root), 'utf8'));
const literal = value => {
    if (!Number.isFinite(value)) throw new Error('Invalid court coordinate');
    const fixed = value.toFixed(7);
    const single = Math.fround(value);
    return (Math.fround(Number(fixed)) === single ? fixed : single.toExponential(9)) + 'f';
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
tables.push('};', `constexpr std::array<FBarrier, ${court.walls.length}> Barriers {{`);
const distance = (a,b) => Math.hypot(a.x-b.x,a.y-b.y);
const mix = (a,b,t) => ({x:a.x+(b.x-a.x)*t,y:a.y+(b.y-a.y)*t});
for (const wall of court.walls) {
    const [a, elbow, b] = wall.points;
    const trim = Math.min(1.11, Math.min(distance(a,elbow),distance(b,elbow))*.35);
    const u = mix(elbow,a,trim/distance(a,elbow)), v = mix(elbow,b,trim/distance(b,elbow));
    const curve = [a];
    for (let i=0; i<=12; ++i) {
        const t = i/12;
        curve.push(mix(mix(u,elbow,t),mix(elbow,v,t),t));
    }
    curve.push(b);
    const stations = [0];
    for (let i=1; i<curve.length; ++i) stations.push(stations[i-1]+distance(curve[i-1],curve[i]));
    const low = {x:Math.min(a.x,elbow.x,b.x)-wall.radius,y:Math.min(a.y,elbow.y,b.y)-wall.radius};
    const high = {x:Math.max(a.x,elbow.x,b.x)+wall.radius,y:Math.max(a.y,elbow.y,b.y)+wall.radius};
    tables.push('    {{'+curve.map(point).join(', ')+'}, {'+stations.map(literal).join(', ')+'}, '+literal(wall.radius)+', '+point(low)+', '+point(high)+'},');
}
tables.push('}};','constexpr FPoint Stations[] = {' + court.stations.map(point).join(', ') + '};');
tables.push('constexpr FPoint InnerRail[] = {' + court.innerWall.map(point).join(', ') + '};');
// Every point of this midfield square lies strictly inside the rail and clear of both camps.
const nearestRail = Math.min(...court.innerWall.map((a, i) => {
    const b = court.innerWall[(i + 1) % court.innerWall.length];
    const x = b.x - a.x, y = b.y - a.y;
    const t = Math.max(0, Math.min(1, -(a.x * x + a.y * y) / (x * x + y * y || 1)));
    return Math.hypot(a.x + t * x, a.y + t * y);
}));
const nearestCamp = Math.min(...court.camps.flatMap(c => c.points.map(p => Math.abs(p.x))));
tables.push('constexpr float ClearSquare = ' + literal(Math.min(nearestRail / Math.SQRT2, nearestCamp) - .001) + ';');
tables.push('constexpr float PitchWidth = ' + literal(court.width) + ';');
tables.push('constexpr float PitchHeight = ' + literal(court.height) + ';');
tables.push('constexpr float NetHalfWidth = ' + literal(court.halfMouth) + ';');
tables.push('constexpr float GoalLineX = ' + literal(court.goal) + ';');
tables.push('constexpr float CentreRadius = ' + literal(court.centreRadius ?? 7.5) + ';');
tables.push('constexpr float GoalAreaRadius = ' + literal(court.goalAreaRadius ?? court.halfMouth + 15 / 9) + ';');
tables.push('constexpr float GoalAreaX = ' + literal(court.goalAreaX ?? court.goal - .1) + ';');
tables.push('constexpr float CollectionTimes[] = {' + court.collectionTimes.map(literal).join(', ') + '};');
for (const [team, camp] of court.camps.entries()) {
    tables.push('constexpr FPoint Camp' + team + '[] = {' + camp.points.map(point).join(', ') + '};');
}
tables.push('constexpr float FirstCampX = ' + literal(Math.min(...court.camps.flatMap(c => c.points.map(p => Math.abs(p.x))))) + ';');
tables.push('constexpr FPoint Gates[] = {' + court.doors.map(point).join(', ') + '};');
tables.push('constexpr float TunnelDepths[] = {' + court.doors.map(d => literal(d.depth ?? 8)).join(', ') + '};');
// The reference computes the angle and both trigonometric components in single precision.
const gateDirections = court.doors.map(door => {
    const radians = Math.fround(Math.fround(Math.fround(door.angle) * Math.fround(Math.PI)) / 180);
    const component = value => Math.fround(value).toExponential(9) + 'f';
    return '{' + component(Math.sin(radians)) + ', ' + component(-Math.cos(radians)) + '}';
});
tables.push('constexpr FPoint GateDirections[] = {' + gateDirections.join(', ') + '};');
await writeFile(new URL('unreal/Source/Skirmball/Private/Match/CourtData.inl', root), tables.join('\n')+'\n');

const lockerPlans = ['// Generated from Court.json by tools/art/export-court-geometry.mjs.', 'constexpr FLockerPlan LockerPlans[] = {'];
for (const count of [2, 4]) {
    for (const team of [0, 1]) {
        const plan = court.rooms.find(room => room.count === count && room.team === team);
        if (!plan || plan.outline.length !== 14 || plan.stations.length !== count * 2) {
            throw new Error('Invalid locker plan for team ' + team + ' and size ' + count);
        }
        lockerPlans.push('    {' + [plan.width, plan.height, plan.centre].map(literal).join(', ')
            + ', {' + plan.outline.map(point).join(', ') + '}, {' + plan.stations.map(point).join(', ') + '}, ' + plan.stations.length + '},');
    }
}
lockerPlans.push('};');
await writeFile(new URL('unreal/Source/Skirmball/Private/Match/LockerPlans.inl', root), lockerPlans.join('\n')+'\n');
