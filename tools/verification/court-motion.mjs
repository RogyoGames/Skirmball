import {readFile} from 'node:fs/promises';
import {reviewDisplayedFadingRounds, reviewDisplayedFleetRounds} from './review-projectile-motion.mjs';

// A sample contains each robot and nontransparent projectile whose centre is inside the pitch camera.
export async function inspectCourtMotion(binaryPath, viewportPath, projectileAuthority, flightHorizon) {
    const [data, viewport] = await Promise.all([readFile(binaryPath), readFile(viewportPath, 'utf8')]);
    const version = data.length >= 12 ? data.readUInt32LE(0) : 0;
    const hasHiddenShots = version === 0x334d4353;
    const hasOpacity = version === 0x324d4353 || hasHiddenShots;
    if (hasHiddenShots && data.length < 16) throw new Error('Truncated court motion header');
    const headerSize = hasHiddenShots ? 16 : 12;
    const hiddenCount = hasHiddenShots ? data.readUInt32LE(12) : 0;
    if (!hasOpacity && version !== 0x314d4353) throw new Error('Unsupported court motion trace');
    const rangeCount = data.readUInt32LE(4), pointCount = data.readUInt32LE(8);
    const firstPoint = headerSize + rangeCount * 12;
    const endOfPoints = firstPoint + pointCount*12;
    if (data.length < endOfPoints) throw new Error('Truncated court motion trace');
    const [header, ...lines] = viewport.trim().split(/\r?\n/);
    const fields = header.replace(/^\uFEFF/, '').split(',');
    const columns = ['view_tick','latest_tick','game_frame_ms','court_ready'].map(k => fields.indexOf(k));
    if (columns.includes(-1)) throw new Error('Missing clock or readiness in the court trace');
    const motionIndex = fields.indexOf('motion_tick');
    if (projectileAuthority && motionIndex < 0) throw new Error('Missing motion clock for displayed projectile comparison');
    const frames = lines.map(line => {
        const cells = line.split(',');
        const [tick, latest, ms, ready] = columns.map(i => Number(cells[i]));
        return {tick, latest, ms, ready, motion:Number(cells[motionIndex]), offset:0, robots:0, shots:0};
    });
    let cursor = firstPoint, opacityCursor = endOfPoints;
    const ids = [new Set(), new Set()];
    const maximumVisible = [0,0];
    for (let i=0; i<rangeCount; ++i) {
        const base = headerSize+12*i, frame = data.readUInt32LE(base);
        // Saving runs in the HUD sample that terminates the trace, before that last frame's draw.
        if (frame !== i || !frames[frame]) throw new Error('Camera frames and position samples are not aligned');
        const row = frames[frame];
        row.offset=cursor;
        row.robots=data.readUInt32LE(base+4);
        row.shots=data.readUInt32LE(base+8);
        if (hasOpacity) {
            row.opacityOffset = opacityCursor;
            opacityCursor += row.shots;
        }
        for (const [kind,count] of [row.robots,row.shots].entries()) {
            maximumVisible[kind] = Math.max(maximumVisible[kind],count);
            for (let n=0; n<count; ++n,cursor+=12) ids[kind].add(data.readUInt32LE(cursor));
        }
    }
    if (cursor !== endOfPoints || opacityCursor + hiddenCount*8 !== data.length || rangeCount < frames.length-1) {
        throw new Error('Missing court samples inside the foreground match');
    }
    let lastHiddenFrame = -1;
    for (let i=0, at=opacityCursor; i<hiddenCount; ++i, at+=8) {
        const frame = data.readUInt32LE(at), id = data.readUInt32LE(at+4);
        if (frame < lastHiddenFrame || frame >= rangeCount) throw new Error('Invalid hidden projectile frame');
        const row = frames[frame];
        (row.hiddenShots ??= []).push(id);
        lastHiddenFrame = frame;
    }
    const result = ['robot','projectile'].map((_,k) => ({uniqueIds:ids[k].size, maximumVisible:maximumVisible[k], count:0, longest:null}));
    for (let first=1; first+1<rangeCount; ) {
        let last=first;
        while (last+1<rangeCount && frames[last+1].ready && frames[last+1].tick === frames[first].tick) ++last;
        if (last===first || !frames[first].ready || frames[first].tick<0 || last+1>=rangeCount) { first=last+1; continue; }
        const duration = frames.slice(first+1,last+1).reduce((total, frame) => total+frame.ms,0);
        const cache = new Map();
        function positions(frame,kind) {
            const key = frame*2+kind;
            if (cache.has(key)) return cache.get(key);
            const row = frames[frame], points = new Map();
            let at = row.offset + (kind ? row.robots*12 : 0);
            for (let n=0; n<(kind ? row.shots : row.robots); ++n,at+=12) {
                points.set(data.readUInt32LE(at), [data.readFloatLE(at+4), data.readFloatLE(at+8)]);
            }
            cache.set(key,points);
            return points;
        }
        for (let kind=0; kind<2; ++kind) {
            for (const [id, origin] of positions(first,kind)) {
                const moved = (at,direction) => {
                    let elapsed=0;
                    while (true) {
                        const next=at+direction;
                        if (next<0 || next>=rangeCount || !frames[next].ready) return false;
                        elapsed += frames[direction>0 ? next : at].ms;
                        if (elapsed>75) return false;
                        const point=positions(next,kind).get(id);
                        if (!point) return false;
                        if (Math.hypot(point[0]-origin[0],point[1]-origin[1])>=.02) return true;
                        at=next;
                    }
                };
                if (!moved(first,-1) || !moved(last,1)) continue;
                let still=true;
                for (let i=first+1; i<=last; ++i) {
                    const point=positions(i,kind).get(id);
                    if (!point || point[0]!==origin[0] || point[1]!==origin[1]) { still=false; break; }
                }
                if (!still) continue;
                const subject=result[kind];
                ++subject.count;
                if (!subject.longest || duration>subject.longest.ms) {
                    subject.longest={ms:Number(duration.toFixed(3)),id,tick:frames[first].tick,latestAtHold:frames[last].latest,frames:last-first};
                }
            }
        }
        first=last+1;
    }
    const sampled = frames.slice(0,rangeCount);
    const report = {sampledFrames:rangeCount, robot:result[0], projectile:result[1], ...stationaryIntervals(data, sampled)};
    if (projectileAuthority) {
        report.displayedFleetRounds = reviewDisplayedFleetRounds(projectileAuthority, sampled, data, flightHorizon);
        report.displayedFadingRounds = reviewDisplayedFadingRounds(projectileAuthority, sampled, data, flightHorizon);
    }
    return report;
}

