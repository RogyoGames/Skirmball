// Run with the pinned qjs --std -I ChallengerGeometry.js. Writes every queried socket for byte comparison.
(function replayGeometry() {
    const [, mode, repeatText, outputPath, ...traces] = scriptArgs;
    const matchClock = traces[0]?.startsWith('--clock=') ? Number(traces.shift().slice(8)) : null;
    if (matchClock !== null && (!Number.isFinite(matchClock) || matchClock < 0)) throw new Error('Invalid referee start time');
    const repeats = Number(repeatText);
    if (!['eager', 'deferred'].includes(mode) || !Number.isInteger(repeats) || repeats < 1 || !traces.length) {
        throw new Error('Expected eager|deferred REPEATS OUTPUT.bin TRACE.poses ...');
    }
    const examples = traces.map(path => std.loadFile(path).trim().split(/\r?\n/).map(line => {
        const [scenario, step, seat, ...values] = line.trim().split(/\s+/);
        if (values.length !== 32) throw new Error('Expected a 32-channel pose in ' + path);
        return {scenario, step: Number(step), seat: Number(seat), channels: Float32Array.from(values, Number)};
    }));
    // Recorded fixtures begin near kickoff. Rebase the same inputs onto the referee's accumulated
    // float clock to exercise the exact time differences passed to the authored gait later in a round.
    let oneStep = 0, twoSteps = 0;
    if (matchClock !== null) {
        const ruleStep = Math.fround(1 / 120);
        for (const rows of examples) {
            let time = Math.fround(matchClock);
            for (const row of rows) {
                if (row.seat === 0) {
                    if (row.step === 0) time = Math.fround(matchClock);
                    const next = Math.fround(time + ruleStep);
                    if (Math.ceil((next - time) * 120) === 2) ++twoSteps;
                    else ++oneStep;
                    time = next;
                }
                row.channels[0] = time;
            }
        }
    }
    const output = std.open(outputPath, 'wb');
    if (!output) throw new Error('Failed to open socket trace');
    let updates = 0, requests = 0;
    const clock = typeof performance !== 'undefined' ? () => performance.now() : () => os.now();
    const started = clock();
    try {
        for (let pass = 0; pass < repeats; ++pass) {
            for (const rows of examples) {
                const seats = new Map();
                for (const row of rows) {
                    let actor = seats.get(row.seat);
                    if (!actor || row.step === 0 || actor.scenario !== row.scenario) {
                        const frame = new Float32Array(41);
                        actor = {scenario: row.scenario, frame, advance: createChallengerGeometry(frame.buffer, mode === 'deferred')};
                        seats.set(row.seat, actor);
                    }
                    actor.frame.set(row.channels);
                    actor.advance();
                    ++updates;
                    // Sample both consecutive requests and gaps, including the first and closing steps.
                    if (mode === 'eager' || row.step % 13 < 2 || (row.step + row.seat * 3) % 17 === 0) {
                        if (mode === 'deferred') actor.advance.resolve();
                        if (!pass) output.write(actor.frame.buffer, 32 * 4, 9 * 4);
                        ++requests;
                    }
                }
            }
        }
    } finally { output.close(); }
    print(JSON.stringify({mode, repeats, updates, requests, matchClock, oneStep, twoSteps, elapsedMs: clock() - started}));
})();
