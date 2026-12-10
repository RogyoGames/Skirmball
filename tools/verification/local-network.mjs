import { readGamepadTrace, checkNetworkActions } from './gamepad-trace.mjs';
import { testInterruptedLink } from './interrupted-link.mjs';
import { interruptRecordedLink, inspectCapturedDisplay } from './captured-display.mjs';
import {reviewMatchSituations} from './review-match-situations.mjs';
import {reviewMatchInputs} from './review-match-inputs.mjs';
import {reviewMatchAudio} from './review-match-audio.mjs';
import {reviewFrameDelivery} from './review-frame-delivery.mjs';
import {compareProjectileTravel, readProjectileAuthority} from './review-projectile-motion.mjs';
import {compareRobotAuthority, inspectCourtMotion} from './court-motion.mjs';
import {reviewOwnerInput} from './review-owner-input.mjs';
import { inspectRemoteDisplay } from './remote-display.mjs';
import { openWslGameLoopback } from './wsl-game-loopback.mjs';
import {describeRoute, eightPlayerRoutes, matchConditions} from './match-conditions.mjs';
import { connectLink, profiles, simulatedPlayerLinks } from './loopback-link.mjs';
import { spawn, execFile, execFileSync } from 'node:child_process';
import {reviewRefereeInput} from './review-referee-input.mjs';
import { promisify } from 'node:util';
const execute = promisify(execFile);
import {constants as priority, setPriority} from 'node:os';
import { copyFile, mkdir, readFile, stat, writeFile } from 'node:fs/promises';
import { resolve, dirname } from 'node:path';
import { setTimeout as delay } from 'node:timers/promises';

const [clientBinary, mode = 'windows-listen', linuxBinary, profile = 'clean', layout = 'auto', expectation = 'play'] = process.argv.slice(2);
if (!clientBinary || !['windows-listen', 'linux-dedicated'].includes(mode)) throw new Error('Supply the packaged client executable and host mode');

if (!['play','play-eight','play-continuous','record-match','record-tactics','verify-state','verify-lockers','verify-locker-display','verify-ordnance','soak-state','verify-healing','verify-healing-events','verify-display','verify-matchplay','verify-display-late','verify-remote-menu','verify-remote-result','verify-gamepad','verify-preparation','verify-presents','verify-recovery','verify-motion','verify-observer','reject-version'].includes(expectation)) throw new Error('Unknown protocol expectation');
const teams = layout === 'auto' ? ['',''] : layout.split('/');
if (layout !== 'auto' && (teams.some(team => !/^[01]{1,4}$/.test(team)) || teams.join('').length > (mode === 'windows-listen' ? 7 : 8)))
    throw new Error('Use one team digit per local player and separate devices with /');
const ordnance = expectation === 'verify-ordnance';
if (ordnance && (mode !== 'linux-dedicated' || layout !== '0/1')) throw new Error('Ordnance review needs two opposing devices');
const lockerDisplay = expectation === 'verify-locker-display';
const lockerReview = expectation === 'verify-lockers' || lockerDisplay;
if (lockerReview && (mode !== 'linux-dedicated' || [...teams.join('')].sort().join('') !== '00001111'))
    throw new Error('Locker verification needs all four seats on each team connected to the Ubuntu referee');
