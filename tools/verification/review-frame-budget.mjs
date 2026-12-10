import {readFile, writeFile} from 'node:fs/promises';
import {resolve} from 'node:path';

const [seriesFile, output] = process.argv.slice(2);
if (!seriesFile || !output) throw new Error('Supply the match series JSON and the frame budget report');
const series = JSON.parse((await readFile(seriesFile, 'utf8')).replace(/^\uFEFF/, ''));
const budget = 1000 / 120;
const channels = ['engine_game_ms','engine_game_wait_ms','engine_render_ms','engine_render_wait_ms',
    'engine_rhi_ms','engine_swap_ms','latest_gpu_ms','hud_draw_ms','rig_prepare_ms','roster_draw_ms'];

function review(text) {
    const [header, ...lines] = text.trim().split(/\r?\n/);
    const columns = header.replace(/^\uFEFF/,'').split(',');
    const fields = ['game_frame_ms','foreground',...channels];
    const indexes = fields.map(key => columns.indexOf(key));
    if (indexes.includes(-1)) throw new Error('Missing frame timings');
    let elapsed = 0;
    const groups = new Map();
    const late = [];
    let greenFrames = 0, longestGreen = 0, currentGreen = 0;
    for (const line of lines) {
        const cells = line.split(',');
        const [ms, foreground,...times] = indexes.map(i => Number(cells[i]));
        if (foreground !== 1) throw new Error('Unfocused viewport in qualified match');
        elapsed += ms;
        if (ms <= budget) {
            ++greenFrames;
            currentGreen += ms;
            longestGreen = Math.max(longestGreen, currentGreen);
            continue;
        }
        currentGreen = 0;
        const breakdown = Object.fromEntries(channels.map((name,i) => [name,times[i]]));
        // These are co-sampled engine counters. GPU and render counters can refer to earlier submitted work.
        const layer = times[0] >= budget ? 'gameActive' : times[1] >= budget ? 'gameWaiting' : 'neitherGameCounterAlone';
        groups.set(layer, (groups.get(layer) ?? 0) + 1);
        late.push({elapsedSeconds:+(elapsed/1000).toFixed(3), frameMs:ms, ...breakdown});
    }
    const maximumWhenLate = Object.fromEntries(channels.map(name => [name,
        late.length ? Math.max(...late.map(row => row[name])) : null]));
    return {frames:lines.length,greenFrames,late:late.length,longestOnBudgetSeconds:+(longestGreen/1000).toFixed(3),
        maxMs:late.length ? Math.max(...late.map(row => row.frameMs)) : null,
        over16_67:late.filter(row => row.frameMs > 1000/60).length,
        counts:Object.fromEntries(groups), maximumWhenLate, lateFrames:late};
}

const routes = [];
for (const match of series) {
    if (!match.qualified) continue;
    const frameLog = await readFile(resolve(match.log, 'display.csv'),'utf8');
    const timings = review(frameLog);
    if (timings.frames !== match.frames || Math.abs(match.late - timings.late) > 1) {
        throw new Error('Frame rows disagree with qualified sample: '+match.route);
    }
    routes.push({route:match.route,...timings});
}
await writeFile(output,JSON.stringify(routes,null,2)+'\n');
console.table(routes.map(({route,frames,late,longestOnBudgetSeconds,over16_67}) => ({route,frames,late,longestOnBudgetSeconds,over16_67})));
