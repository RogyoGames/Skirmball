import {readFile, writeFile} from 'node:fs/promises';
import {resolve} from 'node:path';

const [folder] = process.argv.slice(2);
if (!folder) throw new Error('Supply the recorded match folder');
const read = async file => (await readFile(resolve(folder,file),'utf8')).trim().split(/\r?\n/);
const [frameHeader,...rows] = await read('display.csv');
const columns = frameHeader.replace(/^\uFEFF/,'').split(',');
const timeIndex = columns.indexOf('hud_time_100ns');
if (timeIndex < 0 || !rows.length) throw new Error('Missing ground-truth HUD interval');
const hud = rows.map(row=>Number(row.split(',')[timeIndex]));
const first = hud[0], last = hud.at(-1);
const [clockHeader,...ticks] = await read('display-clocks.csv');
const schema = clockHeader.replace(/^\uFEFF/, '');
if (!['source,qpc_100ns,frame,slate_s','source,qpc_100ns,frame,slate_s,chart_s'].includes(schema)) throw new Error('Unknown clock record');
const clocks = new Map(['engine','histogram','before_present'].map(key => [key,[]]));
for (const line of ticks) {
    const [source,counter,frame,reported,chart] = line.split(',');
    const time = Number(counter);
    if (!clocks.has(source)) throw new Error('Unknown viewport clock '+source);
    if (time >= first && time <= last) clocks.get(source).push({time, frame:Number(frame), reported:Number(reported), chart:Number(chart)});
}

function distribution(events, reported=false) {
    const intervals = [];
    let skipped=0, repeated=0;
    for (let i=1;i<events.length;++i) {
        const previous=events[i-1], next=events[i];
        const interval=reported ? (next.reported-previous.reported)*1000 : (next.time-previous.time)/10000;
        const frameDelta=next.frame-previous.frame;
        if (frameDelta>1) skipped += frameDelta-1;
        if (frameDelta===0) ++repeated;
        intervals.push({ms:interval,elapsed:(next.time-first)/1e7,frameDelta});
    }
    const sorted=intervals.toSorted((a,b)=>a.ms-b.ms);
    const round=n=>+n.toFixed(3);
    return {intervals:sorted.length,spanSeconds:round((events.at(-1).time-events[0].time)/1e7),
        medianMs:round(sorted[Math.floor((sorted.length-1)*.5)].ms),p99Ms:round(sorted[Math.floor((sorted.length-1)*.99)].ms),
        maximumMs:round(sorted.at(-1).ms),over8_33:intervals.filter(s=>s.ms>1000/120).length,
        over16_67:intervals.filter(s=>s.ms>1000/60).length,skippedFrameIds:skipped,repeatedFrameIds:repeated,
        slowest:sorted.slice(-8).reverse().map(s=>({ms:round(s.ms),at:round(s.elapsed),frameDelta:s.frameDelta}))};
}

const report={};
for (const [source,events] of clocks) {
    if (events.length < 2 || last-first-(events.at(-1).time-events[0].time) > 5e6)
        throw new Error(source+' does not cover the focused capture');
    report[source] = distribution(events);
    if (source==='histogram') {
        report.histogramReportedTime = distribution(events,true);
        if (schema.endsWith(',chart_s')) report.displayedHistogramClock = distribution(events.map(event => ({...event,reported:event.chart})),true);
    }
}
report.hud = distribution(hud.map((time,i)=>({time,frame:i,reported:0})));
await writeFile(resolve(folder,'display-clocks.json'),JSON.stringify(report,null,2)+'\n');
console.table(Object.entries(report).map(([clock,r])=>({clock,intervals:r.intervals,late:r.over8_33,p99:r.p99Ms,max:r.maximumMs,skipped:r.skippedFrameIds})));
