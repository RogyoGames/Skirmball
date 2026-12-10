// Arrival and application use the same monotonic Linux clock. Report only the observed display interval.
export function reviewRefereeInput(log, firstTick, lastTick) {
    const seats = new Map();
    for (const match of log.matchAll(/Skirmball referee input arrival seat=(\d+) seq=(\d+) stamp=([\d.]+)/g)) {
        const seat = Number(match[1]);
        if (!seats.has(seat)) seats.set(seat, {arrivals:new Map(), dwell:[], depths:[], retired:0});
        seats.get(seat).arrivals.set(Number(match[2]), Number(match[3]));
    }
    for (const match of log.matchAll(/Skirmball referee input applied seat=(\d+) seq=(\d+) depth=(\d+) retired=(\d+) tick=(\d+) stamp=([\d.]+)/g)) {
        const [seat, seq, depth, retired, tick, stamp] = match.slice(1).map(Number);
        if (tick < firstTick || tick > lastTick) continue;
        const row = seats.get(seat);
        if (!row) throw new Error('Missing input arrival records for seat '+seat);
        row.retired += retired;
        if (seq % 12) continue;
        const arrival = row.arrivals.get(seq);
        if (arrival === undefined || stamp < arrival) throw new Error('Invalid referee input residence for seat '+seat+', seq '+seq);
        row.dwell.push((stamp-arrival)*1000);
        row.depths.push(depth);
    }
    function distribution(values) {
        if (!values.length) throw new Error('Empty referee input interval');
        values.sort((a,b)=>a-b);
        const at = p => +values[Math.floor((values.length-1)*p)].toFixed(3);
        return {samples:values.length,median:at(.5),p95:at(.95),maximum:at(1)};
    }
    return [...seats.entries()].sort(([a],[b])=>a-b).map(([seat,row]) => ({
        seat, residenceMs:distribution(row.dwell), depth:distribution(row.depths), retired:row.retired
    }));
}
