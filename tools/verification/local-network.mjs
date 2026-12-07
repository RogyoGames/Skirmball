import { readGamepadTrace, checkVirtualGamepad } from './gamepad-trace.mjs';
import { testInterruptedLink } from './interrupted-link.mjs';
import { connectLink, profiles } from './loopback-link.mjs';
import { spawn, execFile, execFileSync } from 'node:child_process';
import { promisify } from 'node:util';
const execute = promisify(execFile);
import { mkdir, readFile, stat, writeFile } from 'node:fs/promises';
import { resolve, dirname } from 'node:path';
import { setTimeout as delay } from 'node:timers/promises';

const [clientBinary, mode = 'windows-listen', linuxBinary, profile = 'clean', layout = 'auto', expectation = 'play'] = process.argv.slice(2);
if (!clientBinary || !['windows-listen', 'linux-dedicated'].includes(mode)) throw new Error('Supply the packaged client executable and host mode');

if (!['play','verify-state','soak-state','verify-healing','verify-healing-events','verify-display','verify-display-late','verify-remote-menu','verify-gamepad','verify-preparation','verify-presents','verify-recovery','verify-motion','reject-version'].includes(expectation)) throw new Error('Unknown protocol expectation');
const teams = layout === 'auto' ? ['',''] : layout.split('/');
if (layout !== 'auto' && (teams.some(team => !/^[01]{1,4}$/.test(team)) || teams.join('').length > (mode === 'windows-listen' ? 7 : 8)))
    throw new Error('Use one team digit per local player and separate devices with /');
const recovery = expectation === 'verify-recovery';
if (recovery && (mode !== 'linux-dedicated' || profile !== 'clean' || teams.length !== 2 || teams.some(team=>team.length!==1)))
    throw new Error('Run link recovery on two single-seat devices over the clean proxy');
const motion = expectation === 'verify-motion';
const reviewWindowX = Number(process.env.SKIRMBALL_REVIEW_WINDOW_X ?? 160);
if (!Number.isSafeInteger(reviewWindowX)) throw new Error('Review window X must be a whole number');
const capturePresents = expectation === 'verify-presents';
const lateDisplay = expectation === 'verify-display-late';
const display = expectation === 'verify-display' || lateDisplay || capturePresents;
if (display && (mode !== 'linux-dedicated' || teams.length < 2)) throw new Error('Display test requires the dedicated server and independent devices');
const captureEvents = expectation === 'verify-healing-events';
const visual = captureEvents || expectation === 'verify-healing';
if ((visual || motion) && (mode !== 'linux-dedicated' || teams.length !== 2 || teams.some(team=>team.length !== 1) || !teams.includes('0')))
    throw new Error('The rendered healing check needs two independent single-seat clients and the Ubuntu referee');
const twoCameras = visual || motion;
const gamepad = expectation === 'verify-gamepad';
if (gamepad && (mode !== 'linux-dedicated' || layout !== '0/1')) throw new Error('Use two opposing clients for the gamepad check');
const remoteMenu = expectation === 'verify-remote-menu';
if (remoteMenu && (mode !== 'linux-dedicated' || layout !== '0/1')) throw new Error('Use two opposing clients for the connected-menu check');
const preparation = expectation === 'verify-preparation';
if (preparation && (mode !== 'linux-dedicated' || layout !== '0/1')) throw new Error('Use two opposing single-seat clients for the preparation check');
const teamSize = twoCameras ? 1 : preparation ? 2 : 4;
if (twoCameras && (!teams.includes('1') || !teams.includes('0'))) throw new Error('Use two opposing teams for this rendered scenario');
const inspectState = expectation === 'verify-state' || expectation === 'soak-state' || twoCameras || display || recovery || preparation || remoteMenu || gamepad;
const link = profiles[profile];
if (!link) throw new Error('Unknown link profile');
const root = resolve(import.meta.dirname, '../..');
const output = resolve(root, 'local/validation', mode + '-' + profile + '-' + Date.now());
await mkdir(output, {recursive: true});
const exe = resolve(clientBinary);
const hostPort = 17777;
const children = [];
const links = [];
const networkingMode = mode === 'linux-dedicated'
    ? execFileSync('wsl.exe', ['-d','Ubuntu-26.04','--exec','wslinfo','--networking-mode'], {encoding:'utf8'}).trim()
    : '';
const address = mode === 'linux-dedicated' && networkingMode !== 'mirrored'
    ? execFileSync('wsl.exe', ['-d','Ubuntu-26.04','--exec','hostname','-I'], {encoding:'utf8'}).trim().split(/\s+/)[0]
    : '127.0.0.1';
