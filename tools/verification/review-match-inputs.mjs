import {readFile, writeFile} from 'node:fs/promises';
import {resolve} from 'node:path';
import {pathToFileURL} from 'node:url';

function timeOf(line) {
    const m = /^\[(\d{4})\.(\d{2})\.(\d{2})-(\d{2})\.(\d{2})\.(\d{2}):(\d{3})\]/.exec(line);
    if (!m) throw new Error('Unrecognised engine timestamp');
    const [year, month, day, hour, minute, second, ms] = m.slice(1).map(Number);
    return Date.UTC(year, month - 1, day, hour, minute, second, ms);
}

export async function reviewMatchInputs(folder, visible = 7) {
    const lines = async index => (await readFile(resolve(folder, 'client-' + index + '.log'), 'utf8')).split(/\r?\n/);
    const display = await lines(visible);
    const finish = display.findIndex(line => line.includes('Skirmball display probe 1920x1080 frames='));
    const begin = display.slice(0, finish).findLast(line => line.includes('Skirmball display trace started'));
    if (finish < 0 || !begin) throw new Error('Missing completed foreground interval');
    const from = timeOf(begin), until = timeOf(display[finish]);
    const seconds = (until - from) / 1000;
    if (!(seconds > 0)) throw new Error('Empty foreground interval');
    const seats = [];
    const roster = new Set();
    for (let device = 0; device < 8; ++device) {
        const probes = [];
        const log = await lines(device);
        const detailed = log.some(line => line.includes('Skirmball input sample seat='));
        const stride = detailed ? 30 : 120;
        const pattern = detailed ? /Skirmball input sample seat=(\d+) seq=(\d+)/ :
            /Skirmball probe seat=(\d+) sequence=(\d+) ack=(\d+) tick=(\d+) clock=/;
        let seat;
        for (const line of log) {
            const match = pattern.exec(line);
            if (!match) continue;
            const previous = probes.at(-1);
            const observedSeat = Number(match[1]), sequence = Number(match[2]);
            if ((seat !== undefined && seat !== observedSeat) || (previous && sequence !== previous.sequence + stride)) {
                throw new Error('Discontinuous command history on device ' + device);
            }
            seat = observedSeat;
            probes.push({time:timeOf(line), sequence});
        }
        if (seat === undefined || roster.has(seat)) throw new Error('Missing or repeated seat on device ' + device);
        roster.add(seat);
        const before = probes.findLast(sample => sample.time < from);
        const inside = probes.filter(sample => sample.time >= from && sample.time <= until);
        // The unlogged prefix and suffix each contain fewer than one complete stride.
        const first = inside.at(0), last = inside.at(-1);
        const minimum = first && last ? last.sequence - first.sequence : 0;
        const maximum = first && last ? minimum + 2 * (stride - 1) : stride - 1;
        const points = [from, ...inside.map(sample => sample.time), until];
        const maxGap = Math.max(...points.slice(1).map((time, index) => time - points[index])) / 1000;
        seats.push({device, seat, commandsPerProbe:stride, probes:inside.length, lastProbeBefore:before?.sequence, minimumHz:+(minimum/seconds).toFixed(2),
            maximumHz:+(maximum/seconds).toFixed(2), longestWithoutAProbeSeconds:+maxGap.toFixed(3)});
    }
    const report = {seconds:+seconds.toFixed(3), seats, allWithinTenPercentOf60Hz:seats.every(seat => seat.minimumHz >= 54)};
    await writeFile(resolve(folder,'display-inputs.json'), JSON.stringify(report,null,2)+'\n');
    return report;
}

if (process.argv[1] && import.meta.url === pathToFileURL(resolve(process.argv[1])).href) {
    const [folder, visible = '7'] = process.argv.slice(2);
    if (!folder) throw new Error('Supply the recorded match folder');
    console.log(JSON.stringify(await reviewMatchInputs(folder, Number(visible))));
}
