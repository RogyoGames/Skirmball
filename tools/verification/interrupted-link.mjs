import {readFile} from 'node:fs/promises';
import {setTimeout as delay} from 'node:timers/promises';

const commandProbe = /Skirmball probe seat=(\d+) sequence=(\d+) ack=(\d+) tick=(\d+)/g;

async function latest(path) {
    const log = await readFile(path, 'utf8');
    const sample = [...log.matchAll(commandProbe)].at(-1);
    if (!sample) throw new Error('Missing input sample in '+path);
    const [seat,sequence,ack,tick] = sample.slice(1).map(Number);
    return {seat,sequence,ack,tick};
}

export async function testInterruptedLink(route, logs) {
    const before = await Promise.all(logs.map(latest));
    route.interrupt(20_000);
    await delay(19_500);
    const during = await Promise.all(logs.map(latest));
    // The sample before the cut may precede the last datagram by up to one 120-command logging interval.
    if (during[0].ack - before[0].ack > 125 || during[0].sequence-before[0].sequence < 1024 ||
        during[1].ack-before[1].ack < 1000 || during[1].tick-before[1].tick < 1000) {
        throw new Error('The interrupted household or its live opponent did not exercise the intended outage '+JSON.stringify({before,during}));
    }
    const deadline = performance.now() + 12_000;
    do {
        const after = await Promise.all(logs.map(latest));
        if (after[0].ack - during[0].ack > 1024 && after[0].tick > during[0].tick + 1024) {
            return {milliseconds:20_000,before,during,after,discarded:route.interruptedDatagrams()};
        }
        await delay(250);
    } while (performance.now() < deadline);
    throw new Error('Referee did not resume the same seat after the 20 s outage '+JSON.stringify({before,during,last:await latest(logs[0]),discarded:route.interruptedDatagrams()}));
}
