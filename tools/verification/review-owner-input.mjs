import {readFile} from 'node:fs/promises';

function distribution(values) {
    if (!values.length) return null;
    values.sort((a,b) => a-b);
    const at = p => Number(values[Math.floor((values.length-1)*p)].toFixed(2));
    return {samples:values.length, medianMs:at(.5), p95Ms:at(.95), maximumMs:at(1)};
}

// Input-sampling, camera and HUD stamps share this Windows process's performance counter.
export async function reviewOwnerInput(clientLog, csv) {
    const [log,display] = await Promise.all([readFile(clientLog,'utf8'),readFile(csv,'utf8')]);
    const [header,...lines] = display.trim().split(/\r?\n/);
    const columns = header.replace(/^\uFEFF/,'').split(',');
    const fields = ['hud_time_100ns','foreground','owner_seat','owner_dash_travel'].map(s=>columns.indexOf(s));
    if (fields.includes(-1)) throw new Error('Owner trail measurements are missing');
    const frames = lines.map(line => {
        const cells = line.split(',');
        const [qpc,focus,seat,travel] = fields.map(i=>Number(cells[i]));
        return {stamp:qpc*1e-7,focus,seat,trail:travel>.001};
    });
    if (!frames.length || frames.some(f=>!f.focus)) throw new Error('Owner input requires a focused viewport');
    const first = frames[0].stamp, last = frames.at(-1).stamp;
    const inputs = [...log.matchAll(/Skirmball owner input seq=(\d+) pressed=(\d+) qpc=([\d.]+)/g)]
        .map(m=>({seq:Number(m[1]),pressed:Number(m[2]),stamp:Number(m[3])})).filter(i=>i.stamp >= first && i.stamp <= last);
    const corrections = [...log.matchAll(/Skirmball owner correction receipt=(\d+) qpc=([\d.]+)/g)]
        .map(m=>({receipt:Number(m[1]),stamp:Number(m[2])}));
    if (!inputs.length || !corrections.length) throw new Error('No owner command and correction evidence');
    const ackDelays = [];
    let cursor = 0;
    for (const input of inputs) {
        while (cursor < corrections.length && corrections[cursor].receipt < input.seq) cursor++;
        const ack = corrections[cursor];
        if (ack && ack.stamp >= input.stamp) ackDelays.push((ack.stamp-input.stamp)*1000);
    }
    const dashPresses = inputs.filter(i=>i.pressed & 8);
    const trailOnsets = frames.filter((f,i)=>i && f.seat >= 0 && f.seat === frames[i-1].seat && f.trail && !frames[i-1].trail);
    // Pair one edge and one cue only. Retries, cooldowns and off-screen time can legitimately leave unmatched inputs.
    const pairs = [];
    let onset = 0;
    for (const [i,press] of dashPresses.entries()) {
        while (onset < trailOnsets.length && trailOnsets[onset].stamp < press.stamp) onset++;
        const frame = trailOnsets[onset];
        const until = Math.min(dashPresses[i+1]?.stamp ?? last, press.stamp + .65);
        if (!frame || frame.stamp >= until) continue;
        const ack = corrections.find(c=>c.receipt >= press.seq);
        pairs.push({sequence:press.seq,seat:frame.seat,drawMs:Number(((frame.stamp-press.stamp)*1000).toFixed(2)),
            receiptMs:ack ? Number(((ack.stamp-press.stamp)*1000).toFixed(2)) : null});
        onset++;
    }
    return {inputToCumulativeReceipt:distribution(ackDelays), dashPresses:dashPresses.length, trailOnsets:trailOnsets.length,
        inputToDrawnTrail:distribution(pairs.map(p=>p.drawMs)), beforeReceipt:pairs.filter(p=>p.receiptMs!==null && p.drawMs<p.receiptMs).length,
        unpairedDashPresses:dashPresses.length-pairs.length, pairs};
}
