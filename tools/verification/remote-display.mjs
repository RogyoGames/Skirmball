import {readFile} from 'node:fs/promises';

// These samples come from the normal HUD and the texture actually submitted for a remote seat.
export async function inspectRemoteDisplay(path, serverLog, requireBallDrill = true) {
    const reference = new Map();
    for (const match of (await readFile(serverLog, 'utf8')).matchAll(/Skirmball view reference (\d+) ([^\r\n]+)/g)) {
        const [ball, state, ...players] = match[2].trim().split(/\s+/).map(item => item.split(',').map(Number));
        reference.set(Number(match[1]), {ball, state, players});
    }
    const [header, ...lines] = (await readFile(path, 'utf8')).trim().split(/\r?\n/);
    const columns = header.replace(/^\uFEFF/, '').split(',');
    const fields = ['court_ready','view_tick','latest_tick','game_frame_ms','uploaded_pose_s','remote_seat',
                    'remote_x','remote_y','ball_x','ball_y','facing_x','facing_y','referee_tick'];
    const indices = fields.map(field => columns.indexOf(field));
    const phases = ['carrier','flight','charge'].map(field => columns.indexOf(field));
    const motionIndex = columns.indexOf('motion_tick');
    const coastErrors = [], resumeSteps = [];
    let maxLeadTicks = 0, longestHeldGroundMs = 0, groundHoldMs = 0;
    let ballHoldMs = 0, longestHeldFlightMs = 0, flightFramesMovingOnGround = 0;
    let poseHoldsOver50Ms = 0, highestConfirmedClockRate = 0;
    if (indices.some(index => index < 0)) throw new Error('Remote display trace is missing columns');
    const delays = [], uploadAges = [], durations = [], maxSteps = [], positionErrors = [], ballErrors = [], angleErrors = [];
    let previous, clockHold = 0, longestClockHoldMs = 0, heldFrames = 0, backwards = 0, ahead = 0;
    const remoteSeats = new Set();
    const flightErrors = [], poseGaps = [];
    let sincePoseChangeMs = 0, longestHeldMovingPoseMs = 0;
    const phaseMismatches = {carrier: 0, flight: 0, charge: 0};
    let remoteTravel = 0, ballTravel = 0, changedPoses = 0, movingTimeMs = 0;
    let firstTick = Infinity, lastTick = 0;
    for (const line of lines) {
        const cells = line.split(',');
        const [ready, view, latest, ms, uploaded, seat, x, y, bx, by, facingX, facingY, baseTick] = indices.map(i => Number(cells[i]));
        const motion = motionIndex < 0 ? view : Number(cells[motionIndex]);
        if (!ready || view < 0) { previous = undefined; continue; }
        if ([view,latest,ms,uploaded,x,y,bx,by,facingX,facingY].some(value => !Number.isFinite(value))) throw new Error('Invalid HUD sample');
        if (!Number.isFinite(motion) || motion < view - .0001 || motion > latest + 6.001) throw new Error('Locomotion clock outside its horizon');
        maxLeadTicks = Math.max(maxLeadTicks, motion - latest);
        firstTick = Math.min(firstTick, view);
        lastTick = Math.max(lastTick, view);
        const low = Math.floor(view), frac = view - low;
        const a = reference.get(low), b = reference.get(frac ? low + 1 : low);
        const moving = seat >= 0 && uploaded >= 0;
        if (moving) {
            remoteSeats.add(seat);
            movingTimeMs += ms;
            uploadAges.push((motion / 60 - uploaded) * 1000);
        }
        let flyingAcrossCourt = false;
        if (a && b) {
            const lerp = (from, to, i) => from[i] + (to[i] - from[i]) * frac;
            // A restart teleports from goal to centre. A catch attaches the ball immediately at the tick boundary.
            const continuous = a.state[0] === b.state[0] && Math.hypot(a.ball[0]-b.ball[0], a.ball[1]-b.ball[1]) < 4;
            const targetBall = continuous ? [lerp(a.ball,b.ball,0),lerp(a.ball,b.ball,1)] : a.ball;
            const ballError = Math.hypot(bx - targetBall[0], by - targetBall[1]);
            ballErrors.push(ballError);
            if (a.state[1] && a.state[0] < 0 && b.state[0] < 0) {
                flightErrors.push(ballError);
                const nextTick = reference.get(low + 1);
                flyingAcrossCourt = nextTick?.state[1] === a.state[1] && nextTick.state[0] < 0 &&
                    Math.hypot(nextTick.ball[0] - a.ball[0], nextTick.ball[1] - a.ball[1]) > .02;
                if (flyingAcrossCourt) ++flightFramesMovingOnGround;
            }
            const drawn = phases.every(i=>i >= 0) ? phases.map(i=>Number(cells[i])) : reference.get(baseTick)?.state;
            if (drawn) {
                if (drawn[0] !== a.state[0]) ++phaseMismatches.carrier;
                if (drawn[1] !== a.state[1]) ++phaseMismatches.flight;
                if (drawn[2] !== a.state[2]) ++phaseMismatches.charge;
            }
            const coasting = view >= latest - .0001 && motion > latest + .0001;
            const groundTick = coasting ? motion : view;
            const poseTick = Math.floor(groundTick), poseFraction = groundTick - poseTick;
            const p = reference.get(poseTick)?.players[seat];
            const target = reference.get(poseFraction ? poseTick + 1 : poseTick)?.players[seat];
            if (moving && p && target) {
                const channel = i => p[i] + (target[i] - p[i]) * poseFraction;
                const error = Math.hypot(x - channel(0), y - channel(1));
                positionErrors.push(error);
                if (coasting) coastErrors.push(error);
                const rx = channel(2), ry = channel(3);
                if (Math.hypot(rx,ry) > .01) {
                    angleErrors.push(Math.abs(Math.atan2(facingY * rx - facingX * ry, facingX * rx + facingY * ry)) * 180/Math.PI);
                }
            }
        }
        if (view > latest + .0001) ++ahead;
        if (previous) {
            if (view < previous.view || motion < previous.motion) ++backwards;
            if (view === previous.view) { clockHold += ms; ++heldFrames; } else { clockHold = 0; }
            longestClockHoldMs = Math.max(longestClockHoldMs, clockHold);
            const ballStep = Math.hypot(bx - previous.bx, by - previous.by);
            ballTravel += ballStep;
            ballHoldMs = flyingAcrossCourt && previous.flyingAcrossCourt && ballStep < .00001 ? ballHoldMs + ms : 0;
            longestHeldFlightMs = Math.max(longestHeldFlightMs, ballHoldMs);
            if (ms > 0) highestConfirmedClockRate = Math.max(highestConfirmedClockRate, (view - previous.view) / (ms * .06));
            if (moving && previous.seat === seat) {
                const step = Math.hypot(x - previous.x, y - previous.y);
                if (previous.view >= previous.latest - .0001 && previous.motion > previous.latest && latest > previous.latest) resumeSteps.push(step);
                groundHoldMs = step < .00001 ? groundHoldMs + ms : 0;
                longestHeldGroundMs = Math.max(longestHeldGroundMs, groundHoldMs);
                remoteTravel += step;
                maxSteps.push(step);
                sincePoseChangeMs += ms;
                if (uploaded !== previous.uploaded) {
                    ++changedPoses;
                    poseGaps.push(sincePoseChangeMs);
                    sincePoseChangeMs = 0;
                } else {
                    if (sincePoseChangeMs - ms < 50 && sincePoseChangeMs >= 50) ++poseHoldsOver50Ms;
                    longestHeldMovingPoseMs = Math.max(longestHeldMovingPoseMs,sincePoseChangeMs);
                }
            } else { sincePoseChangeMs = 0; groundHoldMs = 0; }
        }
        durations.push(ms);
        delays.push((latest - view) * 1000 / 60);
        previous = {view,motion,latest,x,y,bx,by,uploaded,seat,flyingAcrossCourt};
    }
    if (uploadAges.length < 120 || !changedPoses || remoteTravel <= .5) throw new Error('Insufficient moving remote Challenger evidence');
    if (positionErrors.length < uploadAges.length * .95 || ballErrors.length < durations.length * .95) {
        throw new Error('Insufficient authoritative trajectory overlap');
    }
    if (backwards || ahead) throw new Error('Remote presentation clock discontinuity');
    const percentile = (values, p) => {
        values.sort((a,b) => a-b);
        return Number(values[Math.floor((values.length-1)*p)].toFixed(2));
    };
    const actions = {passes: 0, shots: 0, shotWindups: 0, receptionsInFlight: 0};
    let prior;
    for (const [tick, sample] of reference) {
        if (tick < firstTick || tick > lastTick) continue;
        const [carrier, flight, charge] = sample.state;
        if (prior) {
            if (prior[1] !== 1 && flight === 1) ++actions.passes;
            if (prior[1] !== 4 && flight === 4) ++actions.shots;
            if (prior[2] !== 4 && charge === 4) ++actions.shotWindups;
            if (prior[0] < 0 && prior[1] && carrier >= 0) ++actions.receptionsInFlight;
        }
        prior = sample.state;
    }
    if (requireBallDrill && (!actions.passes || !actions.receptionsInFlight || ballTravel < 1)) {
        throw new Error('The eight-client drill did not produce a pass and a reception on a moving ball: ' + JSON.stringify(actions));
    }
    const minTextureAgeMs = Math.min(...uploadAges);
    if (minTextureAgeMs < -1) throw new Error('A remote texture was displayed early by '+(-minTextureAgeMs).toFixed(2)+' ms');
    const seconds = durations.reduce((a,b) => a+b, 0) * .001;
    return {remoteSeats: [...remoteSeats], phaseMismatches, flightSamples: flightErrors.length,
        maxLeadTicks, longestHeldGroundMs, longestHeldFlightMs, flightFramesMovingOnGround, highestConfirmedClockRate,
        poseHoldsOver50Ms, coastingFrames: coastErrors.length,
        coastErrorP95Meters: coastErrors.length ? percentile(coastErrors,.95) : null,
        largestResumeStepMeters: resumeSteps.length ? percentile(resumeSteps,1) : null,
        freeFlightErrorP95Meters: flightErrors.length ? percentile(flightErrors,.95) : null, movingSeconds: movingTimeMs * .001, actions, frames: durations.length, seconds, heldFrames, longestClockHoldMs,
        presentationLagBehindLatestP50Ms: percentile(delays,.5), presentationLagBehindLatestP95Ms: percentile(delays,.95),
        minTextureAgeMs, longestHeldMovingPoseMs, movingPoseIntervalP95Ms: percentile(poseGaps,.95),
        remoteTextureAgeP50Ms: percentile(uploadAges,.5), remoteTextureAgeP95Ms: percentile(uploadAges,.95), distinctRemotePosesPerSecond: changedPoses / (movingTimeMs * .001),
        referenceSamples: positionErrors.length, positionErrorP95Meters: percentile(positionErrors,.95),
        positionErrorP99Meters: percentile(positionErrors,.99), worstPositionErrorMeters: percentile(positionErrors,1),
        facingErrorP95Degrees: percentile(angleErrors,.95), ballErrorP95Meters: percentile(ballErrors,.95),
        ballErrorP99Meters: percentile(ballErrors,.99), worstBallErrorMeters: percentile(ballErrors,1),
        largestRemoteStepMeters: percentile(maxSteps,1), remoteTravelMeters: remoteTravel, ballTravelMeters: ballTravel};
}
