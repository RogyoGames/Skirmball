import {readFile, writeFile} from 'node:fs/promises';
import {resolve} from 'node:path';

const [folder] = process.argv.slice(2);
if (!folder) throw new Error('Supply the recorded match folder');
const csv = await readFile(resolve(folder, 'display-patients.csv'), 'utf8');
const [header, ...lines] = csv.trim().replace(/^\uFEFF/, '').split(/\r?\n/);
const columns = 'seat,knockout_tick,view_tick,phase,bin,scan,remote,carried,settled,body_drawn,painted_s,rig_crc';
if (header !== columns) throw new Error('Missing patient presentation columns');

const rescues = new Map();
for (const line of lines) {
    const [seat, knockout, tick, phase, bin, scan, remote, carried, settled, drawn, painted, crc] = line.split(',');
    if (remote !== '1' || phase !== 'delivery') continue;
    const id = seat + '/' + knockout;
    if (!rescues.has(id)) rescues.set(id, []);
    rescues.get(id).push({tick: Number(tick), bin: Number(bin), scan: Number(scan), carried: carried === '1',
        settled: settled === '1', drawn: drawn === '1', painted: Number(painted), crc});
}

const patients = [];
for (const [id, samples] of rescues) {
    const bins = new Set(samples.map(sample => sample.bin));
    const valid = samples.filter(sample => sample.drawn && sample.carried && !sample.settled && sample.painted >= 0);
    const invalidSamples = samples.length - valid.length;
    const first = samples[0], last = samples.at(-1);
    patients.push({id, bins: [...bins], invalidSamples, fullRange: [0,1,2,3,4,5].every(bin => bins.has(bin)),
        elapsedPoseSeconds: +(last.painted - first.painted).toFixed(4),
        distinctPaintedImages: new Set(samples.map(sample => sample.crc)).size,
        firstViewTick: first.tick, lastViewTick: last.tick});
}

const full = patients.filter(patient => patient.fullRange);
const verified = full.filter(patient => !patient.invalidSamples && patient.elapsedPoseSeconds > 0);
const result = {remoteDeliveries: patients.length, complete: full.length, verified: verified.length, patients};
await writeFile(resolve(folder, 'display-patients.json'), JSON.stringify(result, null, 2) + '\n');
console.log(JSON.stringify(result));
if (!verified.length || patients.some(patient => patient.invalidSamples) || full.length !== verified.length) process.exitCode = 1;
