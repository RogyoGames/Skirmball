import { readGamepadTrace, checkNetworkActions } from './gamepad-trace.mjs';
import { testInterruptedLink } from './interrupted-link.mjs';
import { interruptRecordedLink, inspectCapturedDisplay } from './captured-display.mjs';
import { inspectRemoteDisplay } from './remote-display.mjs';
import { openWslGameLoopback } from './wsl-game-loopback.mjs';
import { connectLink, profiles, simulatedPlayerLinks } from './loopback-link.mjs';
import { spawn, execFile, execFileSync } from 'node:child_process';
import { promisify } from 'node:util';
const execute = promisify(execFile);
import {constants as priority, setPriority} from 'node:os';
import { copyFile, mkdir, readFile, stat, writeFile } from 'node:fs/promises';
import { resolve, dirname } from 'node:path';
import { setTimeout as delay } from 'node:timers/promises';

const [clientBinary, mode = 'windows-listen', linuxBinary, profile = 'clean', layout = 'auto', expectation = 'play'] = process.argv.slice(2);
if (!clientBinary || !['windows-listen', 'linux-dedicated'].includes(mode)) throw new Error('Supply the packaged client executable and host mode');

if (!['play','play-eight','play-continuous','record-match','record-tactics','verify-state','soak-state','verify-healing','verify-healing-events','verify-display','verify-display-late','verify-remote-menu','verify-gamepad','verify-preparation','verify-presents','verify-recovery','verify-motion','verify-observer','reject-version'].includes(expectation)) throw new Error('Unknown protocol expectation');
const teams = layout === 'auto' ? ['',''] : layout.split('/');
if (layout !== 'auto' && (teams.some(team => !/^[01]{1,4}$/.test(team)) || teams.join('').length > (mode === 'windows-listen' ? 7 : 8)))
    throw new Error('Use one team digit per local player and separate devices with /');
const tacticalFilm = expectation === 'record-tactics';
const matchFilm = expectation === 'record-match' || tacticalFilm;
const filmLevel = Number(process.env.SKIRMBALL_FILM_ROBOTS ?? 2);
const filmSeconds = Number(process.env.SKIRMBALL_FILM_SECONDS ?? 240);
if (matchFilm && (mode !== 'linux-dedicated' || profile !== (tacticalFilm ? 'mixed' : 'pessimistic') || layout !== '0/0/0/0/1/1/1/1' ||
    ![1,2,3].includes(filmLevel) || !Number.isInteger(filmSeconds) || filmSeconds < 30 || filmSeconds > 295)) {
    throw new Error('Film an eight-seat match with its assigned network profile for 30–295 seconds with Low, Medium or High robots');
}
const continuousPractice = expectation === 'play-continuous';
const humanMatch = expectation === 'play-eight' || continuousPractice;
if (humanMatch && (mode !== 'linux-dedicated' || layout !== '0/0/0/0/1/1/1/1')) throw new Error('Use eight independent seats with the Ubuntu referee');
const recovery = expectation === 'verify-recovery';
if (recovery && (mode !== 'linux-dedicated' || profile !== 'clean' || teams.length !== 2 || teams.some(team=>team.length!==1)))
    throw new Error('Run link recovery on two single-seat devices over the clean proxy');
