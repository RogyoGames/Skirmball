import {readFile, writeFile} from 'node:fs/promises';
import {resolve} from 'node:path';
import {readRefereeView} from './remote-display.mjs';

// Offline only. Compare a frozen shell and bounded visual travel against the subsequently recorded referee.
// The estimator sees only the latest two movement increments and the players at that tick.
const distance = (a, b) => Math.hypot(a[0] - b[0], a[1] - b[1]);
const at = (p, step, amount) => [p[0] + step[0] * amount, p[1] + step[1] * amount];
function distanceToSegment(p, start, end) {
    const dx = end[0] - start[0], dy = end[1] - start[1];
    const f = Math.max(0, Math.min(1, ((p[0]-start[0])*dx + (p[1]-start[1])*dy) / (dx*dx + dy*dy)));
    return distance(p, [start[0] + dx*f, start[1] + dy*f]);
}
function estimate(reference, tick, origin, flight) {
    const a = reference.get(tick-2), b = reference.get(tick-1), c = reference.get(tick);
    if (![a,b,c].every(p => p && p.state[0] < 0 && p.state[1] === flight)) return null;
    // The packet contains centimetre-quantized ball samples, unlike the referee's higher-precision trace.
    const wire = p => p.ball.map(n => Math.round(n*100)/100);
    const start = wire(a), mid = wire(b), end = wire(c);
    const step = [(end[0]-start[0])/2, (end[1]-start[1])/2];
    const speed = Math.hypot(...step);
    if (speed < .025 || distance(at(start,step,1), mid) > .025 || distance(origin,end) > .025) return null;
    const durationTicks = Math.min(6, 2*.8/speed);
    const reach = at(origin, step, durationTicks/2);
    const clearOfPlayers = c.players.every(p => distanceToSegment(p, origin, reach) > 1.8);
    return {step,durationTicks,clearOfPlayers};
}
const rounded = value => Math.round(value*1000)/1000;
async function review(directory) {
    const reference = await readRefereeView(resolve(directory, 'server.log'));
    const [header,...lines] = (await readFile(resolve(directory,'display.csv'),'utf8')).trim().split(/\r?\n/);
    const columns = header.replace(/^\uFEFF/,'').split(',');
    const fields = ['court_ready','foreground','latest_tick','view_tick','ball_x','ball_y','carrier','flight','game_frame_ms'].map(k => columns.indexOf(k));
    if (fields.includes(-1) || !reference.size) throw new Error('Missing observer columns or referee samples in '+directory);
    const holds = [];
    let prior, hold;
    for (const line of lines) {
        const cells = line.split(',');
        const [ready,focus,tick,view,x,y,carrier,flight,ms] = fields.map(i=>Number(cells[i]));
        const current = {tick,view,pos:[x,y],flight,active:ready && focus && carrier < 0 && flight > 0 && Math.abs(view-tick) < .0001};
        if (current.active && prior?.active && current.tick === prior.tick && flight === prior.flight && distance(current.pos,prior.pos) < .00001) {
            if (!hold) {
                hold = {tick,flight,ms:0,lastTruthTick:tick,phaseChanged:false,measurements:[],estimate:estimate(reference,tick,current.pos,flight)};
                holds.push(hold);
            }
            hold.ms += ms;
            const elapsed = hold.ms*.06, lower = Math.floor(elapsed);
            const left = reference.get(tick+lower), right = reference.get(tick+lower+1);
            if (left && right && hold.estimate) {
                const f = elapsed-lower;
                const lastTick = tick+lower+(f > 0 ? 1 : 0);
                for (let t = hold.lastTruthTick+1; t <= lastTick; ++t) {
                    const future = reference.get(t);
                    if (!future || future.state[0] >= 0 || future.state[1] !== flight) hold.phaseChanged = true;
                }
                hold.lastTruthTick = lastTick;
                const sameFlight = !hold.phaseChanged;
                // Keep discontinuous contact/possession out of the positional error, count it separately.
                const {step,durationTicks} = hold.estimate;
                const t = Math.min(elapsed/durationTicks, 1);
                const candidate = at(current.pos,step,durationTicks*(t-t*t/2));
                const truth = at(left.ball,[right.ball[0]-left.ball[0],right.ball[1]-left.ball[1]],f);
                hold.measurements.push({ms,sameFlight,heldError:distance(current.pos,truth),
                    coastError:distance(candidate,truth),offset:distance(candidate,current.pos)});
            }
        } else { hold = undefined; }
        prior = current;
    }
    function measure(guardPlayers) {
        let eligible = 0, sameMs = 0, changedMs = 0, heldError = 0, coastError = 0, worseMs = 0, maxOffset = 0;
        for (const sample of holds) {
            if (!sample.estimate || (guardPlayers && !sample.estimate.clearOfPlayers)) continue;
            ++eligible;
            for (const row of sample.measurements) {
                maxOffset = Math.max(maxOffset,row.offset);
                if (!row.sameFlight) { changedMs += row.ms; continue; }
                sameMs += row.ms;
                heldError += row.heldError*row.ms;
                coastError += row.coastError*row.ms;
                if (row.coastError > row.heldError+.01) worseMs += row.ms;
            }
        }
        return {eligibleHolds:eligible,sameFlightMs:rounded(sameMs),changedPhaseMs:rounded(changedMs),
            meanHeldErrorMetres:sameMs ? rounded(heldError/sameMs) : null,
            meanCoastErrorMetres:sameMs ? rounded(coastError/sameMs) : null,
            worseByOverOneCmMs:rounded(worseMs),maximumOffsetMetres:rounded(maxOffset)};
    }
    const longest = [...holds].sort((a,b)=>b.ms-a.ms)[0];
    return {directory,holds:holds.length,over33ms:holds.filter(s=>s.ms>1000/30).length,
        totalHeldMs:rounded(holds.reduce((n,s)=>n+s.ms,0)),longest:longest && {tick:longest.tick,flight:longest.flight,ms:rounded(longest.ms)},
        stableCourse:measure(false),clearOfPlayers:measure(true)};
}
const [output,...directories] = process.argv.slice(2);
if (!output || !directories.length) throw new Error('Supply the output JSON and at least one match directory');
const results = [];
for (const directory of directories) results.push(await review(resolve(directory)));
await writeFile(output,JSON.stringify(results,null,2)+'\n');
for (const sample of results) console.log(JSON.stringify(sample));
