import { readFile } from 'node:fs/promises';
import { join } from 'node:path';
import { setTimeout as delay } from 'node:timers/promises';

// On Windows, libuv and Windows Graphics Capture use the system performance counter.
const counter100ns = () => Number(process.hrtime.bigint() / 100n);

export async function interruptRecordedLink(directory, link, milliseconds) {
    const ready = join(directory, 'visual-motion.ready.json');
    const deadline = Date.now() + 26000;
    let firstStamp = 0;
    while (!firstStamp) {
        const receipt = await readFile(ready, 'utf8').catch(() => undefined);
        if (receipt) firstStamp = JSON.parse(receipt).wgcTime100ns;
        if (Date.now() >= deadline) throw new Error('No first-frame receipt from the capture worker');
        if (!firstStamp) await delay(25);
    }
    await delay(Math.max(0, 2200 - (counter100ns() - firstStamp) / 10000));
    const start = counter100ns();
    link.interruptDownstream(milliseconds);
    await delay(milliseconds + 100);
    const discarded = link.discardedDownstream();
    if (!discarded) throw new Error('No downstream datagrams crossed the recorded interruption');
    return {start100ns: start, requestedMs: milliseconds, discarded};
}

export async function inspectCapturedDisplay(directory, gap, traceFile = 'display.csv') {
    const trace = (await readFile(join(directory, traceFile), 'utf8')).trim().split(/\r?\n/);
    const columns = trace.shift().replace(/^\uFEFF/, '').split(',');
    const hud = columns.indexOf('hud_time_100ns');
    // Earlier packages only expose the last DXGI refresh. Use it for coverage, not exact frame attribution.
    const time = hud >= 0 ? hud : columns.indexOf('sync_qpc');
    const latest = columns.indexOf('latest_tick'), ready = columns.indexOf('court_ready');
    const pose = columns.indexOf('uploaded_pose_s'), seat = columns.indexOf('remote_seat');
    const frameMs = columns.indexOf('game_frame_ms');
    if ([time,latest,ready].includes(-1)) throw new Error('The rendered trace lacks a capture clock or a match state');
    const frames = trace.map(line => line.split(',')).filter(row => row[ready] === '1' && Number(row[time]) > 0);
    const images = (await readFile(join(directory, 'visual-motion.csv'), 'utf8')).trim().split(/\r?\n/).slice(1)
        .map(row => Number(row.split(',')[1]));
    if (images.length < 2 || !frames.length) throw new Error('Empty game window recording');
    const start = images[0], end = images.at(-1);
    if (start < Number(frames[0][time]) || end > Number(frames.at(-1)[time])) {
        throw new Error('The rendered trace does not cover the recorded game window');
    }
    if (gap && (gap.start100ns <= start || gap.start100ns + gap.requestedMs * 10000 >= end)) {
        throw new Error('The controlled interruption fell outside the video');
    }
    const recordedCut = gap && {atSeconds: (gap.start100ns - start) / 1e7, durationMs: gap.requestedMs, discarded: gap.discarded};
    if (hud < 0) {
        return {clock:'DXGI-coverage-only',capturedFrames:images.length,seconds:(end-start)/1e7,interruption:recordedCut};
    }
    const selected = frames.filter(row => Number(row[time]) >= start && Number(row[time]) <= end);
    if (selected.length < 2) throw new Error('Insufficient rendered samples inside the recording');
    let previous = selected[0], receiptAt = Number(previous[time]), poseAt = receiptAt;
    let longestDeliveryGapMs = 0, longestHeldMovingPoseMs = 0, largestEngineFrameMs = 0;
    let largestOverlap = 0, gapReceiptMs = 0;
    const durations = [];
    for (const row of selected) {
        const stamp = Number(row[time]);
        const deliveryMs = (stamp - receiptAt) / 10000;
        durations.push(Number(row[frameMs]));
        largestEngineFrameMs = Math.max(largestEngineFrameMs, Number(row[frameMs]));
        longestDeliveryGapMs = Math.max(longestDeliveryGapMs, deliveryMs);
        if (gap) {
            const overlap = Math.min(stamp, gap.start100ns + gap.requestedMs * 10000) - Math.max(receiptAt, gap.start100ns);
            if (overlap > 0 && overlap >= largestOverlap) { largestOverlap = overlap; gapReceiptMs = deliveryMs; }
        }
        if (row[latest] !== previous[latest]) receiptAt = stamp;
        if (Number(row[seat]) < 0 || row[seat] !== previous[seat] || Number(row[pose]) < 0) poseAt = stamp;
        else if (row[pose] !== previous[pose]) poseAt = stamp;
        else longestHeldMovingPoseMs = Math.max(longestHeldMovingPoseMs, (stamp - poseAt) / 10000);
        previous = row;
    }
    durations.sort((a,b) => a-b);
    if (gap && largestOverlap < (gap.requestedMs - 40) * 10000) {
        throw new Error('The rendered trace did not witness the requested downstream interruption');
    }
    return {clock:'HUD-QPC', capturedFrames: images.length,
        longestHeldMovingPoseMs, largestEngineFrameMs, frameP99Ms: durations[Math.floor((durations.length-1)*.99)],
        engineSamplesInClip: selected.length, seconds: (end - start) / 1e7, longestDeliveryGapMs,
        interruption: recordedCut && {...recordedCut, witnessedDeliveryGapMs: gapReceiptMs}};
}