const observerOnly = expectation === 'verify-observer';
const motion = expectation === 'verify-motion' || observerOnly;
const reviewWindowX = Number(process.env.SKIRMBALL_REVIEW_WINDOW_X ?? 160);
if (!Number.isSafeInteger(reviewWindowX)) throw new Error('Review window X must be a whole number');
const capturePresents = expectation === 'verify-presents';
const recordVisual = process.env.SKIRMBALL_VISUAL_CLIP === '1' && (motion || expectation === 'verify-display');
const recordedGapMs = Number(process.env.SKIRMBALL_VISUAL_GAP_MS ?? 0);
if (!Number.isInteger(recordedGapMs) || recordedGapMs < 0 || recordedGapMs > 500 ||
    (recordedGapMs && (!recordVisual || !(expectation === 'verify-display' && profile === 'pessimistic' ||
        observerOnly && profile === 'pessimistic-duel')))) {
    throw new Error('A recorded downstream interruption requires a pessimistic match or observer clip and a duration of at most 500 ms');
}
const captureOrbitOnly = observerOnly && recordedGapMs > 0;
const lateDisplay = expectation === 'verify-display-late';
const displayDevice = humanMatch ? 7 : Number(process.env.SKIRMBALL_DISPLAY_DEVICE ?? 0);
if (!Number.isInteger(displayDevice) || displayDevice < 0 || displayDevice >= teams.length) throw new Error('Invalid display device');
const display = matchFilm || expectation === 'verify-display' || lateDisplay || capturePresents;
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
const link = tacticalFilm ? simulatedPlayerLinks[0] : profiles[profile];
if (!link) throw new Error('Unknown link profile');
const root = resolve(import.meta.dirname, '../..');
const output = resolve(root, 'local/validation', mode + '-' + profile + '-' + Date.now());
await mkdir(output, {recursive: true});
const exe = resolve(clientBinary);
const hostPort = tacticalFilm ? 17778 : 17777;
const children = [];
const links = [];
const networkingMode = mode === 'linux-dedicated'
    ? execFileSync('wsl.exe', ['-d','Ubuntu-26.04','--exec','wslinfo','--networking-mode'], {encoding:'utf8'}).trim()
    : '';
const nativeAddress = mode === 'linux-dedicated' && !['none','mirrored'].includes(networkingMode)
    ? execFileSync('wsl.exe', ['-d','Ubuntu-26.04','--exec','hostname','-I'], {encoding:'utf8'}).trim().split(/\s+/)[0]
    : '127.0.0.1';
