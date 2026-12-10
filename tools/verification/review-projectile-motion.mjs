export function readProjectileAuthority(serverLog, firstTick, lastTick) {
    const authority = new Map();
    for (const match of serverLog.matchAll(/Skirmball authority projectiles (\d+)([^\r\n]*)/g)) {
        const tick = Number(match[1]);
        if (tick < firstTick - 8 || tick > lastTick + 6) continue;
        const shots = new Map();
        for (const token of match[2].trim().split(/\s+/).filter(Boolean)) {
            const values = token.split(':').map(Number);
            if (values.length !== 8 || !values.every(Number.isFinite)) throw new Error('Invalid referee projectile at tick '+tick);
            const [id,x,y,style,team,heading,fade,born] = values;
            shots.set(id, {x,y,style,team,heading,fade,born});
        }
        authority.set(tick,shots);
    }
    return authority;
}

// Compare possible visual travel with the native referee after the observer's last received state.
export function compareProjectileTravel(authority, clientLog, firstTick, lastTick) {
    const delivered = [...new Set([...clientLog.matchAll(/Skirmball world delivery tick=(\d+)/g)].map(match=>Number(match[1])))]
        .filter(tick => authority.has(tick)).sort((a,b)=>a-b);
    if (delivered.length < 3) throw new Error('Missing matching referee and observer projectile states');
    const groups = new Map();
    const sameFlight = (a,b) => b && a.style === b.style && a.born === b.born && a.team === b.team
        && a.heading === b.heading && b.fade === 255;
    for (let i=1;i<delivered.length-1;i++) {
        const tick=delivered[i], prior=delivered[i-1], gap=tick-prior;
        if (tick < firstTick || tick > lastTick || gap > 8) continue;
        for (const [id,shot] of authority.get(tick)) {
            const before=authority.get(prior).get(id);
            if (shot.style === 1 || shot.fade !== 255 || !sameFlight(shot,before)) continue;
            const vx=(shot.x-before.x)/gap, vy=(shot.y-before.y)/gap;
            if (Math.hypot(vx,vy) < 1) continue;
            for (const horizon of [1,2,3,6]) {
                if (tick+horizon > delivered[i+1] || !authority.has(tick+horizon)) continue;
                const key=shot.style+'/'+horizon;
                if (!groups.has(key)) groups.set(key,{style:shot.style,ticks:horizon,samples:0,ended:0,changed:0,hold:[],travel:[]});
                const group=groups.get(key), later=authority.get(tick+horizon).get(id);
                ++group.samples;
                if (!later) { ++group.ended; continue; }
                if (!sameFlight(shot,later)) { ++group.changed; continue; }
                group.hold.push(Math.hypot(later.x-shot.x,later.y-shot.y));
                group.travel.push(Math.hypot(later.x-shot.x-vx*horizon,later.y-shot.y-vy*horizon));
            }
        }
    }
    return {deliveredTicks:delivered.length,groups:[...groups.values()].map(({hold,travel,...counts})=>({
        ...counts,continuous:hold.length,hold:errors(hold),travel:errors(travel),
    })).sort((a,b)=>a.style-b.style || a.ticks-b.ticks)};
}

// Compare visible centres with referee positions at the same bounded presentation time.
export function reviewDisplayedFleetRounds(authority, frames, points, horizonTicks) {
    return reviewDrawnRounds(authority, frames, points, horizonTicks, shot =>
        (shot.style === 3 || shot.style === 4) && shot.team === -1 && shot.fade === 255);
}

export function reviewDisplayedFadingRounds(authority, frames, points, horizonTicks) {
    return reviewDrawnRounds(authority, frames, points, horizonTicks, shot => shot.style !== 1 && shot.fade < 255);
}