const seed = 7463;
const wslPath = path => '/mnt/' + path[0].toLowerCase() + path.slice(2).replaceAll('\\', '/');
const pidFile = resolve(output, 'server.pid');
const logText = path => readFile(path, 'utf8').catch(() => '');
function launch(command, args, cwd, showWindow = false) {
    const child = spawn(command, args, {cwd, windowsHide: !showWindow, stdio: 'ignore'});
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
const common = ['-unattended','-nosound','-NoSplash','-NoCrashDialog'];
const serverLog = resolve(output, 'server.log');
if (preparation) common.push('-SkirmballPreparationProbe');
if (inspectState) common.push('-SkirmballStateProbe');
if (visual) common.push('-SkirmballHealingReview');
if (motion) common.push('-SkirmballNetworkMotion');
const hostArgs = [...common,'-NullRHI'];
try {
    if (mode === 'windows-listen') {
        launch(exe, ['/Engine/Maps/Entry?listen?TeamSize=4', '-port='+hostPort, ...hostArgs, '-abslog='+serverLog], dirname(exe));
    } else {
        if (!linuxBinary) throw new Error('Supply the staged Ubuntu server executable');
        launch('wsl.exe', ['-d','Ubuntu-26.04','--exec','bash','-c',
            'echo "$$" > "$1"; shift; exec "$@"', '_', wslPath(pidFile), linuxBinary,
            '/Engine/Maps/Entry?TeamSize='+teamSize+(preparation ? '?AiLevels=000?FleetTargets=2,0,0,0,0,0,0,0,0' : ''),'-port='+hostPort,'-MULTIHOME='+address,'-SkirmballTickProbe',...hostArgs,'-abslog='+wslPath(serverLog)],root);
    }
    await waitFor(serverLog, /listening on port 17777/i, 45);
    const logs = [];
    let displayedPid;
    const launchOrder = teams.map((_,index)=>index);
    if (twoCameras || gamepad) launchOrder.sort((a,b)=>Number(teams[b])-Number(teams[a]));
    for (const i of launchOrder) {
        const route = await connectLink(address, hostPort, link, i, seed+i);
        links.push(route);
        const path = resolve(output,'client-'+i+'.log');
        logs[i] = path;
        const renderArgs = display && i === 0
            ? ['-windowed','-ResX=1920','-ResY=1080','-ForceRes', ...(capturePresents ? [] : ['-SkirmballDisplayProbe='+resolve(output,'display')])]
            : (remoteMenu || gamepad) && i === 0
            ? ['-windowed','-ResX=1280','-ResY=900','-ForceRes','-WinX='+reviewWindowX,'-WinY=75']
            : motion
            ? ['-windowed','-ResX=1920','-ResY=1080','-ForceRes','-SkirmballMotionReview='+resolve(output,'motion-'+i)]
            : visual
            ? ['-windowed','-ResX=1280','-ResY=720','-ForceRes','-SkirmballHealingCapture='+resolve(output,'healing-'+i)]
            : ['-NullRHI'];
        if (lateDisplay && i === 0) renderArgs.push('-SkirmballDisplayWarmup=60','-SkirmballDisplaySeconds=45','-SkirmballEngineFramesOnly');
        if (twoCameras && teams[i] === '1') renderArgs.push('-SkirmballOverview');
        const presented = (display || remoteMenu || gamepad) && i === 0;
        const clientArgs = presented ? common.filter(arg=>arg !== '-unattended') : common;
        const inputSource = gamepad && i === 0 ? ['-SkirmballVirtualPad=Network','-SkirmballGamepadTrace'] : ['-SkirmballInputProbe'];
        const client = launch(exe, ['127.0.0.1:'+route.port+(teams[i] ? '?SkirmTeam='+teams[i][0] : ''),...clientArgs, ...renderArgs, '-SkirmballSeatProbe='+teams[i], ...inputSource, '-abslog='+path], dirname(exe), presented);
        if (presented) displayedPid = client.pid;
        if (gamepad && i === 0) {
            await execute('python',['-B',resolve(root,'tools/verification/focus_gamepad_window.py'),String(displayedPid)], {windowsHide:true,timeout:30000});
        }
        if ((twoCameras || gamepad) && teams[i] === '1') await waitFor(path, /Skirmball probe seat=\d+ sequence=120 /, 60);
    }
    if (expectation === 'reject-version') {
        await waitFor(serverLog, /CheckVersion: Incompatible version.*bValidNetVersion: 0/i, 35);
        const host = await logText(serverLog);
        if (/Skirmball assigned seat/.test(host)) throw new Error('An incompatible client received a seat');
        const result = {mode,profile,expectation,rejected:true,logs:output};
        await writeFile(resolve(output,'result.json'),JSON.stringify(result,null,2));
        console.log(JSON.stringify(result));
    } else {
    await Promise.all(logs.map(path => waitFor(path, /Welcomed by server|Join succeeded|Join request/i, 40)));
    let remoteMenuResult;
    if (remoteMenu) {
        const {stdout} = await execute('python',['-B',resolve(root,'tools/verification/check_connected_menu.py'),String(displayedPid),output],
            {windowsHide:true,timeout:65000});
        remoteMenuResult = JSON.parse(stdout);
    }
    let interrupted;
    if (recovery) {
        await Promise.all(logs.map(path => waitFor(path, /Skirmball probe seat=\d+ sequence=240 /, 50)));
        interrupted = await testInterruptedLink(links[0],logs);
    }
    if (expectation === 'soak-state') {
        await Promise.all(logs.map(path => waitFor(path, /Skirmball probe seat=\d+ sequence=7200 /, 200)));
    }
    let osDisplay;
    if (capturePresents) {
        const csv = resolve(output,'presentmon.csv');
        await writeFile(resolve(output,'capture-target.json'),JSON.stringify({pid:displayedPid,exe,csv}));
        await execute('pwsh.exe',['-NoProfile','-File',resolve(root,'tools/verification/capture-presents.ps1'),
            '-GamePid',String(displayedPid),'-GamePath',exe,'-OutputCsv',csv],{windowsHide:true,timeout:300000});
        const measured = await execute('python',['-B',resolve(root,'tools/verification/check_presents.py'),output],{windowsHide:true});
        osDisplay = JSON.parse(measured.stdout);
    }
    let gamepadResult;
    const clients = [];
    for (const [index, path] of logs.entries()) {
        if (gamepad && index === 0) {
            const deadline = Date.now() + 45000;
            do {
                const samples = readGamepadTrace(await logText(path));
                gamepadResult = checkVirtualGamepad(samples);
                if (gamepadResult) {
                    if (gamepadResult.movement.seat !== 0 || !gamepadResult.receipt.tick) throw new Error('Unexpected gamepad owner or missing server tick');
                    clients.push(samples.filter(s => s.sequence % 120 === 0).map(s => [s.seat,s.sequence,s.ack,s.tick]));
                    break;
                }
                await delay(250);
            } while (Date.now() < deadline);
            if (!gamepadResult) throw new Error('The gamepad did not produce acknowledged movement, dash and release');
            continue;
        }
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
            const actualTeams = [...groups.keys()].map(seat => seat < teamSize ? '0' : '1').sort().join('');
            if (actualTeams !== [...teams[index]].sort().join('')) throw new Error('Wrong teams for device '+index+': '+actualTeams);
        }
        for (const samples of groups.values()) {
            let lastAck = 0, lastTick = 0;
            for (const [seat, sequence, ack, tick] of samples) {
                const duringCut = interrupted && index === 0 && sequence > interrupted.before[0].sequence && sequence < interrupted.after[0].sequence;
                if (ack >= sequence || ack < lastAck || tick < lastTick || (!duringCut && (ack === lastAck || tick === lastTick)))
                    throw new Error('Invalid referee acknowledgement '+[seat, sequence, ack, tick]);
                lastAck = ack;
                lastTick = tick;
            }
            clients.push(samples);
        }
    }
    let motionResult;
    if (motion) {
        const {stdout} = await execute('python',['-B',resolve(root,'tools/verification/movement/check_viewport.py'),'--network',output],
            {windowsHide:true,timeout:85000});
        motionResult = JSON.parse(stdout);
    }
    let displayResult;
    if (display && !capturePresents) {
        await waitFor(logs[0], /Skirmball display probe 1920x1080 frames=\d+ saved=1/, lateDisplay ? 145 : 65);
        const {stdout} = await execute('python',['-B',resolve(root,'tools/verification/check_display.py'),resolve(output,'display.csv')],{windowsHide:true});
        displayResult = {...JSON.parse(stdout), warmupSeconds: lateDisplay ? 60 : 0};
    }
    let healing;
    if (visual) {
        const args = ['-B',resolve(root,'tools/verification/check_healing.py'),output];
        if (captureEvents) {
            args.push('--events','--wait','90');
        } else {
            const deadline = Date.now()+60000;
            const captures = logs.map((_,i)=>resolve(output,'healing-'+i+'-3.png'));
            const exists = path => stat(path).then(file=>file.size>0).catch(()=>false);
            while (Date.now()<deadline && !(await Promise.all(captures.map(exists))).every(Boolean)) await delay(250);
        }
        const {stdout} = await execute('python',args,{windowsHide:true,timeout:105000});
        healing = JSON.parse(stdout);
    }
    let preparedFrames;
    if (preparation) {
        const expected = /Skirmball prepared frame tick=(\d+) home=2 robots=2 heavy=2 aqua2=-1472,395 coral2=1472,-395/g;
        preparedFrames = [];
        for (const path of [serverLog,...logs]) {
            const matches = [...(await logText(path)).matchAll(expected)];
            if (matches.length < 10) throw new Error('Expected two heavy robots and two inactive AI seats on '+path);
            preparedFrames.push(matches.length);
        }
    }
    const host = await logText(serverLog);
    const seats = [...host.matchAll(/Skirmball assigned seat (\d+)/g)].map(v=>Number(v[1]));
    if (new Set(seats).size !== clients.length + (mode === 'windows-listen' ? 1 : 0)) throw new Error('Unexpected assigned seats '+seats);
    const matchedSnapshots = [];
    const snapshotWindows = [];
    if (inspectState) {
        const snapshots = text => [...text.matchAll(/Skirmball snapshot tick=(\d+) digest=(\d+)/g)]
            .map(sample => [Number(sample[1]),sample[2]]);
        const digestByTick = new Map(snapshots(host));
        for (const [index,path] of logs.entries()) {
            const observed = snapshots(await logText(path));
            let matched = 0;
            let firstTick, lastTick;
            let previousObserved = -1;
            for (const [tick,digest] of observed) {
                if (tick < previousObserved) throw new Error('Referee clock stepped backwards on device '+index+' at tick '+tick);
                previousObserved = tick;
                if (!digestByTick.has(tick)) continue;
                if (digestByTick.get(tick) !== digest) throw new Error('Divergent match snapshot on device '+index+' at tick '+tick);
                firstTick ??= tick;
                lastTick = tick;
                ++matched;
            }
            if (matched < 10) throw new Error('Too few shared referee snapshots on device '+index+': '+matched);
            if (expectation === 'soak-state' && (lastTick-firstTick < 7000 || matched < 300))
                throw new Error('Insufficient referee coverage on device '+index);
            matchedSnapshots.push(matched);
            snapshotWindows.push([firstTick,lastTick]);
        }
    }
    let refereeProcess;
    let refereeTiming;
    if (mode === 'linux-dedicated') {
        const pid = (await logText(pidFile)).trim();
        if (!/^\d+$/.test(pid)) throw new Error('Missing Linux referee process identity');
        const meter = wslPath(resolve(root,'tools/verification/referee_process.py'));
        const {stdout} = await execute('wsl.exe', ['-d','Ubuntu-26.04','--exec','python3','-B',meter,pid,linuxBinary],
            {windowsHide:true,timeout:15000});
        refereeProcess = JSON.parse(stdout);
        const timing = /Skirmball referee timing tick=(\d+) rate=([\d.]+) frame_p50_ms=([\d.]+) frame_p99_ms=([\d.]+) frame_max_ms=([\d.]+) over20=(\d+) catchups=(\d+) rules_max_ms=([\d.]+)/g;
        refereeTiming = [...(await logText(serverLog)).matchAll(timing)].map(match=> {
            const [tick,rate,median,p99,max,over20,catchups,rulesMax]=match.slice(1).map(Number);
            return {tick,rate,median,p99,max,over20,catchups,rulesMax};
        });
        if (!refereeTiming.length) throw new Error('Missing native referee timing samples');
    }
    const result = {mode, profile, layout, seed, seats, clients, matchedSnapshots, snapshotWindows, preparedFrames, remoteMenuResult, gamepadResult, interrupted, healing, motionResult, displayResult, osDisplay, refereeProcess, refereeTiming, links: links.map(route => route.measure()), logs: output};
    await writeFile(resolve(output, 'result.json'), JSON.stringify(result, null, 2));
    console.log(JSON.stringify(result));
    }
} catch (error) {
    await writeFile(resolve(output,'failure.json'),JSON.stringify({
        mode,profile,layout,networkingMode,address,reason:error.message,links:links.map(route=>route.counts)
    },null,2));
    throw error;
} finally {
    for (const route of links) route.close();
    if (mode === 'linux-dedicated') {
        const pid = (await logText(pidFile)).trim();
        if (/^\d+$/.test(pid)) {
            const {stdout} = await execute('wsl.exe',['-d','Ubuntu-26.04','--exec','readlink','/proc/'+pid+'/exe'],
                {windowsHide:true}).catch(() => ({stdout:''}));
            if (stdout.trim() === linuxBinary) await execute('wsl.exe',['-d','Ubuntu-26.04','--exec','kill','-TERM',pid],{windowsHide:true});
        }
    }
    for (const child of children.reverse()) if (child.exitCode === null) child.kill();
}
