import { connectLink, profiles } from './loopback-link.mjs';
import { spawn, execFileSync } from 'node:child_process';
import { mkdir, readFile, writeFile } from 'node:fs/promises';
import { resolve, dirname } from 'node:path';
import { setTimeout as delay } from 'node:timers/promises';

const [clientBinary, mode = 'windows-listen', linuxBinary, profile = 'clean', layout = 'auto'] = process.argv.slice(2);
if (!clientBinary || !['windows-listen', 'linux-dedicated'].includes(mode)) throw new Error('Supply the packaged client executable and host mode');

const teams = layout === 'auto' ? ['',''] : layout.split('/');
if (layout !== 'auto' && (teams.some(team => !/^[01]{1,4}$/.test(team)) || teams.join('').length > (mode === 'windows-listen' ? 7 : 8)))
    throw new Error('Use one team digit per local player and separate devices with /');
const link = profiles[profile];
if (!link) throw new Error('Unknown link profile');
const root = resolve(import.meta.dirname, '../..');
const output = resolve(root, 'local/validation', mode + '-' + profile + '-' + Date.now());
await mkdir(output, {recursive: true});
const exe = resolve(clientBinary);
const hostPort = 17777;
const children = [];
const links = [];
const address = mode === 'linux-dedicated'
    ? execFileSync('wsl.exe', ['-d','Ubuntu-26.04','--','hostname','-I'], {encoding:'utf8'}).trim().split(/\s+/)[0]
    : '127.0.0.1';
const seed = 7463;
const wslPath = path => '/mnt/' + path[0].toLowerCase() + path.slice(2).replaceAll('\\', '/');
const pidFile = resolve(output, 'server.pid');
const logText = path => readFile(path, 'utf8').catch(() => '');
function launch(command, args, cwd) {
    const child = spawn(command, args, {cwd, windowsHide: true, stdio: 'ignore'});
    children.push(child);
    child.on('error', error => console.error(error.message));
    return child;
}
async function waitFor(path, expression, seconds) {
    const deadline = Date.now() + seconds * 1000;
    do {
        if (expression.test(await logText(path))) return;
        await delay(250);
    } while (Date.now() < deadline);
    throw new Error('Expected ' + expression + ' in ' + path);
}
const common = ['-unattended','-nosound','-NoSplash','-NoCrashDialog','-NullRHI'];
const serverLog = resolve(output, 'server.log');
try {
    if (mode === 'windows-listen') {
        launch(exe, ['/Engine/Maps/Entry?listen?TeamSize=4', '-port='+hostPort, ...common, '-abslog='+serverLog], dirname(exe));
    } else {
        if (!linuxBinary) throw new Error('Supply the staged Ubuntu server executable');
        launch('wsl.exe', ['-d','Ubuntu-26.04','--','bash','-c',
            'echo "$$" > "$1"; shift; exec "$@"', '_', wslPath(pidFile), linuxBinary,
            '/Engine/Maps/Entry?TeamSize=4','-port='+hostPort,...common,'-abslog='+wslPath(serverLog)],root);
    }
    await waitFor(serverLog, /listening on port 17777/i, 45);
    const logs = [];
    for (let i=0; i<teams.length; ++i) {
        const route = await connectLink(address, hostPort, link, i, seed+i);
        links.push(route);
        const path = resolve(output,'client-'+i+'.log');
        logs.push(path);
        launch(exe, ['127.0.0.1:'+route.port+(teams[i] ? '?SkirmTeam='+teams[i][0] : ''),...common, '-SkirmballSeatProbe='+teams[i], '-SkirmballInputProbe', '-abslog='+path], dirname(exe));
    }
    await Promise.all(logs.map(path => waitFor(path, /Welcomed by server|Join succeeded|Join request/i, 40)));
    const clients = [];
    for (const [index, path] of logs.entries()) {
        const requested = teams[index].length || 1;
        const deadline = Date.now() + 60000;
        const pattern = /Skirmball probe seat=(\d+) sequence=(\d+) ack=(\d+) tick=(\d+)/g;
        let groups;
        do {
            groups = new Map();
            for (const entry of (await logText(path)).matchAll(pattern)) {
                const [seat, sequence, ack, tick] = entry.slice(1).map(Number);
                if (!groups.has(seat)) groups.set(seat, []);
                groups.get(seat).push([seat, sequence, ack, tick]);
            }
            if (groups.size === requested && [...groups.values()].every(samples => samples.length >= 3)) break;
            await delay(250);
        } while (Date.now() < deadline);
        if (groups.size !== requested || [...groups.values()].some(samples => samples.length < 3))
            throw new Error('Missing input probes for couch '+index+': '+JSON.stringify([...groups]));
        if (teams[index]) {
            const actualTeams = [...groups.keys()].map(seat => seat < 4 ? '0' : '1').sort().join('');
            if (actualTeams !== [...teams[index]].sort().join('')) throw new Error('Wrong teams for device '+index+': '+actualTeams);
        }
        for (const samples of groups.values()) {
            let lastAck = 0, lastTick = 0;
            for (const [seat, sequence, ack, tick] of samples) {
                if (ack <= lastAck || ack >= sequence || tick <= lastTick)
                    throw new Error('Invalid referee acknowledgement '+[seat, sequence, ack, tick]);
                lastAck = ack;
                lastTick = tick;
            }
            clients.push(samples);
        }
    }
    const host = await logText(serverLog);
    const seats = [...host.matchAll(/Skirmball assigned seat (\d+)/g)].map(v=>Number(v[1]));
    if (new Set(seats).size !== clients.length + (mode === 'windows-listen' ? 1 : 0)) throw new Error('Unexpected assigned seats '+seats);
    const result = {mode, profile, layout, seed, seats, clients, links: links.map(route => route.counts), logs: output};
    await writeFile(resolve(output, 'result.json'), JSON.stringify(result, null, 2));
    console.log(JSON.stringify(result));
} finally {
    for (const route of links) route.close();
    if (mode === 'linux-dedicated') {
        const pid = (await logText(pidFile)).trim();
        if (/^\d+$/.test(pid)) {
            const name = execFileSync('wsl.exe',['-d','Ubuntu-26.04','--','readlink','/proc/'+pid+'/exe'],{encoding:'utf8'}).trim();
            if (name === linuxBinary) execFileSync('wsl.exe',['-d','Ubuntu-26.04','--','kill','-TERM',pid]);
        }
    }
    for (const child of children.reverse()) if (child.exitCode === null) child.kill();
}
