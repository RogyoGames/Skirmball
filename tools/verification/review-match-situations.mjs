import {readFile} from 'node:fs/promises';

// Join the referee's credited events to the game frames on which the observer actually saw that time.
export async function reviewMatchSituations(logFile, displayFile) {
    const [log, display] = await Promise.all([readFile(logFile, 'utf8'), readFile(displayFile, 'utf8')]);
    const samples = new Map(), events = [];
    for (const line of log.split(/\r?\n/)) {
        const view = /Skirmball view reference (\d+) (.+)/.exec(line);
        if (view) {
            const [, state, ...positions] = view[2].trim().split(/\s+/).map(item => item.split(',').map(Number));
            samples.set(Number(view[1]), {state, positions});
            continue;
        }
        const detail = /Skirmball situation (\d+) (.+)/.exec(line);
        if (!detail) continue;
        const sample = samples.get(Number(detail[1]));
        if (!sample) throw new Error('Situation without its referee view');
        const [score, ...players] = detail[2].trim().split(/\s+/).map(item => item.split(',').map(Number));
        Object.assign(sample, {score, players});
    }
    const [header, ...lines] = display.trim().split(/\r?\n/);
    const keys = header.replace(/^\uFEFF/, '').split(',');
    const fields = ['view_tick','game_frame_ms','foreground','court_ready','remote_seat','uploaded_pose_s','remote_x','remote_y','visible_remote_mask'];
    const indices = fields.map(key => keys.indexOf(key));
    if (indices.includes(-1)) throw new Error('Missing observed match fields');
    const frames = lines.map(line => {
        const cells = line.split(',');
        return indices.map(i => Number(cells[i]));
    });
    if (frames.some(frame => frame[2] !== 1)) throw new Error('The review did not keep the game foreground');
    const visible = frames.filter(frame => frame[3] && frame[0] >= 0);
    if (!visible.length) throw new Error('No observed match play');
    const first = visible[0][0], last = visible.at(-1)[0];
    const add = (type, tick, seat, other = -1) => events.push({type, tick, seat, other});
    const team = seat => seat < 4 ? 0 : 1;
    let previous, activePass, lastDash;
    let attacks = [];
    for (const [tick, sample] of samples) {
        // The live referee can still be writing a later tick while the captured viewport is being reviewed.
        if (tick > Math.ceil(last)) break;
        const [carrier, flight, charge] = sample.state;
        if (!sample.players) throw new Error(`Missing referee situation at tick ${tick} in the captured interval`);
        if (previous) {
            const [former, oldFlight, oldCharge] = previous.state;
            const kos = [], casualties = [];
            for (let seat = 0; seat < sample.players.length; seat++) {
                const [steals, credited, down, contacts, pose] = sample.players[seat];
                const old = previous.players[seat];
                if ((pose & 1) && !(old[4] & 1)) add('dash', tick, seat);
                if (credited > old[1]) kos.push(seat);
                if (down > old[2]) casualties.push(seat);
                if (former >= 0 && carrier === seat && team(former) !== team(seat) && steals > old[0] &&
                    (contacts & (1 << former)) && !(old[3] & (1 << former))) {
                    add('dash-steal', tick, seat, former);
                    if (lastDash && lastDash.winner === former && lastDash.dispossessed === seat && tick-lastDash.tick <= 180) {
                        add('counter-dash-recovery', tick, seat, former);
                    }
                    lastDash = {winner:seat,dispossessed:former,tick};
                }
            }
            if (kos.length === 1 && casualties.length === 1 && team(kos[0]) !== team(casualties[0])) {
                const [killer] = kos, [victim] = casualties;
                add('credited-ko', tick, killer, victim);
                const before = samples.get(tick-6);
                if (before) {
                    const d = s => Math.hypot(s.positions[killer][0]-s.positions[victim][0], s.positions[killer][1]-s.positions[victim][1]);
                    const v = before.positions[victim], w = sample.positions[victim], k = before.positions[killer];
                    if (d(before) > d(sample) && (w[0]-v[0])*(k[0]-v[0]) + (w[1]-v[1])*(k[1]-v[1]) > 0) {
                        add('approaching-opponent-ko', tick, killer, victim);
                        attacks = attacks.filter(a=>a.first !== killer || a.stage !== 'through');
                        attacks.push({team:team(killer),stage:'through',at:tick,first:killer,second:-1,third:-1});
                    }
                }
            }
            attacks = attacks.filter(a=>tick-a.at <= 1200 && (carrier < 0 || team(carrier) === a.team));
            if (lastDash && lastDash.tick !== tick && former === lastDash.winner && carrier !== former) lastDash = undefined;
            if (carrier >= 0 && oldCharge !== 4 && charge === 4) add('shot-windup', tick, carrier);
            if (flight && carrier < 0 && (sample.score[5] !== previous.score[5] || flight !== oldFlight || former >= 0)) {
                const thrower = sample.score[4];
                if (thrower >= 0) {
                    const kind = {1:'pass',2:'through-pass',4:'shot',32:'clear'}[flight];
                    if (kind) add(kind, tick, thrower);
                    activePass = flight === 1 || flight === 2 ? {thrower,flight,tick} : undefined;
                    attacks = attacks.filter(a=>{
                        if (a.stage === 'through' && flight === 2 && thrower === a.first) a.stage = 'first-reception';
                        else if (a.stage === 'relay' && flight === 1 && thrower === a.second) a.stage = 'third-reception';
                        else if (a.stage === 'shoot' && flight === 4 && thrower === a.third) a.stage = 'goal';
                        else return false;
                        return true;
                    });
                }
            }
            if (activePass && tick - activePass.tick > 120) {
                activePass = undefined;
                attacks = attacks.filter(a=>a.stage !== 'first-reception' && a.stage !== 'third-reception');
            }
            if (former < 0 && carrier >= 0 && activePass) {
                if (team(carrier) === team(activePass.thrower) && carrier !== activePass.thrower) {
                    add('completed-pass', tick, carrier, activePass.thrower);
                    add(oldFlight ? 'air-reception' : 'ground-reception', tick, carrier, activePass.thrower);
                    for (const a of attacks) {
                        if (a.stage === 'first-reception' && activePass.flight === 2 && activePass.thrower === a.first) {
                            a.second = carrier; a.stage = 'relay';
                        } else if (a.stage === 'third-reception' && activePass.thrower === a.second && carrier !== a.first) {
                            a.third = carrier; a.stage = 'shoot';
                        }
                    }
                }
                activePass = undefined;
            }
            if (sample.score[0] !== previous.score[0] || sample.score[1] !== previous.score[1]) {
                const scorer = sample.score[3];
                add('goal', tick, scorer);
                const completed = attacks.find(a=>a.stage === 'goal' && scorer === a.third);
                if (completed) {
                    events.push({type:'ko-through-pass-third-player-goal',tick,seat:scorer,other:completed.first,
                        middle:completed.second,koTick:completed.at});
                }
                attacks = [];
                activePass = lastDash = undefined;
            }
        }
        previous = sample;
    }
    const counts = {}, visibleRemoteEvents = {}, observed = [];
    for (const event of events) {
        if (event.tick < first || event.tick > last) continue;
        // A two-second window around the action includes the transition into and out of it.
        const window = visible.filter(f => f[0] >= event.tick-60 && f[0] <= event.tick+60);
        if (!window.length) continue;
        const ms = window.map(f => f[1]).sort((a,b) => a-b);
        let held = 0, longestHeldMovingPoseMs = 0;
        for (let i = 1; i < window.length; i++) {
            const f = window[i], p = window[i-1];
            const moving = f[4] >= 0 && f[4] === p[4] && f[5] >= 0 && Math.hypot(f[6]-p[6],f[7]-p[7]) > .0001;
            held = moving && f[5] === p[5] ? held+f[1] : 0;
            longestHeldMovingPoseMs = Math.max(longestHeldMovingPoseMs, held);
        }
        counts[event.type] = (counts[event.type] ?? 0)+1;
        const nearest = window.reduce((a,b) => Math.abs(a[0]-event.tick) < Math.abs(b[0]-event.tick) ? a : b);
        const remoteSubjectVisible = event.seat >= 0 && Boolean(nearest[8] & (1 << event.seat));
        const otherRemoteVisible = event.other >= 0 && Boolean(nearest[8] & (1 << event.other));
        if (remoteSubjectVisible) visibleRemoteEvents[event.type] = (visibleRemoteEvents[event.type] ?? 0)+1;
        observed.push({...event, remoteSubjectVisible, otherRemoteVisible, frames:ms.length,
            p99Ms:ms[Math.floor((ms.length-1)*.99)], worstFrameMs:ms.at(-1),
            longestHeldMovingPoseMs:Math.round(longestHeldMovingPoseMs*100)/100});
    }
    return {firstTick:first,lastTick:last,counts,visibleRemoteEvents,events:observed};
}