function reviewDrawnRounds(authority, frames, points, horizonTicks, eligible) {
    if (!(horizonTicks > 0) || !Number.isFinite(horizonTicks)) throw new Error('Invalid projectile flight horizon');
    let stationary = 0, advanced = 0, expired = 0, changed = 0, missingTicks = 0, worseByTwoCm = 0;
    let advancedAcrossTransition = 0, emptyFrames = 0;
    let absentAtBothTicks = 0, absentOpacityCount = 0, absentOpacitySum = 0, absentOpacityMax = 0;
    const absentExamples = new Map();
    const hidden = {absent:0, transition:0, stillPresent:0, maxExpectedOpacity:0};
    const displayedErrors = [], heldErrors = [], ids = new Set();
    let opacityCount = 0, opacityError = 0, heldOpacityError = 0, maxOpacityError = 0;
    for (const row of frames) {
        if (!row.ready || row.latest !== row.tick || row.motion <= row.tick || !(row.shots || row.hiddenShots?.length)) continue;
        ++emptyFrames;
        const target = Math.min(row.tick + horizonTicks, row.motion);
        const start = authority.get(row.tick), lower = authority.get(Math.floor(target)), upper = authority.get(Math.ceil(target));
        if (!start || !lower || !upper) { ++missingTicks; continue; }
        for (const id of row.hiddenShots ?? []) {
            const initial = start.get(id);
            if (!initial || !eligible(initial)) continue;
            const a = lower.get(id), b = upper.get(id);
            if (!a && !b) ++hidden.absent;
            else if (!a || !b || a.born !== initial.born || b.born !== initial.born) ++hidden.transition;
            else {
                ++hidden.stillPresent;
                const alpha = a.fade+(b.fade-a.fade)*(target-Math.floor(target));
                hidden.maxExpectedOpacity = Math.max(hidden.maxExpectedOpacity, Math.round(alpha));
            }
        }
        let offset = row.offset + row.robots * 12;
        for (let i = 0; i < row.shots; ++i, offset += 12) {
            const id = points.readUInt32LE(offset), initial = start.get(id);
            if (!initial || !eligible(initial)) continue;
            const x = points.readFloatLE(offset + 4) * 100, y = points.readFloatLE(offset + 8) * 100;
            const moved = Math.hypot(x - initial.x, y - initial.y) > 1;
            const a = lower.get(id), b = upper.get(id);
            ids.add(id);
            if (!a || !b) {
                ++expired;
                if (!a && !b) {
                    ++absentAtBothTicks;
                    if (row.opacityOffset !== undefined) {
                        const opacity = points.readUInt8(row.opacityOffset+i);
                        ++absentOpacityCount;
                        absentOpacitySum += opacity;
                        absentOpacityMax = Math.max(opacity,absentOpacityMax);
                        if (!absentExamples.has(id) || opacity > absentExamples.get(id).opacity) {
                            absentExamples.set(id,{id,tick:row.tick,target,style:initial.style,born:initial.born,
                                start:[initial.x,initial.y],startOpacity:initial.fade,displayed:[+x.toFixed(2),+y.toFixed(2)],opacity});
                        }
                    }
                }
                if (moved) ++advancedAcrossTransition;
                continue;
            }
            if ([a,b].some(p => p.style !== initial.style || p.born !== initial.born || p.team !== initial.team ||
                    p.heading !== initial.heading || !eligible(p) || p.fade > initial.fade)) {
                ++changed;
                if (moved) ++advancedAcrossTransition;
                continue;
            }
            const fraction = target - Math.floor(target);
            const tx = a.x + (b.x - a.x) * fraction, ty = a.y + (b.y - a.y) * fraction;
            const held = Math.hypot(initial.x - tx, initial.y - ty), shown = Math.hypot(x - tx, y - ty);
            if (row.opacityOffset !== undefined) {
                const expected = a.fade + (b.fade-a.fade)*fraction;
                const error = Math.abs(points.readUInt8(row.opacityOffset+i)-expected);
                ++opacityCount;
                opacityError += error;
                heldOpacityError += Math.abs(initial.fade-expected);
                maxOpacityError = Math.max(maxOpacityError,error);
            }
            if (moved) ++advanced; else ++stationary;
            if (shown - held > 2) ++worseByTwoCm;
            heldErrors.push(held);
            displayedErrors.push(shown);
        }
    }
    return {horizonTicks,emptyFrames,missingTicks,distinctRounds:ids.size,advanced,stationary,expired,changed,advancedAcrossTransition,
        hidden,absentAtBothTicks,absentExamples:[...absentExamples.values()].sort((a,b)=>b.opacity-a.opacity).slice(0,8),
        absentOpacity:absentOpacityCount ? {samples:absentOpacityCount,
            meanByte:+(absentOpacitySum/absentOpacityCount).toFixed(2),maximumByte:absentOpacityMax} : null,
        worseByTwoCm,displayed:errors(displayedErrors),held:errors(heldErrors),
        opacity:opacityCount ? {samples:opacityCount,meanByteError:+(opacityError/opacityCount).toFixed(2),
            heldMeanByteError:+(heldOpacityError/opacityCount).toFixed(2),maximumByteError:+maxOpacityError.toFixed(2)} : null};
}

function errors(values) {
    if (!values.length) return null;
    values.sort((a,b) => a-b);
    return {meanCm:+(values.reduce((sum,n)=>sum+n,0)/values.length).toFixed(2),
        p95Cm:+values[Math.ceil(.95*values.length)-1].toFixed(2),maximumCm:+values.at(-1).toFixed(2)};
}
