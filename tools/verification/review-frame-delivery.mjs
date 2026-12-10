import {readFile} from 'node:fs/promises';

// The viewport clock and owner-correction log both use the same Windows process monotonic clock.
export async function reviewFrameDelivery(displayPath, clientPath, serverPath, downstream = null) {
    const [viewport, client, server] = await Promise.all([displayPath, clientPath, serverPath].map(file => readFile(file, 'utf8')));
    const [header, ...lines] = viewport.trim().split(/\r?\n/);
    const columns = header.replace(/^\uFEFF/, '').split(',');
    const fields = ['latest_tick', 'hud_time_100ns', 'foreground', 'court_ready'].map(field => columns.indexOf(field));
    if (fields.includes(-1)) throw new Error('Missing clock or focus evidence');
    const corrections = [...client.matchAll(/Skirmball owner correction receipt=\d+ qpc=([\d.]+)(?: tick=(\d+))?/g)]
        .map(row => ({time:Number(row[1]), tick:row[2] === undefined ? null : Number(row[2])}));
    const tickedCorrections = corrections.length && corrections.every(sample => sample.tick !== null);
    const counters = new Map([...client.matchAll(/Skirmball world delivery tick=(\d+) received=(\d+) missing=(\d+) late=(\d+) recovered=(\d+) duplicate=(\d+)/g)]
        .map(row => [Number(row[1]), row.slice(2).map(Number)]));
    const gaps = [];
    let prior, firstTick, lastTick, correction = 0;
    for (const line of lines) {
        const cells = line.split(',');
        const [tick, time, foreground, ready] = fields.map(i => Number(cells[i]));
        if (foreground !== 1) throw new Error('Unfocused viewport in delivery measurement');
        if (ready !== 1 || tick <= 0) { prior = undefined; continue; }
        if (prior?.tick === tick) continue;
        const now = time / 1e7;
        if (prior) {
            if (tick < prior.tick || now <= prior.time) throw new Error('Non-monotonic receipt evidence');
            while (correction < corrections.length && corrections[correction].time <= prior.time) ++correction;
            const start = correction;
            let newer = 0, firstNewerMs = null, newest = prior.tick;
            while (correction < corrections.length && corrections[correction].time < now) {
                const sample = corrections[correction++];
                if (sample.tick !== null && sample.tick > newest) {
                    ++newer;
                    firstNewerMs ??= (sample.time - prior.time) * 1000;
                    newest = sample.tick;
                }
            }
            const interval = {ms:(now-prior.time)*1000, ticks:tick-prior.tick, from:prior.tick, to:tick,
                start100ns:Math.round(prior.time*1e7), end100ns:time, ownerCorrections:correction-start};
            if (tickedCorrections) Object.assign(interval, {newerOwnerStates:newer, firstNewerMs, ownerLeadTicks:newest-prior.tick});
            gaps.push(interval);
        }
        firstTick ??= tick;
        lastTick = tick;
        prior = {tick, time:now};
    }
    if (!gaps.length) throw new Error('No complete receipt intervals');
    gaps.sort((a,b) => a.ms-b.ms);
    const ranked = (list,p) => list[Math.max(0, Math.ceil(p*list.length)-1)];
    const payloads = [], bodies = [], sampleTicks = [];
    let compact = 0;
    for (const row of server.matchAll(/Skirmball frame payload tick=(\d+) bits=(\d+) robots=\d+ shots=\d+ cues=\d+(?: statebits=(\d+) compact=([01]))?/g)) {
        const tick = Number(row[1]);
        if (tick < firstTick || tick > lastTick) continue;
        sampleTicks.push(tick);
        payloads.push(Math.ceil(Number(row[2])/8));
        if (row[3] !== undefined) { bodies.push(Math.ceil(Number(row[3])/8)); compact += Number(row[4]); }
    }
    const sizes = list => {
        if (!list.length) return null;
        list.sort((a,b)=>a-b);
        return {samples:list.length, medianBytes:ranked(list,.5), p95Bytes:ranked(list,.95), maximumBytes:list.at(-1)};
    };
    const longGaps = gaps.filter(gap => gap.ms > 200);
    const freshOwner = tickedCorrections ? {
        intervals:longGaps.length, intervalsWithNewerState:longGaps.filter(gap => gap.newerOwnerStates > 0).length,
        totalNewerStates:longGaps.reduce((sum,gap) => sum + gap.newerOwnerStates, 0)
    } : null;
    // The referee and the Windows viewer have independent monotonic clocks. Match their rule tick ranges.
    const stalls = [...server.matchAll(/Skirmball referee stall from=(\d+) to=(\d+) loop_ms=([\d.]+) work_ms=([\d.]+) thread_cpu_ms=([\d.]+)/g)]
        .map(row => ({from:Number(row[1]), to:Number(row[2]), loopMs:Number(row[3]), workMs:Number(row[4]), threadCpuMs:Number(row[5])}))
        .filter(stall => stall.to > firstTick && stall.from < lastTick);
    const slowest = gaps.slice(-3).reverse().map(gap => {
        const bytes = payloads.filter((_, i) => sampleTicks[i] > gap.from && sampleTicks[i] <= gap.to);
        const report = {...gap, sampledPayloadBytes:sizes(bytes)};
        if (stalls.length) {
            report.refereeStallsInTickRange = stalls.filter(stall => stall.to > gap.from && stall.from < gap.to);
            // The server flushes the network after the game-mode tick. A stall recorded at the next
            // tick can therefore include time spent sending the snapshot at the end of this interval.
            report.refereeStallFollowingLastTick = stalls.find(stall => stall.from === gap.to) ?? null;
        }
        const before = counters.get(gap.from), after = counters.get(gap.to);
        if (before && after) {
            report.enginePackets = Object.fromEntries(['received','missing','lateDiscarded','recovered','duplicate']
                .map((key,i) => [key, after[i]-before[i]]));
        }
        if (downstream) {
            if (!downstream.length || downstream[0][0] > gap.start100ns || downstream.at(-1)[0] < gap.end100ns) {
                throw new Error('Datagram trace and viewport do not cover the same performance-counter interval');
            }
            const packets = downstream.filter(packet => packet[0] > gap.start100ns && packet[0] <= gap.end100ns);
            const originals = packets.filter(packet => !packet[3]);
            report.datagramsDelivered = {originals:originals.length, duplicates:packets.length-originals.length,
                outOfOrderOriginals:originals.filter(packet => packet[4] > 0).length,
                bytes:sizes(originals.map(packet => packet[2])),
                atLeast512Bytes:originals.filter(packet => packet[2] >= 512).length};
        }
        return report;
    });
    return {firstTick, lastTick, completedIntervals:gaps.length, p95Ms:ranked(gaps,.95).ms, over200Ms:longGaps.length, freshOwner,
        refereeStalls:stalls,
        slowest, wire:sizes(payloads), state:sizes(bodies), compactSamples:bodies.length ? compact : null};
}