// A stationary interval while the world clock advances can be a real stop or a presentation error.
// Keep only stable identities with motion on both sides; a separate clean match provides the control.
function stationaryIntervals(data, frames) {
    const times = [];
    let elapsed = 0;
    for (const row of frames) { elapsed += row.ms; times.push(elapsed); }
    function hasMoved(id,kind,x,y,start,direction) {
        for (let i=start+direction; i>=0 && i<frames.length && Math.abs(times[i]-times[start])<=75; i+=direction) {
            const row=frames[i];
            if (!row.ready) return false;
            let at=row.offset+(kind ? row.robots*12 : 0);
            let visible=false;
            for (let n=0; n<(kind ? row.shots : row.robots); ++n,at+=12) {
                if (data.readUInt32LE(at)!==id) continue;
                if (Math.hypot(data.readFloatLE(at+4)-x,data.readFloatLE(at+8)-y)>=.02) return true;
                visible=true;
                break;
            }
            if (!visible) return false;
        }
        return false;
    }
    const advancing = [], starved = [];
    for (let kind=0;kind<2;++kind) {
        const tracks=new Map();
        const clocks = Array.from({length:2}, () => ({over16_67:0,over50:0,longest:null,runs:[]}));
        for (let i=0;i<frames.length;++i) {
            const row=frames[i];
            if (!row.ready) { tracks.clear(); continue; }
            let at=row.offset+(kind ? row.robots*12 : 0);
            for (let n=0;n<(kind ? row.shots : row.robots);++n,at+=12) {
                const id=data.readUInt32LE(at), x=data.readFloatLE(at+4), y=data.readFloatLE(at+8);
                const track=tracks.get(id);
                if (!track || track.last!==i-1) { tracks.set(id,{x,y,first:i,last:i}); continue; }
                if (track.x!==x || track.y!==y) {
                    const ms=times[track.last]-times[track.first];
                    if (ms>1000/60 && hasMoved(id,kind,track.x,track.y,track.first,-1) && hasMoved(id,kind,track.x,track.y,track.last,1)) {
                        const report = clocks[Number(frames[track.last].tick > frames[track.first].tick)];
                        ++report.over16_67;
                        if (ms>50) ++report.over50;
                        const run={id,ms:+ms.toFixed(3),atSeconds:+(times[track.first]/1000).toFixed(3),
                            fromTick:frames[track.first].tick,toTick:frames[track.last].tick,x:track.x,y:track.y};
                        report.runs.push(run);
                        if (!report.longest || ms>report.longest.ms) report.longest=run;
                    }
                    track.x=x; track.y=y; track.first=i;
                }
                track.last=i;
            }
        }
        starved.push(clocks[0]);
        advancing.push(clocks[1]);
    }
    return {advancingClock:{robot:advancing[0],projectile:advancing[1]},
        starvedClock:{robot:starved[0],projectile:starved[1]}};
}

export function compareRobotAuthority(runs, log) {
    const ticks = new Map();
    for (const match of log.matchAll(/Skirmball authority robots (\d+)([^\r\n]*)/g)) {
        const points=new Map();
        for (const entry of match[2].matchAll(/ (\d+):(-?\d+):(-?\d+)/g)) {
            points.set(Number(entry[1]),[Number(entry[2]),Number(entry[3])]);
        }
        ticks.set(Number(match[1]),points);
    }
    if (!ticks.size) throw new Error('Missing native referee robot positions');
    let stationary=0, insufficient=0;
    const differences=[];
    for (const run of runs) {
        const first=Math.ceil(run.fromTick), last=Math.floor(run.toTick);
        if (last<=first) { ++insufficient; continue; }
        let maxErrorCm=0, valid=true;
        for (let tick=first;tick<=last;++tick) {
            const point=ticks.get(tick)?.get(run.id);
            if (!point) { valid=false; break; }
            maxErrorCm=Math.max(maxErrorCm,Math.hypot(point[0]-run.x*100,point[1]-run.y*100));
        }
        if (!valid) { ++insufficient; continue; }
        if (maxErrorCm<=2) ++stationary;
        else differences.push({...run,maxErrorCm:+maxErrorCm.toFixed(3)});
    }
    return {runs:runs.length,stationaryWithin2Cm:stationary,insufficient,diverged:differences.length,
        largest:differences.sort((a,b)=>b.maxErrorCm-a.maxErrorCm).slice(0,8)};
}
