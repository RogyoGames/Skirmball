import {spawn} from 'node:child_process';
import {mkdir, readFile, writeFile} from 'node:fs/promises';
import {resolve} from 'node:path';
import {once} from 'node:events';
import {matchConditions} from './match-conditions.mjs';

// Each observer gets the desktop, UDP ports and machine exclusively for its entire match.
const [client, referee, ...selection] = process.argv.slice(2);
if (!client || !referee) throw new Error('Supply the Windows client and the native Linux referee executable');
const profiles = selection.length ? selection : Object.keys(matchConditions);
if (profiles.some(name => !Object.hasOwn(matchConditions, name))) throw new Error('Unknown match condition');
const root = resolve(import.meta.dirname, '../..');
const output = resolve(root, 'local/validation', 'match-matrix-'+Date.now());
await mkdir(output, {recursive:true});
const results = [];
async function runMatch(profile, attempt) {
    const child = spawn(process.execPath, [resolve(import.meta.dirname, 'local-network.mjs'), resolve(client),
        'linux-dedicated', referee, profile, '0/0/0/0/1/1/1/1', 'verify-matchplay'],
        {cwd:root, windowsHide:true, env:{...process.env, SKIRMBALL_WSL_LOOPBACK:'1'}, stdio:['ignore','pipe','pipe']});
    let stdout = '', stderr = '';
    child.stdout.on('data', data => { stdout += data; });
    child.stderr.on('data', data => { stderr += data; });
    const [exitCode] = await once(child, 'close');
    await writeFile(resolve(output, profile+(attempt === 1 ? '' : '-retry')+'.log'), stdout+stderr);
    const outcome = {profile,exitCode};
    if (exitCode === 0) {
        const run = JSON.parse(stdout.trim().split(/\r?\n/).at(-1));
        const game = JSON.parse(await readFile(resolve(run.logs, 'result.json'), 'utf8'));
        const {displayDevice, foregroundFrames,fullInterval,remote,situations,owner,onScreenHistogram} = game.displayResult;
        if (!foregroundFrames || foregroundFrames !== fullInterval.frames || game.matchedSnapshots.length !== 8) {
            throw new Error('Incomplete foreground or network evidence for '+profile);
        }
        Object.assign(outcome, {logs:game.logs,frames:foregroundFrames,averageFps:fullInterval.averageFps,onScreenHistogram,
            visibleRemoteRigs:game.displayResult.visibleRemoteRigs,
            measuredInputRates:game.displayResult.matchplay?.inputCadence?.seats.map(seat => [seat.minimumHz,seat.maximumHz]),
            fpsPerCompleteSecond:game.displayResult.fpsPerCompleteSecond, framesOverBudget:fullInterval.over8_33ms,
            frameMsP99:fullInterval.p99Ms,maxMs:fullInterval.maximumMs,
            poseHoldMs:remote.longestHeldMovingPoseMs,phaseMismatches:remote.phaseMismatches,actions:situations?.counts ?? remote.actions,
            observerRoute:game.links[displayDevice].deliveryByDirection, ownerReceipt:owner?.inputToCumulativeReceipt,
            ownerTrail:owner?.inputToDrawnTrail, ownerDashPresses:owner?.dashPresses, ownerBeforeReceipt:owner?.beforeReceipt});
    } else {
        const lines = stderr.trim().split(/\r?\n/);
        const receipt = lines.find(line => line.startsWith('{"profile":'));
        if (receipt) {
            const {logs,reason} = JSON.parse(receipt);
            Object.assign(outcome, {logs,error:reason});
        } else {
            outcome.error = lines.find(line => line.startsWith('Error:')) ?? stderr.slice(-600);
        }
    }
    return outcome;
}

for (const profile of profiles) {
    let outcome = await runMatch(profile, 1);
    // Keep the interrupted sample for diagnosis. The next match must provide a complete foreground interval.
    if (outcome.exitCode !== 0 && outcome.logs && outcome.error?.startsWith('Expected /Skirmball display probe ')) {
        const seat = process.env.SKIRMBALL_DISPLAY_DEVICE ?? '7';
        const gameLog = await readFile(resolve(outcome.logs, 'client-'+seat+'.log'), 'utf8');
        if (gameLog.includes('display trace interrupted by focus loss')) {
            const discarded = outcome;
            await writeFile(resolve(output, profile+'-interrupted.json'), JSON.stringify(discarded, null, 2));
            outcome = await runMatch(profile, 2);
            outcome.discardedFocusAttempt = discarded.logs;
        }
    }
    results.push(outcome);
    await writeFile(resolve(output,'results.json'), JSON.stringify(results,null,2));
    console.log(JSON.stringify(outcome));
}
console.log(output);
if (results.some(result => result.exitCode !== 0)) process.exitCode = 1;
