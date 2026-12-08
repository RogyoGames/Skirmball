import { readFile } from 'node:fs/promises';
import { pathToFileURL } from 'node:url';

export function readGamepadTrace(text) {
    const samples = [];
    let tick = 0;
    for (const line of text.split('\n')) {
        const snapshot = /Skirmball snapshot tick=(\d+)/.exec(line);
        if (snapshot) tick = Number(snapshot[1]);
        const match = /Skirmball gamepad seat=(\d+) seq=(\d+) ack=(\d+) stick=([-\d.]+),([-\d.]+) move=(-?\d+),(-?\d+) dash=(\d+)/.exec(line);
        if (!match) continue;
        const [seat, sequence, ack, x, y, moveX, moveY, dash] = match.slice(1).map(Number);
        samples.push({ seat, sequence, ack, tick, x, y, moveX, moveY, dash });
    }
    return samples;
}

export function checkVirtualGamepad(samples) {
    // The Windows PlayerInput axis profile maps (.75, .50) through its .25 dead zone.
    const expectedMove = s => Math.abs(s.x - 2/3) < .01 && Math.abs(s.y - 1/3) < .01 &&
        Math.abs(s.moveX - 85) <= 1 && Math.abs(s.moveY - 42) <= 1;
    const movement = samples.find(expectedMove);
    const dash = samples.find(s => s.dash === 1 && expectedMove(s));
    const neutral = samples.find(s => dash && s.sequence > dash.sequence && s.dash === 0 && !s.moveX && !s.moveY);
    const receipt = samples.find(s => neutral && s.ack >= neutral.sequence);
    if (!movement || !dash || !neutral || !receipt) return undefined;
    return { movement, dash, neutral, receipt };
}

export function checkNetworkActions(log, samples) {
    const basic = checkVirtualGamepad(samples);
    if (!basic) return undefined;
    const fire = /Skirmball gamepad seat=0 seq=(\d+)[^\n]*? held=(\d+) pressed=(\d+)/g;
    const trigger = [...log.matchAll(fire)].find(row => Number(row[1]) > basic.dash.sequence &&
        Number(row[1]) < basic.neutral.sequence && (Number(row[2]) & 16) && (Number(row[3]) & 16));
    if (!trigger) return undefined;
    const states = [...log.matchAll(/Skirmball observed action seat=0 tick=(\d+) receipt=(\d+) hp=(\d+) pose=(\d+) kit=\d+ lastShot=(\d+)/g)]
        .map(row => row.slice(1).map(Number));
    const dash = states.find(([,receipt,hp,pose]) => receipt >= basic.dash.sequence && hp > 0 && (pose & 1));
    const before = states.filter(([,receipt]) => receipt < Number(trigger[1])).at(-1);
    const shot = before && states.find(([,receipt,hp,,lastShot]) => receipt >= Number(trigger[1]) && hp > 0 && lastShot > before[4]);
    return dash && shot ? {...basic, dashTick:dash[0], fireSequence:Number(trigger[1]), weaponTick:shot[4]} : undefined;
}

if (process.argv[1] && import.meta.url === pathToFileURL(process.argv[1]).href) {
    const log = await readFile(process.argv[2], 'utf8');
    const evidence = checkVirtualGamepad(readGamepadTrace(log));
    if (!evidence || !/preparation gamepad key=Gamepad_DPad_Up/.test(log) ||
        !/preparation gamepad key=Gamepad_Special_Right/.test(log) ||
        !/Skirmball local kickoff size=4 watch=0/.test(log)) {
        throw new Error('Missing preparation, kickoff, movement, dash, release or receipt from the virtual controller.');
    }
    console.log(JSON.stringify(evidence));
}