const useBridge = mode === 'linux-dedicated' && (networkingMode === 'none' || !nativeAddress || process.env.SKIRMBALL_WSL_LOOPBACK === '1');
const address = useBridge ? '127.0.0.1' : nativeAddress;
let bridge;
async function closeLinks() {
    for (const route of links.splice(0)) route?.close();
    const active = bridge;
    bridge = undefined;
    if (active) await active.close();
}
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
const passingDrill = display && (profile === 'pessimistic' || tacticalFilm);
const archivedServerLog = resolve(output, 'server.log');
let serverLog = archivedServerLog;
let linuxLog = wslPath(archivedServerLog);
let nativeLogDir;
if (preparation) common.push('-SkirmballPreparationProbe');
if (inspectState) common.push('-SkirmballStateProbe');
if (visual) common.push('-SkirmballHealingReview');
if (motion) common.push('-SkirmballNetworkMotion');
const hostArgs = [...common,'-NullRHI'];
if (passingDrill || observerOnly) hostArgs.push('-SkirmballViewReference');
if (passingDrill) hostArgs.push('-physicalcorelimit=2','-logicalcorelimit=2');
try {
    if (mode === 'windows-listen') {
        launch(exe, ['/Engine/Maps/Entry?listen?TeamSize=4', '-port='+hostPort, ...hostArgs, '-abslog='+serverLog], dirname(exe));
    } else {
        if (!linuxBinary) throw new Error('Supply the staged Ubuntu server executable');
        if (passingDrill) {
            const created = await execute('wsl.exe', ['-d','Ubuntu-26.04','--exec','mktemp','-d','/tmp/skirmball-view-XXXXXXXX']);
            nativeLogDir = created.stdout.trim();
            if (!/^\/tmp\/skirmball-view-[a-zA-Z0-9]+$/.test(nativeLogDir)) throw new Error('Invalid referee trace directory');
            linuxLog = nativeLogDir+'/server.log';
            serverLog = '//wsl.localhost/Ubuntu-26.04'+linuxLog;
            setPriority(0, priority.priority.PRIORITY_ABOVE_NORMAL);
        }
        launch('wsl.exe', ['-d','Ubuntu-26.04','--exec','bash','-c',
            'echo "$$" > "$1"; shift; exec "$@"', '_', wslPath(pidFile), linuxBinary,
            '/Engine/Maps/Entry?TeamSize='+teamSize+(continuousPractice ? '?EndlessPractice?AiLevels=002' : matchFilm ? '?AiLevels=00'+filmLevel : preparation ? '?AiLevels=000?FleetTargets=2,0,0,0,0,0,0,0,0' : (observerOnly || gamepad) ? '?AiLevels=000?FleetTargets=0,0,0,0,0,0,0,0,0' : (passingDrill || humanMatch) ? '?AiLevels=001?FleetTargets=0,0,0,0,0,1,0,0,1' : ''),'-port='+hostPort,'-MULTIHOME='+address,'-SkirmballTickProbe',...hostArgs,'-abslog='+linuxLog],root);
    }
    await waitFor(serverLog, new RegExp(`listening on port ${hostPort}\\b`, 'i'), 45);
    if (useBridge) bridge = await openWslGameLoopback(wslPath(resolve(root,'tools/verification/wsl_game_loopback.py')),hostPort);
    const transport = bridge?.measurements ?? {transport:'direct-udp'};
    const logs = [];
    let displayedPid, humanClient, reviewPid, filmCapture;
    const launchOrder = teams.map((_,index)=>index);
    if (passingDrill) {
        const rank = index => index === displayDevice ? (matchFilm ? -1 : 1) : 0;
        launchOrder.sort((a,b)=>rank(a)-rank(b));
    }
    if (twoCameras || gamepad) launchOrder.sort((a,b)=>Number(teams[b])-Number(teams[a]));
    for (const i of launchOrder) {
        if (matchFilm && i === launchOrder.at(-1)) {
            await execute('python',['-B',resolve(root,'tools/verification/focus_gamepad_window.py'),String(displayedPid)], {windowsHide:true,timeout:30000});
            await writeFile(resolve(output,'start-match-film'),'');
        }
        const deviceLink = tacticalFilm ? simulatedPlayerLinks[i] : continuousPractice && i === displayDevice ? profiles.clean : link;
        const route = await connectLink(address, hostPort, deviceLink, i, seed+i, bridge);
        links[i] = route;
        const path = resolve(output,'client-'+i+'.log');
        logs[i] = path;
        const renderArgs = matchFilm && i === displayDevice
            ? ['-windowed',tacticalFilm ? '-ResX=1280' : '-ResX=1600',tacticalFilm ? '-ResY=720' : '-ResY=900','-ForceRes','-SkirmballDisplayProbe='+resolve(output,'display'),
                '-SkirmballDisplayWarmup=0','-SkirmballDisplaySeconds='+(filmSeconds+4)]
            : humanMatch && i === displayDevice
            ? ['-windowed','-ResX=1600','-ResY=900','-ForceRes','-WinX='+reviewWindowX,'-WinY=75']
            : display && i === displayDevice
            ? ['-windowed','-ResX=1920','-ResY=1080','-ForceRes', ...(capturePresents ? [] : ['-SkirmballDisplayProbe='+resolve(output,'display')])]
            : (remoteMenu || gamepad) && i === 0
            ? ['-windowed','-ResX=1280','-ResY=900','-ForceRes','-WinX='+reviewWindowX,'-WinY=75']
            : observerOnly && teams[i] === '0' ? ['-NullRHI','-ExecCmds=t.MaxFPS 60','-physicalcorelimit=1','-logicalcorelimit=2']
            : motion
            ? ['-windowed','-ResX=1920','-ResY=1080','-ForceRes', ...(captureOrbitOnly ? [] : ['-SkirmballMotionReview='+resolve(output,'motion-'+i)])]
            : visual
            ? ['-windowed','-ResX=1280','-ResY=720','-ForceRes','-SkirmballHealingCapture='+resolve(output,'healing-'+i)]
            : ['-NullRHI'];
        if (lateDisplay && i === displayDevice) renderArgs.push('-SkirmballDisplayWarmup=60','-SkirmballDisplaySeconds=45','-SkirmballEngineFramesOnly');
        if (observerOnly && teams[i] === '1') renderArgs.push('-SkirmballDisplayWarmup=8','-SkirmballDisplaySeconds=20','-SkirmballDisplayProbe='+resolve(output,'orbit'));
        if (twoCameras && teams[i] === '1') {
            renderArgs.push('-SkirmballOverview');
            if (recordVisual) renderArgs.push('-WinX='+reviewWindowX,'-WinY=75');
        }
        if (passingDrill) {
            if (i === displayDevice) renderArgs.push(...(matchFilm ? [] : ['-SkirmballDisplayWarmup=10','-SkirmballCaptureImage']),'-WinX='+reviewWindowX,'-WinY=75');
            else renderArgs.push('-ExecCmds=t.MaxFPS 60','-physicalcorelimit=1','-logicalcorelimit=2');
            renderArgs.push('-SkirmballPracticeBot',tacticalFilm ? '-SkirmballSimulatedPlayer' : '-SkirmballPassingDrill');
            if (tacticalFilm) renderArgs.push('-NoGamepad');
        }
        if (humanMatch && i !== displayDevice) renderArgs.push('-SkirmballPracticeBot','-SkirmballPracticeStartSeat=7','-NoGamepad','-ExecCmds=t.MaxFPS 60','-physicalcorelimit=1','-logicalcorelimit=2');
        if (continuousPractice && i !== displayDevice) renderArgs.push('-SkirmballTeamTactics');
        const presented = ((display || humanMatch) && i === displayDevice) || ((remoteMenu || gamepad) && i === 0)
            || (recordVisual && motion && teams[i] === '1');
        const clientArgs = presented ? common.filter(arg=>arg !== '-unattended' && !((humanMatch || matchFilm) && arg === '-nosound')) : common;
        const inputSource = tacticalFilm ? [] : humanMatch ? (presented ? ['-SkirmballGamepadTrace'] : []) : gamepad && i === 0 ? ['-SkirmballVirtualPad=Network','-SkirmballGamepadTrace'] : ['-SkirmballInputProbe'];
        const client = launch(exe, ['127.0.0.1:'+route.port+(teams[i] ? '?SkirmTeam='+teams[i][0] : ''),...clientArgs, ...renderArgs, '-SkirmballSeatProbe='+teams[i], ...inputSource, '-abslog='+path], dirname(exe), presented);
        if (recordVisual && (motion ? teams[i] === '1' : i === displayDevice)) reviewPid = client.pid;
        if (humanMatch && presented) humanClient = client;
        if (passingDrill || humanMatch) {
            if (!client.pid) throw new Error('Could not launch client '+i);
            await waitFor(path, /Welcomed by server|Join succeeded/i, 75);
            if (!presented) setPriority(client.pid, priority.priority.PRIORITY_BELOW_NORMAL);
        }
        if (matchFilm && presented) {
            const worker = execute('python',['-B',resolve(root,'tools/verification/movement/record_match.py'),String(client.pid),output,String(filmSeconds),path],
                {windowsHide:true,timeout:(filmSeconds+115)*1000,
                 env:{...process.env,PYTHONPATH:[resolve(root,'local/toolchains/visual-review-python'),process.env.PYTHONPATH].filter(Boolean).join(';')}});
            filmCapture = worker.then(() => null, error => error);
            const deadline = Date.now()+60000;
            while (!await stat(resolve(output,'camera-ready')).catch(()=>false)) {
                if (Date.now() > deadline) throw new Error('The review camera could not arm');
                const issue = await Promise.race([filmCapture,delay(150)]);
                if (issue instanceof Error) throw issue;
            }
        }
        if (presented) displayedPid = client.pid;
        if (gamepad && i === 0) {
            await waitFor(path, /Skirmball gamepad seat=0 /, 45);
            await execute('python',['-B',resolve(root,'tools/verification/focus_gamepad_window.py'),String(displayedPid)], {windowsHide:true,timeout:30000});
        }
        if ((twoCameras || gamepad) && teams[i] === '1') await waitFor(path, /Skirmball probe seat=\d+ sequence=120 /, 60);
    }
    if (matchFilm) {
        const problem = await filmCapture;
        if (problem) throw problem;
        await waitFor(logs[displayDevice], /Skirmball display probe .* saved=1/, filmSeconds+35);
        const camera = JSON.parse(await readFile(resolve(output,'camera.json'),'utf8'));
        const host = await readFile(serverLog,'utf8');
        const seats = [...host.matchAll(/Skirmball assigned seat (\d+)/g)].map(row => Number(row[1]));
        if (new Set(seats).size !== 8) throw new Error('Incomplete recorded match');
        const result = {mode,profile,layout,seed,seats,displayDevice,robotLevel:filmLevel,fleet:'standard',
            camera,networkingMode,transport,links:links.map(route=>route.measure()),logs:output,
            ...(tacticalFilm ? {control:'team-tactics-input-only', reactionTicksBySeat:Array.from({length:seats.length},(_,seat)=>8+(seat*5)%7), linkProfiles:simulatedPlayerLinks} : {})};
        await writeFile(resolve(output,'result.json'),JSON.stringify(result,null,2));
        console.log(JSON.stringify(result));
    } else if (humanMatch) {
        await waitFor(serverLog, /Skirmball assigned seat 7\b/, 30);
        const seatIds = [...(await logText(serverLog)).matchAll(/Skirmball assigned seat (\d+)/g)].map(row => Number(row[1]));
        if (new Set(seatIds).size !== 8 || !humanClient?.pid) throw new Error('The eight-seat match is incomplete');
        const ready = {seats:seatIds, humanSeat:7, humanPid:humanClient.pid, profile, ...(continuousPractice ? {endless:true,humanLink:"clean",challengerAI:"high",robotFleet:"standard",robotAI:"medium"} : {}), networkingMode, transport, logs:output};
        await writeFile(resolve(output,'ready.json'), JSON.stringify(ready,null,2));
        console.log(JSON.stringify(ready));
        let stopped = false;
        const stop = () => { stopped = true; };
        process.on('SIGINT', stop);
        try {
            while (!stopped && humanClient.exitCode === null && !await stat(resolve(output,'stop')).catch(()=>false)) await delay(500);
        } finally { process.off('SIGINT',stop); }
        const result = {...ready,seed,links:links.map(route=>route.measure())};
        await writeFile(resolve(output,'result.json'),JSON.stringify(result,null,2));
    } else if (expectation === 'reject-version') {
        await waitFor(serverLog, /CheckVersion: Incompatible version.*bValidNetVersion: 0/i, 35);
        const host = await logText(serverLog);
        if (/Skirmball assigned seat/.test(host)) throw new Error('An incompatible client received a seat');
        const result = {mode,profile,expectation,rejected:true,logs:output};
        await writeFile(resolve(output,'result.json'),JSON.stringify(result,null,2));
        console.log(JSON.stringify(result));
    } else {
    await Promise.all(logs.map(path => waitFor(path, /Welcomed by server|Join succeeded|Join request/i, 40)));
    let visualRecording, recordedGap;
    if (recordVisual) {
        const ownerIndex = motion ? teams.indexOf('0') : displayDevice;
        const recordedDevice = motion ? teams.indexOf('1') : displayDevice;
        const script = resolve(root,'tools/verification/movement/record_visual_motion.py');
        const prefix = resolve(output,'visual-motion'), startFile = resolve(output,'start-capture');
        const capture = execute('python',['-B',script,String(reviewPid),prefix,'--capture','--wait-for',startFile,
            ...(motion ? ['--orbit'] : [])], {windowsHide:true,timeout:110000});
        const signal = async () => {
            if (observerOnly && recordedGapMs) await waitFor(logs[recordedDevice], /Skirmball display trace started/, 60);
            else await waitFor(logs[ownerIndex], motion ? /Skirmball probe seat=0 sequence=240 / : /Skirmball display trace started|Skirmball practice seat=\d+ seq=900 /, 60);
            await writeFile(startFile,'');
            if (recordedGapMs) {
                recordedGap = await interruptRecordedLink(output, links[recordedDevice], recordedGapMs);
                await writeFile(resolve(output,'interruption.json'),JSON.stringify({device:recordedDevice, ...recordedGap},null,2));
            }
        };
        await Promise.all([capture, signal()]);

    }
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
                const controllerLog = await logText(path);
                const samples = readGamepadTrace(controllerLog);
                gamepadResult = checkNetworkActions(controllerLog,samples);
                if (gamepadResult) {
                    if (gamepadResult.movement.seat !== 0 || !gamepadResult.receipt.tick) throw new Error('Unexpected gamepad owner or missing server tick');
                    clients.push(samples.filter(s => s.sequence % 120 === 0).map(s => [s.seat,s.sequence,s.ack,s.tick]));
                    break;
                }
                await delay(250);
            } while (Date.now() < deadline);
            if (!gamepadResult) throw new Error('The gamepad did not produce acknowledged movement, a referee dash and a weapon shot');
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
        if (!captureOrbitOnly) {
            const {stdout} = await execute('python',['-B',resolve(root,'tools/verification/movement/check_viewport.py'), ...(observerOnly ? ['--observer',String(teams.indexOf('1'))] : ['--network']),output],
                {windowsHide:true,timeout:85000});
            motionResult = JSON.parse(stdout);
        }
        if (recordVisual) {
            if (observerOnly) await waitFor(logs[teams.indexOf('1')], /Skirmball display probe 1920x1080 frames=\d+ saved=1/, 50);
            const clip = await execute('python',['-B',resolve(root,'tools/verification/movement/record_visual_motion.py'),
                '0',resolve(output,'visual-motion'),'--encode'],{windowsHide:true,timeout:45000});
            visualRecording = JSON.parse(clip.stdout);
        }
        if (observerOnly && !recordVisual) await waitFor(logs[teams.indexOf('1')], /Skirmball display probe 1920x1080 frames=\d+ saved=1/, 50);
        if (captureOrbitOnly) {
            visualRecording.gameWindow = await inspectCapturedDisplay(output, recordedGap, 'orbit.csv');
            visualRecording.remote = await inspectRemoteDisplay(resolve(output, 'orbit.csv'), serverLog, false);
        }
    }
    let displayResult;
    if (display && !capturePresents) {
        await waitFor(logs[displayDevice], /Skirmball display probe 1920x1080 frames=\d+ saved=1/, lateDisplay ? 145 : 95);
        const {stdout} = await execute('python',['-B',resolve(root,'tools/verification/check_display.py'),resolve(output,'display.csv')],{windowsHide:true});
        displayResult = {...JSON.parse(stdout), displayDevice, warmupSeconds: lateDisplay ? 60 : profile === 'pessimistic' ? 10 : 0};
        if (profile === 'pessimistic') displayResult.remote = await inspectRemoteDisplay(resolve(output, 'display.csv'), serverLog);
        if (recordVisual) {
            const clip = await execute('python',['-B',resolve(root,'tools/verification/movement/record_visual_motion.py'),
                '0',resolve(output,'visual-motion'),'--encode'],{windowsHide:true,timeout:45000});
            visualRecording = {...JSON.parse(clip.stdout),gameWindow:await inspectCapturedDisplay(output,recordedGap)};
        }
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
            if (passingDrill) {
                const practice = [...(await logText(path)).matchAll(/Skirmball practice seat=(\d+) seq=(\d+) ack=(\d+) tick=(\d+) active=(\d+) move=(-?\d+),(-?\d+) robots=(-?\d+) score=(\d+)-(\d+)/g)];
                if (!practice.length || practice.some(row => Number(row[8]) < 0 || Number(row[8]) > 2 || Number(row[9]) > 3 || Number(row[10]) > 3)) {
                    throw new Error('Invalid practice roster, score or fleet on device '+index);
                }
            }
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
    const result = {mode, profile, layout, networkingMode, transport, seed, seats, clients, matchedSnapshots, snapshotWindows, preparedFrames, remoteMenuResult, gamepadResult, interrupted, healing, visualRecording, motionResult, displayResult, osDisplay, refereeProcess, refereeTiming, links: links.map(route => route.measure()), logs: output};
    await closeLinks();
    await writeFile(resolve(output, 'result.json'), JSON.stringify(result, null, 2));
    console.log(JSON.stringify(result));
    }
} catch (error) {
    await writeFile(resolve(output,'failure.json'),JSON.stringify({
        mode,profile,layout,networkingMode,address,reason:error.message,links:links.map(route=>route.counts)
    },null,2));
    throw error;
} finally {
    const cleanupError = await closeLinks().then(()=>undefined,error=>error);
    if (mode === 'linux-dedicated') {
        const pid = (await logText(pidFile)).trim();
        if (/^\d+$/.test(pid)) {
            const {stdout} = await execute('wsl.exe',['-d','Ubuntu-26.04','--exec','readlink','/proc/'+pid+'/exe'],
                {windowsHide:true}).catch(() => ({stdout:''}));
            if (stdout.trim() === linuxBinary) await execute('wsl.exe',['-d','Ubuntu-26.04','--exec','kill','-TERM',pid],{windowsHide:true});
        }
    }
    for (const child of children.reverse()) if (child.exitCode === null) child.kill();
    if (nativeLogDir && await stat(serverLog).catch(()=>null)) {
        await copyFile(serverLog, archivedServerLog);
        await execute('wsl.exe', ['-d','Ubuntu-26.04','--exec','rm','--',linuxLog]);
        await execute('wsl.exe', ['-d','Ubuntu-26.04','--exec','rmdir','--',nativeLogDir]);
    }
    if (cleanupError) throw cleanupError;
}