const matchplay = expectation === 'verify-matchplay';
const requestedGaps = process.env.SKIRMBALL_MATCH_DOWNLINK_GAPS_MS;
const matchGaps = requestedGaps === undefined ? [] : requestedGaps.split(',').map(Number);
if (matchGaps.length && (!matchplay || matchGaps.length > 6 || matchGaps.some(ms => !Number.isInteger(ms) || ms < 50 || ms > 500))) {
    throw new Error('Use one to six downstream interruptions of 50–500 ms during a measured eight-player match');
}
// The seven invisible input clients retain 60 commands/s at this rate on the shared lab PC.
const headlessTickHz = Number(process.env.SKIRMBALL_HEADLESS_TICK_HZ ?? 75);
const reservedHostCores = Number(process.env.SKIRMBALL_RESERVE_HOST_CORES ?? 0);
if (!Number.isInteger(reservedHostCores) || reservedHostCores < 0 || (reservedHostCores && (!matchplay || process.platform !== 'win32'))) {
    throw new Error('Physical core reservation applies to a measured Windows eight-player match');
}
const clientAffinities = [];
const headlessTimerPolicy = process.env.SKIRMBALL_HEADLESS_TIMER ?? (matchplay ? 'honor' : 'system');
const headlessScheduling = process.env.SKIRMBALL_HEADLESS_SCHEDULING ?? (matchplay ? 'above-normal' : 'normal');
if (!['normal','above-normal'].includes(headlessScheduling)) throw new Error('Choose normal or above-normal scheduling for the windowless clients');
if (!['system','honor'].includes(headlessTimerPolicy)) throw new Error('Choose system or honor for the windowless client timer policy');
if (!Number.isInteger(headlessTickHz) || headlessTickHz < 60 || headlessTickHz > 240) throw new Error('Choose a windowless client tick rate between 60 and 240');
const exercise = process.env.SKIRMBALL_MATCH_EXERCISE ?? 'match';
if (matchplay && !['match','relay','recovery'].includes(exercise)) throw new Error('Choose match, relay or recovery');
const warmupSeconds = matchplay && exercise !== 'match' ? 2 : 10;
// Give both human-input tacklers time to meet. The referee still simulates the barricade and ambulance.
const recoveryFleet = matchplay && exercise === 'recovery' ? '?FleetTargets=0,0,0,0,0,1,0,0,1' : '';
const tacticalFilm = expectation === 'record-tactics';
const matchFilm = expectation === 'record-match' || tacticalFilm;
const filmLevel = Number(process.env.SKIRMBALL_FILM_ROBOTS ?? 2);
const filmSeconds = Number(process.env.SKIRMBALL_FILM_SECONDS ?? 240);
if (matchFilm && (mode !== 'linux-dedicated' || profile !== (tacticalFilm ? 'mixed' : 'pessimistic') || layout !== '0/0/0/0/1/1/1/1' ||
    ![1,2,3].includes(filmLevel) || !Number.isInteger(filmSeconds) || filmSeconds < 30 || filmSeconds > 295)) {
    throw new Error('Film an eight-seat match with its assigned network profile for 30–295 seconds with Low, Medium or High robots');
}
const playSeconds = Number(process.env.SKIRMBALL_MATCH_SECONDS ?? 120);
const sceneOverride = process.env.SKIRMBALL_COMPARE_WORLD_SCENE;
if (sceneOverride !== undefined && !['0','1'].includes(sceneOverride)) throw new Error('Choose world rendering 0 or 1');
const compareWorldScene = sceneOverride !== '0';
const canvasScene = process.env.SKIRMBALL_CANVAS_SCENE;
if (canvasScene !== undefined && !['0','1'].includes(canvasScene)) throw new Error('Choose Canvas scene 0 or 1');
if (canvasScene === '1' && !compareWorldScene) throw new Error('The Canvas scene comparison requires the normal viewport lifecycle');
const backgroundOverride = process.env.SKIRMBALL_UNLIT_WORLD;
if (backgroundOverride !== undefined && !['0','1'].includes(backgroundOverride)) throw new Error('Choose lit or unlit background with 0 or 1');
const fullscreenMatch = process.env.SKIRMBALL_MATCH_FULLSCREEN === '1';
const hitchTraceMs = Number(process.env.SKIRMBALL_HITCH_TRACE_MS ?? 0);
if (!Number.isFinite(hitchTraceMs) || hitchTraceMs < 0 || hitchTraceMs > 1000) throw new Error('Choose a hitch trace threshold from 0 to 1000 ms');
const displayRhi = process.env.SKIRMBALL_DISPLAY_RHI;
if (displayRhi !== undefined && !['D3D11','D3D12'].includes(displayRhi)) throw new Error('Choose D3D11 or D3D12 for the Windows viewport');
const submissionPresent = process.env.SKIRMBALL_PRESENT_ON_SUBMISSION_THREAD;
if (submissionPresent !== undefined && (!matchplay || displayRhi === 'D3D11' || !['0','1'].includes(submissionPresent))) {
    throw new Error('D3D12 match presentation accepts 0 or 1 for the submission thread');
}
const gameThreadSync = process.env.SKIRMBALL_GAME_THREAD_SYNC;
if (gameThreadSync !== undefined && (!matchplay || !['0','1'].includes(gameThreadSync))) {
    throw new Error('Use 0 or 1 to compare the game thread fence in a measured match');
}
const renderExecution = process.env.SKIRMBALL_RDG_PARALLEL_EXECUTE;
const batchedSurface = process.env.SKIRMBALL_BATCHED_SURFACE;
if (batchedSurface !== undefined && !['0','1'].includes(batchedSurface)) throw new Error('Choose sport surface shader 0 or 1');
const batchedCourt = process.env.SKIRMBALL_BATCHED_COURT;
const batchedCombat = process.env.SKIRMBALL_BATCHED_COMBAT;
if (batchedCourt !== undefined && !['0','1'].includes(batchedCourt)) throw new Error('Choose court shader 0 or 1');
if (batchedCombat !== undefined && !['0','1'].includes(batchedCombat)) throw new Error('Choose combat shader 0 or 1');
const batchedChallengers = process.env.SKIRMBALL_BATCHED_CHALLENGERS;
if (batchedChallengers !== undefined && !['0','1'].includes(batchedChallengers)) throw new Error('Choose Challenger shader 0 or 1');
if (renderExecution !== undefined && !['0','1','2'].includes(renderExecution)) throw new Error('Choose Unreal RDG execution mode 0, 1 or 2');
const matchAudio = process.env.SKIRMBALL_MATCH_AUDIO === '1' || expectation === 'verify-remote-result';
if (matchplay && (mode !== 'linux-dedicated' || layout !== '0/0/0/0/1/1/1/1' ||
    !Object.hasOwn(matchConditions, profile) || ![1,2,3].includes(filmLevel) ||
    !Number.isInteger(playSeconds) || playSeconds < 35 || playSeconds > 270)) {
    throw new Error('Review eight network players with an accepted or degraded profile, robot level 1–3, for 35–270 seconds');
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
const displayDevice = humanMatch ? 7 : Number(process.env.SKIRMBALL_DISPLAY_DEVICE ?? (matchplay ? 7 : 0));
if (!Number.isInteger(displayDevice) || displayDevice < 0 || displayDevice >= teams.length) throw new Error('Invalid display device');
const display = matchplay || matchFilm || expectation === 'verify-display' || lateDisplay || capturePresents;
if (display && (mode !== 'linux-dedicated' || teams.length < 2)) throw new Error('Display test requires the dedicated server and independent devices');
const visual = expectation === 'verify-healing-events' || expectation === 'verify-healing';
if ((visual || motion) && (mode !== 'linux-dedicated' || teams.length !== 2 || teams.some(team=>team.length !== 1) || !teams.includes('0')))
    throw new Error('The rendered healing check needs two independent single-seat clients and the Ubuntu referee');
const twoCameras = visual || motion;
const gamepad = expectation === 'verify-gamepad';
if (gamepad && (mode !== 'linux-dedicated' || layout !== '0/1')) throw new Error('Use two opposing clients for the gamepad check');
const remoteMenu = expectation === 'verify-remote-menu';
const remoteResult = expectation === 'verify-remote-result';
const goalOutage = process.env.SKIRMBALL_GOAL_OUTAGE;
if (goalOutage && (!remoteResult || !['celebration', 'result'].includes(goalOutage))) {
    throw new Error('Use celebration or result with the remote deciding-goal check');
}
if (remoteResult && (mode !== 'linux-dedicated' || layout !== '0/1')) throw new Error('Review the result with two opposing devices on the Ubuntu referee');
if (remoteMenu && (mode !== 'linux-dedicated' || layout !== '0/1')) throw new Error('Use two opposing clients for the connected-menu check');
const preparation = expectation === 'verify-preparation';
if (preparation && (mode !== 'linux-dedicated' || layout !== '0/1')) throw new Error('Use two opposing single-seat clients for the preparation check');
const teamSize = twoCameras || ordnance ? 1 : preparation ? 2 : 4;
const exactRoster = process.env.SKIRMBALL_ROSTER_FROM_LAYOUT === '1';
const seatsRequested = teams.join('');
const homeSize = exactRoster ? [...seatsRequested].filter(team => team === '0').length : teamSize;
const awaySize = exactRoster ? seatsRequested.length - homeSize : teamSize;
if (exactRoster && (expectation !== 'verify-state' || mode !== 'linux-dedicated' || Math.min(homeSize,awaySize)<1 || Math.max(homeSize,awaySize)>4)) {
    throw new Error('Exact rosters require a one-to-four player team on each side and a dedicated state review');
}
const matchFormat = '?TeamSize='+teamSize+(exactRoster ? '?HomeSize='+homeSize+'?AwaySize='+awaySize : '');
if (twoCameras && (!teams.includes('1') || !teams.includes('0'))) throw new Error('Use two opposing teams for this rendered scenario');
const inspectState = lockerReview || ordnance || expectation === 'verify-state' || expectation === 'soak-state' || twoCameras || display || recovery || preparation || remoteMenu || remoteResult || gamepad;
const eightRoutes = humanMatch || matchplay ? eightPlayerRoutes(profile, continuousPractice) : undefined;
const link = eightRoutes ? eightRoutes[displayDevice] : tacticalFilm ? simulatedPlayerLinks[0] : profiles[profile];
const goalObserverLink = goalOutage ? {up:link.up ?? link, down:link.down ?? link} : undefined;
if (!link) throw new Error('Unknown link profile');
const root = resolve(import.meta.dirname, '../..');
const output = resolve(root, 'local/validation', mode + '-' + profile + '-' + Date.now());
await mkdir(output, {recursive: true});
const exe = process.platform === 'win32'
    ? (await execute('python', ['-B', resolve(root, 'tools/verification/windows_test_client.py'), resolve(clientBinary)], {windowsHide: true})).stdout.trim()
    : resolve(clientBinary);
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
const seed = Number(process.env.SKIRMBALL_LINK_SEED ?? 7463);
if (!Number.isSafeInteger(seed) || seed < 0 || seed > 0x7fffffff) throw new Error('Invalid network seed');
const wslPath = path => '/mnt/' + path[0].toLowerCase() + path.slice(2).replaceAll('\\', '/');
const pidFile = resolve(output, 'server.pid');
const logText = path => readFile(path, 'utf8').catch(() => '');
async function measureReferee(seconds, armed = false) {
    const pid = (await logText(pidFile)).trim();
    if (!/^\d+$/.test(pid)) throw new Error('Missing Linux referee process identity');
    const meter = wslPath(resolve(root,'tools/verification/referee_process.py'));
    const args = ['-d','Ubuntu-26.04','--exec','python3','-B',meter,pid,linuxBinary,'--seconds',String(seconds)];
    if (!armed) {
        const {stdout} = await execute('wsl.exe', args, {windowsHide:true,timeout:(seconds+40)*1000});
        return JSON.parse(stdout);
    }
    // Starting wsl.exe on the Windows UDP forwarding thread can stall every link for several hundred milliseconds.
    return armCpuMeter('wsl.exe', [...args,'--wait-stdin'], seconds);
}
function armCpuMeter(executable, args, seconds) {
    const child = spawn(executable,args,{windowsHide:true,stdio:['pipe','pipe','pipe']});
    children.push(child);
    let output = '', diagnostic = '';
    child.stdout.on('data', chunk=>{ output += chunk; });
    child.stderr.on('data', chunk=>{ diagnostic += chunk; });
    child.stdin.on('error', ()=>{});
    const result = new Promise(resolveResult=>{
        child.once('error', error=>resolveResult({error:String(error)}));
        child.once('close',code=>{
            if (code !== 0 || !output.trim()) { resolveResult({error:diagnostic.trim() || 'The match CPU sampler exited'}); return; }
            try { resolveResult(JSON.parse(output)); } catch (error) { resolveResult({error:String(error)}); }
        });
    });
    return {start(line = 'start') {
        const deadline = setTimeout(()=>child.kill(),(seconds+35)*1000);
        child.stdin.end(line+'\n');
        return result.finally(()=>clearTimeout(deadline));
    }};
}
function launch(command, args, cwd, showWindow = false, reportErrors = false) {
    const child = spawn(command, args, {cwd, windowsHide: !showWindow,
        stdio: ['ignore', 'ignore', reportErrors ? 'inherit' : 'ignore']});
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
const passingDrill = display && (profile === 'pessimistic' || tacticalFilm || matchplay);
const archivedServerLog = resolve(output, 'server.log');
let serverLog = archivedServerLog;
let linuxLog = wslPath(archivedServerLog);
let nativeLogDir;
const refereeCpuTrace = process.env.SKIRMBALL_REFEREE_CPU_TRACE === '1';
if (refereeCpuTrace && (!matchplay || mode !== 'linux-dedicated')) throw new Error('Referee CPU tracing requires an eight-player Ubuntu match');
if (lockerReview) common.push('-SkirmballLockerReview');
if (ordnance) common.push('-SkirmballOrdnanceReview', '-SkirmballNetworkDeployment');
if (preparation) common.push('-SkirmballPreparationProbe');
if (inspectState) common.push('-SkirmballStateProbe');
if (visual) common.push('-SkirmballHealingReview');
if (motion) common.push('-SkirmballNetworkMotion');
const hostArgs = [...common,'-NullRHI'];
if (remoteResult) hostArgs.push('-SkirmballFinalGoal');
if (goalOutage) hostArgs.push('-forcelogflush');
if (process.env.SKIRMBALL_V8_RIG === '1') {
    if (mode !== 'linux-dedicated') throw new Error('The V8 rig comparison requires the Ubuntu referee');
    hostArgs.push('-SkirmballV8Rig');
}
if (process.env.SKIRMBALL_WIRE_PROBE === '1') hostArgs.push('-SkirmballWireProbe');
if (process.env.SKIRMBALL_PUBLISH_EACH_STEP === '1') hostArgs.push('-SkirmballPublishEachStep');
if (process.env.SKIRMBALL_REFEREE_INPUT_TRACE === '1') hostArgs.push('-SkirmballRefereeInputTrace');
if (process.env.SKIRMBALL_DELIVERY_TRACE === '1') hostArgs.push('-SkirmballDeliveryTrace');
const retireRepeatedInputs = process.env.SKIRMBALL_RETIRE_REPEATED_INPUTS ?? '1';
if (!['0', '1'].includes(retireRepeatedInputs)) throw new Error('Expected 0 or 1 for repeated input retirement');
if (retireRepeatedInputs === '0') hostArgs.push('-SkirmballKeepRepeatedInputs');
if (process.env.SKIRMBALL_RAW_FRAMES === '1') hostArgs.push('-SkirmballRawFrames');
if (process.env.SKIRMBALL_RAW_FRAMES === '0') hostArgs.push('-SkirmballCompactFrames');
if (process.env.SKIRMBALL_WIRE_CORPUS === '1') {
    if (mode !== 'linux-dedicated' || !matchplay || process.env.SKIRMBALL_WIRE_PROBE !== '1' || process.env.SKIRMBALL_RAW_FRAMES !== '1') {
        throw new Error('A frame corpus requires a Linux match with raw frames and the wire probe');
    }
    hostArgs.push('-SkirmballWireCorpus='+wslPath(resolve(output,'referee-frames.bin')));
}
if (matchplay) hostArgs.push('-SkirmballSituationReview');
const reviewAuthorityMotion = matchplay && process.env.SKIRMBALL_FRAME_CLOCKS === '1' && process.env.SKIRMBALL_COURT_MOTION_TRACE === '1';
if (reviewAuthorityMotion) hostArgs.push('-SkirmballAuthorityRobotMotion');
if (process.env.SKIRMBALL_AUTHORITY_PROJECTILES === '1') {
    if (!reviewAuthorityMotion) throw new Error('Projectile comparison requires the eight-player court and frame traces');
    hostArgs.push('-SkirmballAuthorityProjectileMotion');
}
if (passingDrill || observerOnly || lockerReview) hostArgs.push('-SkirmballViewReference');
if (passingDrill) hostArgs.push('-physicalcorelimit=2','-logicalcorelimit=2');
try {
    if (mode === 'windows-listen') {
        launch(exe, ['/Engine/Maps/Entry?listen?TeamSize=4', '-port='+hostPort, '-MULTIHOME=127.0.0.1', ...hostArgs, '-abslog='+serverLog], dirname(exe));
    } else {
        if (!linuxBinary) throw new Error('Supply the staged Ubuntu server executable');
        if (passingDrill) {
            const created = await execute('wsl.exe', ['-d','Ubuntu-26.04','--exec','mktemp','-d','/tmp/skirmball-view-XXXXXXXX']);
            nativeLogDir = created.stdout.trim();
            if (!/^\/tmp\/skirmball-view-[a-zA-Z0-9]+$/.test(nativeLogDir)) throw new Error('Invalid referee trace directory');
            linuxLog = nativeLogDir+'/server.log';
            if (refereeCpuTrace) hostArgs.push('-trace=cpu,frame,log,bookmark', '-tracefile='+nativeLogDir+'/referee.utrace');
            serverLog = '//wsl.localhost/Ubuntu-26.04'+linuxLog;
            setPriority(0, priority.priority.PRIORITY_ABOVE_NORMAL);
        }
        launch('wsl.exe', ['-d','Ubuntu-26.04','--exec','bash','-c',
            'echo "$$" > "$1"; shift; exec "$@"', '_', wslPath(pidFile), linuxBinary,
            '/Engine/Maps/Entry'+matchFormat+(continuousPractice ? '?EndlessPractice?AiLevels=002' : (matchFilm || matchplay) ? '?AiLevels=00'+filmLevel+recoveryFleet : preparation ? '?AiLevels=000?FleetTargets=2,0,0,0,0,0,0,0,0' : (observerOnly || gamepad || ordnance || visual) ? '?AiLevels=000?FleetTargets=0,0,0,0,0,0,0,0,0' : (passingDrill || humanMatch) ? '?AiLevels=001?FleetTargets=0,0,0,0,0,1,0,0,1' : ''),'-port='+hostPort,'-MULTIHOME='+address,'-SkirmballTickProbe',...hostArgs,'-abslog='+linuxLog],root);
    }
    await waitFor(serverLog, new RegExp(`listening on port ${hostPort}\\b`, 'i'), 45);
    if (useBridge) bridge = await openWslGameLoopback(wslPath(resolve(root,'tools/verification/wsl_game_loopback.py')),hostPort);
    const cpuSeconds = Math.max(5,playSeconds-5);
    const armedMeter = matchplay ? await measureReferee(cpuSeconds, true) : undefined;
    const windowsMeter = matchplay ? armCpuMeter('python',['-B',resolve(root,'tools/verification/windows_match_cpu.py'),'--seconds',String(cpuSeconds)],cpuSeconds) : undefined;
    const windowsPids = {relay:process.pid};
    const transport = bridge?.measurements ?? {transport:'direct-udp'};
    const logs = [];
    let displayedPid, humanClient, reviewPid, filmCapture, liveRefereeSample;
    const launchOrder = teams.map((_,index)=>index);
    if (passingDrill || visual) {
        const rank = index => index === displayDevice ? (matchFilm ? -1 : 1) : 0;
        launchOrder.sort((a,b)=>rank(a)-rank(b));
    }
    if (motion || gamepad) launchOrder.sort((a,b)=>Number(teams[b])-Number(teams[a]));
    for (const i of launchOrder) {
        if (matchFilm && i === launchOrder.at(-1)) {
            await execute('python',['-B',resolve(root,'tools/verification/focus_gamepad_window.py'),String(displayedPid)], {windowsHide:true,timeout:30000});
            await writeFile(resolve(output,'start-match-film'),'');
        }
        const deviceLink = eightRoutes?.[i] ?? (tacticalFilm ? simulatedPlayerLinks[i] : link);
        const recordDatagrams = matchplay && i === displayDevice && process.env.SKIRMBALL_DELIVERY_TRACE === '1';
        const testedLink = goalObserverLink && i === 0 ? goalObserverLink : deviceLink;
        const route = await connectLink(address, hostPort, testedLink, i, seed+i, bridge, recordDatagrams);
        links[i] = route;
        const path = resolve(output,'client-'+i+'.log');
        logs[i] = path;
        const renderArgs = matchFilm && i === displayDevice
            ? ['-windowed','-ResX=1920','-ResY=1080','-ForceRes','-SkirmballDisplayProbe='+resolve(output,'display'),
                '-SkirmballDisplayWarmup=0','-SkirmballDisplaySeconds='+(filmSeconds+4)]
            : humanMatch && i === displayDevice
            ? ['-windowed','-ResX=1920','-ResY=1080','-ForceRes','-WinX='+reviewWindowX,'-WinY=75']
            : display && i === displayDevice
            ? [matchplay && fullscreenMatch ? '-fullscreen' : '-windowed','-ResX=1920','-ResY=1080','-ForceRes',
                ...(matchplay && fullscreenMatch ? ['-ini:Engine:[SystemSettings]:r.FullScreenMode=0'] : []),
                ...(capturePresents ? [] : ['-SkirmballDisplayProbe='+resolve(output,'display')])]
            : ordnance && i === 0
            ? ['-windowed','-ResX=1920','-ResY=1080','-ForceRes','-SkirmballOrdnanceScreens='+resolve(output,'ordnance')]
            : lockerDisplay && i === 0
            ? ['-windowed','-ResX=1280','-ResY=900','-ForceRes','-SkirmballOverview','-SkirmballLockerScreens='+resolve(output,'room')]
            : remoteResult && i === 0
            ? ['-windowed','-ResX=1920','-ResY=1080','-ForceRes','-WinX='+reviewWindowX,'-WinY=75']
            : (remoteMenu || gamepad) && i === 0
            ? ['-windowed','-ResX=1280','-ResY=900','-ForceRes','-WinX='+reviewWindowX,'-WinY=75']
            : observerOnly && teams[i] === '0' ? ['-NullRHI','-ExecCmds=t.MaxFPS 60','-physicalcorelimit=1','-logicalcorelimit=2']
            : motion
            ? ['-windowed','-ResX=1920','-ResY=1080','-ForceRes', ...(captureOrbitOnly ? [] : ['-SkirmballMotionReview='+resolve(output,'motion-'+i)])]
            : visual
            ? ['-windowed','-ResX=1920','-ResY=1080','-ForceRes','-SkirmballHealingCapture='+resolve(output,'healing-'+i)]
            : ['-NullRHI'];
        if (lateDisplay && i === displayDevice) renderArgs.push('-SkirmballDisplayWarmup=60','-SkirmballDisplaySeconds=45','-SkirmballEngineFramesOnly');
        if (observerOnly && teams[i] === '1') renderArgs.push('-SkirmballDisplayWarmup=8','-SkirmballDisplaySeconds=20','-SkirmballDisplayProbe='+resolve(output,'orbit'));
        if (twoCameras && teams[i] === '1') {
            renderArgs.push('-SkirmballOverview');
            if (recordVisual) renderArgs.push('-WinX='+reviewWindowX,'-WinY=75');
        }
        if (passingDrill) {
            if (i === displayDevice) renderArgs.push(...(matchFilm ? [] : ['-SkirmballDisplayWarmup='+warmupSeconds,'-SkirmballCaptureImage']),'-WinX='+reviewWindowX,'-WinY=75');
            else renderArgs.push('-ExecCmds=t.MaxFPS '+headlessTickHz,'-physicalcorelimit=1','-logicalcorelimit=2');
            if (matchplay && i === displayDevice) renderArgs.push('-SkirmballDisplaySeconds='+playSeconds, '-SkirmballOwnerReview');
            renderArgs.push('-SkirmballPracticeBot',(tacticalFilm || matchplay) ? '-SkirmballSimulatedPlayer' : '-SkirmballPassingDrill');
            if (tacticalFilm || matchplay) renderArgs.push('-NoGamepad');
            if (matchplay) renderArgs.push('-SkirmballSituationReview');
            if (matchplay && exercise === 'relay') renderArgs.push('-SkirmballRelayExercise');
            if (matchplay && exercise === 'recovery') renderArgs.push('-SkirmballRecoveryExercise');
        }
        if (humanMatch && i !== displayDevice) renderArgs.push('-SkirmballPracticeBot','-SkirmballPracticeStartSeat=7','-NoGamepad','-ExecCmds=t.MaxFPS '+headlessTickHz,'-physicalcorelimit=1','-logicalcorelimit=2');
        if (lockerReview) renderArgs.push('-SkirmballPracticeBot');
        if (continuousPractice && i !== displayDevice) renderArgs.push('-SkirmballTeamTactics');
        const presented = ((display || humanMatch || visual) && i === displayDevice) || ((remoteMenu || remoteResult || gamepad || lockerDisplay || ordnance) && i === 0)
            || ((observerOnly || (recordVisual && motion)) && teams[i] === '1');
        if (presented && !compareWorldScene) renderArgs.push('-SkirmballSkipWorldScene');
        if (presented && canvasScene !== undefined) renderArgs.push(canvasScene === '1' ? '-SkirmballCanvasScene' : '-SkirmballWorldScene');
        if (presented && backgroundOverride !== undefined) renderArgs.push(backgroundOverride === '1' ? '-SkirmballUnlitWorld' : '-SkirmballLitWorld');
        // Older packages selected the wider confirmed span explicitly. Current packages use it by default.
        if (presented && process.env.SKIRMBALL_USE_RECEIVED_POSE_HISTORY === '1') renderArgs.push('-SkirmballUseReceivedPoseHistory');
        if (presented && process.env.SKIRMBALL_USE_RECEIVED_POSE_HISTORY === '0') renderArgs.push('-SkirmballUseHalfPoseReserve');
        if (presented && process.env.SKIRMBALL_RASTER_TIMINGS === '1') renderArgs.push('-SkirmballRasterTimings');
        if (presented && process.env.SKIRMBALL_UNIFORM_POSE_INTERVALS === '1') renderArgs.push('-SkirmballUniformPoseIntervals');
        if (presented && process.env.SKIRMBALL_DRAW_OFFSCREEN === '1') renderArgs.push('-SkirmballDrawOffscreen');
        if (presented && process.env.SKIRMBALL_SEPARATE_CELLS === '1') renderArgs.push('-SkirmballSeparateRosterCells');
        if (presented && process.env.SKIRMBALL_SERIAL_SHEETS === '1') renderArgs.push('-SkirmballSerialSpriteLoad');
        if (presented && displayRhi) renderArgs.push('-'+displayRhi.toLowerCase());
        if (matchplay && presented && (process.env.SKIRMBALL_CPU_TRACE === '1' || hitchTraceMs > 0)) renderArgs.push('-SkirmballCpuTrace');
        if (matchplay && presented && hitchTraceMs > 0) renderArgs.push('-SkirmballHitchTraceMs='+hitchTraceMs);
        if (matchplay && presented && process.env.SKIRMBALL_RESCUE_IMAGES === '1') renderArgs.push('-SkirmballRescueImages');
        if (matchplay && presented && process.env.SKIRMBALL_FRAME_CLOCKS === '1') renderArgs.push('-SkirmballFrameClocks');
        if (matchplay && presented && process.env.SKIRMBALL_RECEPTION_TRACE === '1') renderArgs.push('-SkirmballReceptionTrace');
        if (matchplay && presented && process.env.SKIRMBALL_DELIVERY_TRACE === '1') renderArgs.push('-SkirmballDeliveryTrace');
        if (matchplay && presented && process.env.SKIRMBALL_COURT_MOTION_TRACE === '1') renderArgs.push('-SkirmballCourtMotionTrace');
        if (matchplay && presented) {
            const settings = [];
            if (renderExecution !== undefined) settings.push('r.RDG.ParallelExecute '+renderExecution,'r.RDG.ParallelExecute');
            if (submissionPresent !== undefined) settings.push('r.D3D12.PresentOnSubmissionThread '+submissionPresent,'r.D3D12.PresentOnSubmissionThread');
            if (gameThreadSync !== undefined) settings.push('r.GTSyncType '+gameThreadSync,'r.GTSyncType');
            if (batchedSurface !== undefined) settings.push('Skirmball.BatchedSurface '+batchedSurface,'Skirmball.BatchedSurface');
            if (batchedCourt !== undefined) settings.push('Skirmball.BatchedCourt '+batchedCourt,'Skirmball.BatchedCourt');
            if (batchedCombat !== undefined) settings.push('Skirmball.BatchedCombat '+batchedCombat,'Skirmball.BatchedCombat');
            if (batchedChallengers !== undefined) settings.push('Skirmball.BatchedChallengers '+batchedChallengers,'Skirmball.BatchedChallengers');
            if (settings.length) renderArgs.push('-ExecCmds='+settings.join(','));
        }
        const clientArgs = presented ? common.filter(arg=>arg !== '-unattended' && !((humanMatch || matchFilm || matchAudio) && arg === '-nosound')) : common;
        if (presented && matchAudio) clientArgs.push('-SkirmballAudioProbe');
        const inputSource = tacticalFilm ? [] : humanMatch ? (presented ? ['-SkirmballGamepadTrace'] : []) : gamepad && i === 0 ? ['-SkirmballVirtualPad=Network','-SkirmballGamepadTrace'] : ['-SkirmballInputProbe'];
        if (matchplay) inputSource.push('-SkirmballMeasureMatchInputs');
        const client = launch(exe, ['127.0.0.1:'+route.port+(teams[i] ? '?SkirmTeam='+teams[i][0] : ''), '-MULTIHOME=127.0.0.1', ...clientArgs, ...renderArgs, '-SkirmballSeatProbe='+teams[i], ...inputSource, '-abslog='+path], dirname(exe), presented || (motion && !observerOnly));
        if (matchplay) windowsPids[i === displayDevice ? 'viewport' : 'headless'+i] = client.pid;
        if (recordVisual && (motion ? teams[i] === '1' : i === displayDevice)) reviewPid = client.pid;
        if (humanMatch && presented) humanClient = client;
        if (passingDrill || humanMatch) {
            if (!client.pid) throw new Error('Could not launch client '+i);
            await waitFor(path, /Welcomed by server|Join succeeded/i, 75);
            if (reservedHostCores) {
                const {stdout} = await execute('python', ['-B', resolve(root, 'tools/verification/windows_match_affinity.py'),
                    exe, String(client.pid), String(reservedHostCores)], {windowsHide:true});
                clientAffinities.push({device:i, ...JSON.parse(stdout)});
            }
            // Every simulated participant has its own real-time input sender. Give the windowless clients
            // a scheduling priority consistent with their measured cadence on the same host.
            if (!presented) {
                setPriority(client.pid, headlessScheduling === 'above-normal' ? priority.priority.PRIORITY_ABOVE_NORMAL : priority.priority.PRIORITY_NORMAL);
                if (headlessTimerPolicy === 'honor') {
                    await execute('python', ['-B', resolve(root, 'tools/verification/windowless_client_timers.py'), exe, String(client.pid)], {windowsHide:true});
                }
            }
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
        if (presented) {
            displayedPid = client.pid;
            await execute('python', ['-B',resolve(root,'tools/verification/focus_gamepad_window.py'),String(displayedPid)], {windowsHide:true,timeout:35000});
        }
        if (((display || visual) && !matchFilm && i === displayDevice) || ((ordnance || remoteResult) && i === 0) || (observerOnly && presented)) {
            launch('python', ['-B',resolve(root,'tools/verification/focus_gamepad_window.py'),String(displayedPid),'--hold'], root, false, true);
        }
        if (matchplay && i === displayDevice) {
            if (displayRhi) {
                await waitFor(path, new RegExp('LogRHI: Using (?:Forced|Preferred|Default|Device) RHI: '+displayRhi+'\\b'), 8);
            }
            if (gameThreadSync !== undefined) {
                await waitFor(path, new RegExp('r\\.GTSyncType\\s*=\\s*"?'+gameThreadSync+'"?'), 8);
            }
            if (submissionPresent !== undefined) {
                await waitFor(path, /LogRHI: Using (?:Forced|Preferred|Default|Device) RHI: D3D12\b/, 8);
                const value = submissionPresent === '1' ? 'true' : 'false';
                await waitFor(path, new RegExp('r\\.D3D12\\.PresentOnSubmissionThread\\s*=\\s*"'+value+'"'), 8);
            }
            if (renderExecution !== undefined) {
                await waitFor(path, new RegExp('r\\.RDG\\.ParallelExecute\\s*=\\s*"?'+renderExecution+'"?'), 8);
            }
            if (backgroundOverride === '1') await waitFor(path, /Skirmball background lighting=0 postprocess=0/, 8);
            if (batchedSurface !== undefined) {
                await waitFor(path, new RegExp('Skirmball\\.BatchedSurface\\s*=\\s*"?'+batchedSurface+'"?'), 8);
            }
            if (batchedCourt !== undefined) {
                await waitFor(path, new RegExp('Skirmball\\.BatchedCourt\\s*=\\s*"?'+batchedCourt+'"?'), 8);
            }
            if (batchedCombat !== undefined) {
                await waitFor(path, new RegExp('Skirmball\\.BatchedCombat\\s*=\\s*"?'+batchedCombat+'"?'), 8);
            }
            if (batchedChallengers !== undefined) {
                await waitFor(path, new RegExp('Skirmball\\.BatchedChallengers\\s*=\\s*"?'+batchedChallengers+'"?'), 8);
            }
            if (sceneOverride !== undefined) {
                const expected = 'Skirmball viewport world_scene='+Number(compareWorldScene)+(canvasScene ? ' scene_pass=0' : '');
                await waitFor(path, new RegExp(expected), 8);
            }
            liveRefereeSample = waitFor(path, /Skirmball display trace started/, 65)
                .then(() => Promise.all([armedMeter.start(),windowsMeter.start(JSON.stringify(windowsPids))]))
                .then(([server,windows]) => ({...server,windows,phase:'foreground-match'}), error => ({error:String(error)}));
        }
        if (lockerDisplay && i === 0) {
            await waitFor(path, /Skirmball locker image stage=0 /, 60);
            if (teams[0].includes('1')) await waitFor(path, /Skirmball probe seat=4 sequence=\d+ /, 60);
        }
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
        const ready = {seats:seatIds, humanSeat:7, humanPid:humanClient.pid, profile, humanRoute:describeRoute(eightRoutes[7],7),
            linkProfiles:eightRoutes.map(describeRoute), ...(continuousPractice ? {endless:true,challengerAI:"high",robotFleet:"standard",robotAI:"medium"} : {}), networkingMode, transport, logs:output};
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
    const observerGaps = [];
    if (matchGaps.length) {
        await waitFor(logs[displayDevice], /Skirmball display trace started/, 90);
        const origin = performance.now(), route = links[displayDevice];
        for (const [index, durationMs] of matchGaps.entries()) {
            const scheduled = (index + 1) * playSeconds * 1000 / (matchGaps.length + 1);
            await delay(Math.max(0, scheduled - (performance.now() - origin)));
            const before = route.discardedDownstream();
            const startMs = performance.now() - origin;
            route.interruptDownstream(durationMs);
            await delay(durationMs + 50);
            const dropped = route.discardedDownstream() - before;
            if (!dropped) throw new Error('The requested observer interruption dropped no downstream datagrams');
            observerGaps.push({startMs:+startMs.toFixed(2), durationMs, dropped});
        }
        await writeFile(resolve(output,'observer-gaps.json'),JSON.stringify(observerGaps,null,2));
    }
    let resultPanel;
    if (remoteResult) {
        if (goalObserverLink) {
            // Complete the ordinary join before delaying the observer. Both sides must already be playing.
            await waitFor(logs[0], /Skirmball voice sound=(?:dash|rifle|armor|rapid|gate)/, 45);
            if (/Skirmball referee full time score=/.test(await logText(serverLog))) {
                throw new Error('The deciding goal preceded the live observer');
            }
            goalObserverLink.down = {latency:[550]};
            await waitFor(serverLog, /Skirmball referee full time score=/, 210);
            const durationMs = goalOutage === 'celebration' ? 1900 : 4800;
            const before = links[0].discardedDownstream();
            links[0].interruptDownstream(durationMs);
            await delay(durationMs + 100);
            const dropped = links[0].discardedDownstream() - before;
            if (!dropped) throw new Error('The deciding-goal outage discarded no datagrams');
            observerGaps.push({trigger:'referee full time', durationMs, dropped, observerOneWayMs:550});
        }
        await waitFor(logs[0], /Skirmball remote result displayed tick=/, 210);
        await waitFor(logs[1], /Skirmball remote full time score=/, 15);
        const authority = /Skirmball referee full time score=(\d+)-(\d+) tick=(\d+)/.exec(await logText(serverLog));
        if (!authority) throw new Error('Missing native referee finish tick and score');
        const {stdout} = await execute('python', ['-B',resolve(root,'tools/verification/check_remote_result.py'),
            String(displayedPid), output, ...authority.slice(1), String(homeSize + awaySize)], {windowsHide:true,timeout:30000});
        resultPanel = JSON.parse(stdout);
        const observerLog = await logText(logs[0]);
        const voices = reviewMatchAudio(observerLog);
        resultPanel.goalVoices = voices.crowd_swell ?? 0;
        if (goalOutage) {
            const finished = Number(authority[3]);
            const ticks = [...observerLog.matchAll(/Skirmball snapshot tick=(\d+) digest=/g)].map(row => Number(row[1]));
            const lastBefore = ticks.filter(tick => tick < finished).at(-1);
            const firstAfter = ticks.find(tick => tick >= finished);
            const scoredAge = firstAfter - finished;
            if (!Number.isFinite(lastBefore) || !Number.isFinite(firstAfter) || firstAfter - lastBefore < 60 ||
                (goalOutage === 'celebration' ? scoredAge >= 168 : scoredAge < 168)) {
                throw new Error('No confirmed gap across the deciding goal on the observer');
            }
            resultPanel.goalGap = {lastBefore, firstAfter, finishTick:finished, ...observerGaps.at(-1)};
            await writeFile(resolve(output,'goal-outage.json'), JSON.stringify(resultPanel, null, 2));
        }
        const expectedVoices = goalOutage === 'result' ? 0 : 1;
        if (resultPanel.goalVoices !== expectedVoices) {
            throw new Error('Expected '+expectedVoices+' crowd celebrations for the deciding goal, observed '+resultPanel.goalVoices);
        }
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
    const inputRates = [];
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
        // The result screen takes input focus and ends the foreground seat’s gameplay probes.
        const minimumProbeCount = remoteResult && index === 0 ? 1 : 3;
        let groups;
        do {
            groups = new Map();
            for (const entry of (await logText(path)).matchAll(pattern)) {
                const [seat, sequence, ack, tick] = entry.slice(1).map(Number);
                if (!groups.has(seat)) groups.set(seat, []);
                groups.get(seat).push([seat, sequence, ack, tick]);
            }
            if (groups.size === requested && [...groups.values()].every(samples => samples.length >= minimumProbeCount)) break;
            await delay(250);
        } while (Date.now() < deadline);
        if (groups.size !== requested || [...groups.values()].some(samples => samples.length < minimumProbeCount))
            throw new Error('Missing input probes for couch '+index+': '+JSON.stringify([...groups]));
        const clocks = new Map();
        for (const row of (await logText(path)).matchAll(/Skirmball probe seat=(\d+) sequence=(\d+) ack=\d+ tick=\d+ clock=([\d.]+)/g)) {
            const [seat, sequence, clock] = row.slice(1).map(Number);
            if (!clocks.has(seat)) clocks.set(seat, []);
            clocks.get(seat).push({sequence, clock});
        }
        if ((lockerReview || ordnance) && clocks.size !== requested) throw new Error('Missing input clock for device '+index);
        for (const [seat, samples] of clocks) {
            const first = samples[0], last = samples.at(-1), seconds = last.clock - first.clock;
            if (seconds <= 0) continue;
            const commands = last.sequence - first.sequence;
            if (commands > seconds * 60 + 2) throw new Error('Input clock exceeds 60 Hz on device '+index+', seat '+seat);
            inputRates.push({device:index, seat, seconds, commands, hertz:commands/seconds});
        }
        if (teams[index]) {
            const actualTeams = [...groups.keys()].map(seat => seat < homeSize ? '0' : '1').sort().join('');
            if (actualTeams !== [...teams[index]].sort().join('')) throw new Error('Wrong teams for device '+index+': '+actualTeams);
        }
        for (const samples of groups.values()) {
            let lastAck = 0, lastTick = 0;
            for (const [seat, sequence, ack, tick] of samples) {
                const duringCut = interrupted && index === 0 && sequence > interrupted.before[0].sequence && sequence < interrupted.after[0].sequence;
                const goalGap = resultPanel?.goalGap;
                const waitingForGoal = index === 0 && goalGap && tick >= goalGap.lastBefore && tick < goalGap.finishTick;
                if (ack >= sequence || ack < lastAck || tick < lastTick || (!duringCut && !waitingForGoal && (ack === lastAck || tick === lastTick)))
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
        await waitFor(logs[displayDevice], /Skirmball display probe 1920x1080 frames=\d+ saved=1/, matchplay ? playSeconds+95 : lateDisplay ? 145 : 95);
        const {stdout} = await execute('python',['-B',resolve(root,'tools/verification/check_display.py'),resolve(output,'display.csv')],{windowsHide:true});
        displayResult = {...JSON.parse(stdout), displayDevice, warmupSeconds: lateDisplay ? 60 : passingDrill ? warmupSeconds : 0};
        // Earlier clients only wrote this line when unlit mode was active.
        const displayLog = matchplay ? await logText(logs[displayDevice]) : '';
        const unlitWorld = matchplay && /Skirmball background lighting=0 postprocess=0/.test(displayLog);
        const window = /Skirmball display mode slate=(\d+) dxgi_exclusive=(-?\d+) width=(\d+) height=(\d+)/.exec(displayLog);
        if (matchplay && fullscreenMatch && (!window || Number(window[1]) !== 0)) {
            throw new Error('The measured viewport did not enter the requested fullscreen mode');
        }
        if (matchplay && backgroundOverride !== undefined && unlitWorld !== (backgroundOverride === '1')) {
            throw new Error('The active background lighting differs from the requested comparison');
        }
        if (matchplay) displayResult.matchplay = {seconds:playSeconds, robotDanger:filmLevel, observer:displayDevice,
            exercise, matchAudio, displayRhi:displayRhi ?? 'platform-default', worldSceneComparison:compareWorldScene,
                presentOnSubmissionThread:submissionPresent === undefined ? 'engine-default' : Number(submissionPresent),
                requestedWindowMode:fullscreenMatch ? 'fullscreen' : 'windowed',
                window:window ? {slate:Number(window[1]), dxgiExclusive:Number(window[2]), width:Number(window[3]), height:Number(window[4])} : null,
                gameThreadSync:gameThreadSync === undefined ? 'engine-default' : Number(gameThreadSync),
                parallelRenderGraphExecution:renderExecution === undefined ? 'engine-default' : Number(renderExecution),
            unlitWorld, batchedCourt:batchedCourt === undefined ? null : Number(batchedCourt),
            batchedSurface:batchedSurface === undefined ? null : Number(batchedSurface),
            batchedCombat:batchedCombat === undefined ? null : Number(batchedCombat),
            batchedChallengers:batchedChallengers === undefined ? null : Number(batchedChallengers),
            drawOffscreen:process.env.SKIRMBALL_DRAW_OFFSCREEN === '1',
            separateCells:process.env.SKIRMBALL_SEPARATE_CELLS === '1', serialSheets:process.env.SKIRMBALL_SERIAL_SHEETS === '1',
            publishEachStep:process.env.SKIRMBALL_PUBLISH_EACH_STEP === '1', reservedHostCores, clientAffinities,
            rawFrameEncoding:process.env.SKIRMBALL_RAW_FRAMES === undefined ? null : process.env.SKIRMBALL_RAW_FRAMES === '1',
            fleet:recoveryFleet ? 'barricade and ambulance' : 'match defaults',
            linkProfiles:matchConditions[profile].map(describeRoute), headlessTickHz, headlessTimerPolicy, headlessScheduling, inputs:'eight independent input clients'};
        if (matchplay) displayResult.matchplay.inputCadence = await reviewMatchInputs(output, displayDevice);
        if (matchplay && (await logText(serverLog)).includes('Skirmball situation ')) {
            displayResult.situations = await reviewMatchSituations(serverLog, resolve(output,'display.csv'));
            if ((await logText(logs[displayDevice])).includes('Skirmball owner input ')) {
                displayResult.owner = await reviewOwnerInput(logs[displayDevice], resolve(output,'display.csv'));
            }
        }
        if (matchplay) {
            const packets = links[displayDevice].downstreamTrace;
            if (packets) {
                const header = 'qpc_100ns,receive_order,udp_bytes,duplicate,overtaken_by';
                await writeFile(resolve(output,'observer-downstream.csv'), [header,...packets.map(row=>row.join(','))].join('\n')+'\n');
            }
            displayResult.frameDelivery = await reviewFrameDelivery(resolve(output,'display.csv'), logs[displayDevice], serverLog, packets);
        }
        if (matchplay && matchAudio) displayResult.sound = reviewMatchAudio(await logText(logs[displayDevice]));
        if (matchplay && process.env.SKIRMBALL_COURT_MOTION_TRACE === '1') {
            const clocks = displayResult.frameDelivery;
            const authority = process.env.SKIRMBALL_AUTHORITY_PROJECTILES === '1'
                ? readProjectileAuthority(await logText(serverLog), clocks.firstTick, clocks.lastTick) : undefined;
            const client = authority ? await logText(logs[displayDevice]) : '';
            // Arena-142 used a fixed three-tick bound before the trace recorded its own horizon.
            const flightHorizon = Number(/Skirmball fleet flight lookahead ticks=(\d+)/.exec(client)?.[1] ?? 3);
            displayResult.courtMotion = await inspectCourtMotion(resolve(output,'display-court.bin'), resolve(output,'display.csv'), authority, flightHorizon);
            if (authority) {
                displayResult.courtMotion.projectileAuthority = compareProjectileTravel(authority,
                    client, clocks.firstTick, clocks.lastTick);
            }
            if (reviewAuthorityMotion) {
                displayResult.courtMotion.robotAuthority = compareRobotAuthority(displayResult.courtMotion.advancingClock.robot.runs, await logText(serverLog));
            }
        }
        if (matchplay) await writeFile(resolve(output,'viewport-review.json'),JSON.stringify(displayResult,null,2));
        if (profile === 'pessimistic' || matchplay) displayResult.remote = await inspectRemoteDisplay(resolve(output, 'display.csv'), serverLog, !matchplay);
        if (recordVisual) {
            const clip = await execute('python',['-B',resolve(root,'tools/verification/movement/record_visual_motion.py'),
                '0',resolve(output,'visual-motion'),'--encode'],{windowsHide:true,timeout:45000});
            visualRecording = {...JSON.parse(clip.stdout),gameWindow:await inspectCapturedDisplay(output,recordedGap)};
        }
    }
    let healing;
    if (visual) {
        const args = ['-B',resolve(root,'tools/verification/check_healing.py'),output,'--events','--wait','90'];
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
    if (process.env.SKIRMBALL_V8_RIG === '1' && !host.includes('Skirmball referee geometry runtime=V8')) {
        throw new Error('The eight-connection match did not select the requested referee geometry runtime');
    }
    const seats = [...host.matchAll(/Skirmball assigned seat (\d+)/g)].map(v=>Number(v[1]));
    if (new Set(seats).size !== clients.length + (mode === 'windows-listen' ? 1 : 0)) throw new Error('Unexpected assigned seats '+seats);
    let ordnanceStates, ordnanceImages;
    if (ordnance) {
        ordnanceStates = await Promise.all([serverLog,...logs].map(async path=>{
            await waitFor(path,/Skirmball ordnance tick=\d+ launch=7 impact=0 grenade=3/,45);
            await waitFor(path,/Skirmball ordnance tick=\d+ launch=0 impact=7/,45);
            return (await logText(path)).match(/Skirmball ordnance tick=\d+ (?:launch=7 impact=0 grenade=3|launch=0 impact=7)/g)?.length;
        }));
        await waitFor(logs[0], /Skirmball ordnance image stage=2 /, 35);
        for (const slot of [1,2]) {
            await waitFor(logs[0], new RegExp('Skirmball first landing seat=1 slot='+slot+' textureReady=1'), 35);
        }
        await Promise.all([0,1,2,3].map(stage => waitFor(logs[0], new RegExp('Skirmball opposing device stage='+stage+' '), 50)));
        const throwCount = ((await logText(logs[1])).match(/Skirmball deployment input seat=1 /g) ?? []).length;
        if (throwCount < 2) throw new Error('Both device throws must come from the opposing client');
        // The game logs its projection when it requests the screenshot. The writer finishes later.
        const captures = ['ordnance-2', ...[0,1,2,3].map(stage => 'ordnance-device-'+stage)];
        for (const name of captures) {
            const path = resolve(output, name+'.png');
            for (let attempt = 0; attempt < 50; ++attempt) {
                const image = await readFile(path).catch(() => undefined);
                if (image?.subarray(-8,-4).toString() === 'IEND') break;
                if (attempt === 49) throw new Error('Incomplete device or impact screenshot '+name);
                await delay(100);
            }
        }
        const {stdout} = await execute('python',['-B',resolve(root,'tools/verification/check_ordnance.py'),output,'--log',logs[0],'--devices'], {
            windowsHide:true, timeout:30000,
            env:{...process.env,PYTHONPATH:[resolve(root,'local/toolchains/visual-review-python'),process.env.PYTHONPATH].filter(Boolean).join(';')}
        });
        ordnanceImages = JSON.parse(stdout);
    }
    let lockerVisits;
    if (lockerReview) {
        lockerVisits = await Promise.all([serverLog, ...logs].map(async path => {
            await Promise.all([0, 1].map(team => waitFor(path, new RegExp('Skirmball locker tick=\\d+ team='+team+' inside=0 sold=1'), 80)));
            const content = await logText(path);
            return [0, 1].map(team => {
                const pattern = new RegExp('Skirmball locker tick=(\\d+) team='+team+' inside=(\\d) sold=(\\d) item=(\\d+) gate=(\\d) station=(-?\\d+) credits=(\\d+)', 'g');
                const records = Array.from(content.matchAll(pattern), row => row.slice(1).map(Number));
                const entered = records.find(([tick, inside, sold]) => inside && !sold);
                const bought = records.find(([tick, inside, sold, item]) => entered && tick > entered[0] && inside && sold && item !== entered[3]);
                const exited = records.find(([tick, inside, sold, item, gate]) => bought && tick > bought[0] && !inside && sold && item === bought[3] && gate);
                if (!exited) throw new Error('Incomplete locker purchase and exit for team '+team+' in '+path);
                if (bought[6] !== entered[6] - 5 || exited[5] !== -1 || exited[6] !== 0) {
                    throw new Error('Locker wallet or outside prompt differs for team '+team+' in '+path);
                }
                return {team, enteredTick: entered[0], purchasedTick: bought[0], exitedTick: exited[0], item: bought[3],
                    startingCredits: entered[6], remainingCredits: bought[6], stationOnPurchase: bought[5]};
            });
        }));
    }
    if (lockerDisplay) {
        await waitFor(logs[0], /Skirmball locker image stage=3 /, 25);
        for (let stage = 0; stage <= 3; ++stage) {
            const image = resolve(output, 'room-'+stage+'.png');
            for (let attempt = 0; attempt < 30 && !(await stat(image).catch(()=>null))?.size; ++attempt) await delay(100);
            if (!(await stat(image)).size) throw new Error('Empty locker view '+image);
        }
    }
    const matchedSnapshots = [];
    const snapshotWindows = [];
    if (inspectState) {
        // A live read can end halfway through a decimal digest. Compare only complete log records.
        const snapshots = text => [...text.matchAll(/Skirmball snapshot tick=(\d+) digest=(\d+)(?=\r?\n)/g)]
            .map(sample => [Number(sample[1]),sample[2]]);
        const digestByTick = new Map(snapshots(host));
        for (const [index,path] of logs.entries()) {
            if (passingDrill) {
                const practice = [...(await logText(path)).matchAll(/Skirmball practice seat=(\d+) seq=(\d+) ack=(\d+) tick=(\d+) active=(\d+) move=(-?\d+),(-?\d+) robots=(-?\d+) score=(\d+)-(\d+)/g)];
                if (!practice.length) throw new Error('No practice input samples on device '+index);
                // The drill requests one combat robot. Service robots spawn independently as the court gets dirty or players fall.
                const maximumCombat = matchFilm || matchplay ? 12 : 1;
                const maximumFleet = maximumCombat + 1 + homeSize + awaySize; // one cleaner and one ambulance per participant
                for (const row of practice) {
                    const [seat, , , tick, , , , robots, home, away] = row.slice(1).map(Number);
                    if (seat >= homeSize + awaySize || robots < 0 || robots > maximumFleet || home > 20 || away > 20) {
                        throw new Error('Invalid practice state on device '+index+' at tick '+tick+
                            ' (seat '+seat+', fleet '+robots+', score '+home+'-'+away+')');
                    }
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
        refereeProcess = liveRefereeSample ? await liveRefereeSample : await measureReferee(5);
        if (refereeProcess.error || refereeProcess.windows?.error) throw new Error(refereeProcess.error ?? refereeProcess.windows.error);
        if (liveRefereeSample && (await logText(logs[displayDevice])).includes('display trace interrupted by focus loss')) {
            refereeProcess.phase = 'includes-discarded-focus-interval';
        }
        const timing = /Skirmball referee timing tick=(\d+) rate=([\d.]+) frame_p50_ms=([\d.]+) frame_p99_ms=([\d.]+) frame_max_ms=([\d.]+) over20=(\d+) catchups=(\d+) rules_max_ms=([\d.]+)(?: processing_per_tick_ms=([\d.]+))?/g;
        const refereeLog = await logText(serverLog);
        const work = new Map([...refereeLog.matchAll(/Skirmball referee work tick=(\d+) packets=(\d+) wire_samples=(\d+) queue_ms=([\d.]+) consume_ms=([\d.]+) simulation_ms=([\d.]+) snapshot_ms=([\d.]+)/g)].map(row => {
            const [tick,packets,wireSamples,queueMs,consumeMs,simulationMs,snapshotMs] = row.slice(1).map(Number);
            return [tick,{packets,wireSamples,queueMs,consumeMs,simulationMs,snapshotMs}];
        }));
        const projection = new Map([...refereeLog.matchAll(/Skirmball referee projection tick=(\d+) simulation_cpu_ms=([\d.]+) rig_wall_ms=([\d.]+) rig_cpu_ms=([\d.]+) socket_cpu_ms=([\d.]+) pose_steps=(\d+) socket_requests=(\d+)/g)].map(row => {
            const [tick,simulationCpuMs,rigWallMs,rigCpuMs,socketCpuMs,poseSteps,socketRequests] = row.slice(1).map(Number);
            return [tick,{simulationCpuMs,rigWallMs,rigCpuMs,socketCpuMs,poseSteps,socketRequests}];
        }));
        refereeTiming = [...refereeLog.matchAll(timing)].map(match=> {
            const [tick,rate,median,p99,max,over20,catchups,rulesMax,processingPerTickMs]=match.slice(1).map(Number);
            return {tick,rate,median,p99,max,over20,catchups,rulesMax,processingPerTickMs,work:work.get(tick),projection:projection.get(tick)};
        });
        if (!refereeTiming.length) throw new Error('Missing native referee timing samples');
    }
    const result = {mode, profile, layout, homeSize, awaySize, networkingMode, transport, seed, seats, clients, matchedSnapshots, snapshotWindows, inputRates, preparedFrames, lockerVisits, ordnanceStates, ordnanceImages, remoteMenuResult, observerGaps, resultPanel, gamepadResult, interrupted, healing, visualRecording, motionResult, displayResult, osDisplay, refereeProcess, refereeTiming, links: links.map(route => route.measure()), logs: output};
    if (matchplay && process.env.SKIRMBALL_REFEREE_INPUT_TRACE === '1') {
        const {firstTick, lastTick} = displayResult.frameDelivery;
        result.retireRepeatedInputs = retireRepeatedInputs === '1';
        result.refereeInputPlayout = reviewRefereeInput(await logText(serverLog), firstTick, lastTick);
        if (result.refereeInputPlayout.length !== clients.length) throw new Error('Incomplete referee input queue evidence');
    }
    await closeLinks();
    await writeFile(resolve(output, 'result.json'), JSON.stringify(result, null, 2));
    console.log(JSON.stringify(result));
    }
} catch (error) {
    await writeFile(resolve(output,'failure.json'),JSON.stringify({
        mode,profile,layout,networkingMode,address,logs:output,reason:error.message,links:links.map(route=>route.measure())
    },null,2));
    console.error(JSON.stringify({profile, logs:output, reason:error.stderr?.trim().split(/\r?\n/).at(-1) || error.message}));
    throw error;
} finally {
    const cleanupError = await closeLinks().then(()=>undefined,error=>error);
    if (mode === 'linux-dedicated') {
        const pid = (await logText(pidFile)).trim();
        if (/^\d+$/.test(pid)) {
            const {stdout} = await execute('wsl.exe',['-d','Ubuntu-26.04','--exec','readlink','/proc/'+pid+'/exe'],
                {windowsHide:true}).catch(() => ({stdout:''}));
            if (stdout.trim() === linuxBinary) {
                await execute('wsl.exe',['-d','Ubuntu-26.04','--exec','kill','-TERM',pid],{windowsHide:true});
                if (refereeCpuTrace) {
                    const deadline = Date.now()+10000;
                    while (Date.now() < deadline) {
                        const current = await execute('wsl.exe',['-d','Ubuntu-26.04','--exec','readlink','/proc/'+pid+'/exe'],
                            {windowsHide:true}).catch(() => ({stdout:''}));
                        if (current.stdout.trim() !== linuxBinary) break;
                        await delay(100);
                    }
                }
            }
        }
    }
    for (const child of children.reverse()) if (child.exitCode === null) child.kill();
    if (nativeLogDir && await stat(serverLog).catch(()=>null)) {
        await copyFile(serverLog, archivedServerLog);
        if (refereeCpuTrace) {
            const trace = nativeLogDir+'/referee.utrace';
            await copyFile('//wsl.localhost/Ubuntu-26.04'+trace, resolve(output,'referee.utrace'));
            await execute('wsl.exe', ['-d','Ubuntu-26.04','--exec','rm','--',trace]);
        }
        await execute('wsl.exe', ['-d','Ubuntu-26.04','--exec','rm','--',linuxLog]);
        await execute('wsl.exe', ['-d','Ubuntu-26.04','--exec','rmdir','--',nativeLogDir]);
    }
    if (cleanupError) throw cleanupError;
}
