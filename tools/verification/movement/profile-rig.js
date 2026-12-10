// Run the pinned qjs --std -I ChallengerGeometry.js profile-rig.js TRACE.poses [REPEATS].
(function profileMatchGeometry() {
    const input = std.loadFile(scriptArgs[1]);
    if (!input) throw new Error('Missing rule pose trace');
    const repeats = Number(scriptArgs[2] || 1);
    const rows = input.trim().split(/\r?\n/).map(line => {
        const [scenario, step, seat, ...channels] = line.trim().split(/\s+/);
        if (channels.length !== 32) throw new Error('Expected the 32-channel Challenger pose');
        return {scenario, step: Number(step), seat: Number(seat), channels: Float32Array.from(channels, Number)};
    });
    const clock = typeof performance !== 'undefined' ? () => performance.now() : () => os.now();
    const groups = {};
    let childTime = 0;
    function observe(type, method, label) {
        const original = type[method];
        const counter = groups[label] = {calls: 0, exclusiveMs: 0};
        type[method] = function(...args) {
            const parentTime = childTime;
            childTime = 0;
            const before = clock();
            const result = original.apply(this, args);
            const elapsed = clock() - before;
            counter.calls++;
            counter.exclusiveMs += elapsed - childTime;
            childTime = parentTime + elapsed;
            return result;
        };
    }
    const stride = Object.getPrototypeOf(new TrialMotion.Motor(0, 0).feet);
    observe(TrialMotion.Motor.prototype, 'update', 'motor');
    observe(stride, 'update', 'feet');
    observe(stride, 'load', 'footLoad');
    observe(TrialLocomotion.PosePlayer.prototype, 'advance', 'locomotion');
    observe(TrialMotion.Motor.prototype, 'pose', 'bodyPose');
    observe(TrialRig, 'core', 'upperBody');
    observe(Handling, 'state', 'handlingState');
    observe(Handling, 'apply', 'hand');
    const started = clock();
    let checksum = 0;
    for (let pass = 0; pass < repeats; pass++) {
        const seats = new Map();
        for (const row of rows) {
            if (row.step === 0 || !seats.has(row.seat)) {
                const frame = new Float32Array(41);
                seats.set(row.seat, {frame, update: createChallengerGeometry(frame.buffer)});
            }
            const {frame, update} = seats.get(row.seat);
            frame.set(row.channels);
            childTime = 0;
            update();
            checksum += frame[32] + frame[35];
        }
    }
    print(JSON.stringify({poses: rows.length * repeats, totalMs: clock() - started, checksum, groups}));
})();
