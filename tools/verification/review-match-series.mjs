import {readFile, writeFile} from 'node:fs/promises';
import {resolve} from 'node:path';

const [sequence, output] = process.argv.slice(2);
if (!sequence || !output) throw new Error('Expected the match-matrix sequence log and output JSON');
const read = async file => JSON.parse((await readFile(file, 'utf8')).replace(/^\uFEFF/, ''));
const series = [];
async function collect(match) {
    if (match.exitCode !== 0) {
        series.push({route:match.profile, qualified:false, logs:match.logs, failure:match.error ?? match.exitCode});
        return;
    }
    const result = await read(resolve(match.logs, 'result.json'));
    const display = result.displayResult;
    const delivery = display.frameDelivery;
    const rates = result.refereeTiming.filter((window,index,all) => index > 0 &&
        all[index-1].tick >= delivery.firstTick && window.tick <= delivery.lastTick);
    if (!rates.length || display.foregroundFrames !== match.frames || !result.matchedSnapshots.every(n => n > 0)) {
        throw new Error('Missing complete foreground, referee or network receipts in ' + match.logs);
    }
    const inputCadence = display.matchplay?.inputCadence;
    series.push({route:match.profile, qualified:inputCadence?.allWithinTenPercentOf60Hz === true, foregroundQualified:true,
        fullRateInputs:inputCadence?.allWithinTenPercentOf60Hz ?? null, frameBudgetMet:match.framesOverBudget === 0,
        publishEachStep:display.matchplay?.publishEachStep ?? result.publishEachStep ?? false,
        reservedHostCores:display.matchplay?.reservedHostCores ?? result.reservedHostCores ?? 0,
        observedStateHz:+(delivery.completedIntervals / (display.fullInterval.durationSeconds ?? match.frames/match.averageFps)).toFixed(2),
        refereeStalls:delivery.refereeStalls ?? [], observerMeanDownstreamBytesPerSecond:result.links[display.displayDevice]?.downBytesPerSecond ?? null,
        inputRatesDuringDisplay:inputCadence?.seats ?? null, frames:match.frames, mean:match.averageFps, p99:match.frameMsP99,
        worstMs:match.maxMs, late:match.framesOverBudget, minSecond:match.fpsPerCompleteSecond.min,
        maxSecond:match.fpsPerCompleteSecond.max, allGreenSeconds:match.onScreenHistogram.allGreenSeconds,
        seats:result.matchedSnapshots.length, matchedStates:result.matchedSnapshots, phaseMismatch:match.phaseMismatches,
        serverMin:Math.min(...rates.map(row=>row.rate)), serverMax:Math.max(...rates.map(row=>row.rate)),
        maxLoopGapMs:Math.max(...rates.map(row=>row.max)),
        refereeMeanCpuCores:result.refereeProcess?.mean_cpu_cores ?? null,
        refereeRssAtStart:result.refereeProcess?.rss_bytes_start ?? null,
        refereeRssAtEnd:result.refereeProcess?.rss_bytes_end ?? null,
        maxSimCpuPerTick:Math.max(...rates.map(row=>row.projection.simulationCpuMs)),
        fullStateGapMs:delivery.slowest[0]?.ms ?? null, payload:delivery.wire,
        movingRobotHoldMs:display.remote.worldHolds.robot.longest?.ms ?? null,
        projectileHoldMs:display.remote.worldHolds.projectile.longest?.ms ?? null,
        wholeCourtMotion:display.courtMotion ?? null,
        slowestDeliveryEnginePackets:delivery.slowest[0]?.enginePackets ?? null,
        situation:match.actions, log:match.logs});
}
for (const matrix of (await readFile(sequence, 'utf8')).trim().split(/\r?\n/)) {
    for (const match of await read(resolve(matrix, 'results.json'))) await collect(match);
}
await writeFile(output, JSON.stringify(series,null,2)+'\n');
console.table(series.map(r=>({route:r.route,frames:r.frames,mean:r.mean,p99:r.p99,late:r.late,
    robot:r.movingRobotHoldMs,shot:r.projectileHoldMs})));
