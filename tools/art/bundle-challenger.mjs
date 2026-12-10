import { mkdir, readFile, writeFile } from 'node:fs/promises';

const bank = new URL('../../assets-bank/', import.meta.url);
const stadium = new URL('viewer/frontend/stadium/match/', bank);
const rescue = new URL('shared/skirmball/rescue/', bank);
const destination = new URL('../../unreal/Content/StadiumMedia/Challenger.txt', import.meta.url);
const modules = [
    'ball-models', 'shell-finishes', 'pass-motion', 'handling',
    'challenger/locomotion-poses', 'challenger/capacity-poses', 'challenger/equipment',
    'challenger/motion', 'challenger/dash', 'challenger/suit-hardware', 'challenger/rig',
    'challenger/capacity-art', 'challenger/soldier', 'uniforms', 'ball-art'
];

const ruleProgram = new URL('../../unreal/Content/StadiumRules/ChallengerGeometry.js', import.meta.url);

async function assemble(geometry) {
    const geometryModules = ['pass-motion', 'handling', 'challenger/locomotion-poses', 'challenger/capacity-poses',
        'challenger/equipment', 'challenger/motion', 'challenger/dash', 'challenger/rig', 'uniforms'];
    const sources = await Promise.all((geometry ? geometryModules : modules).map(async name => {
        const source = await readFile(new URL(name + '.js', stadium), 'utf8');
        return source.replace(/^import .*?;\s*$/gm, '').replace(/^export \{[^}]*\};?\s*$/gm, '');
    }));
    if (!geometry) {
        for (const name of ['fall.js', 'fallen-soldier.js']) {
            sources.push(await readFile(new URL(name, rescue), 'utf8'));
        }
    }
    const adapter = await readFile(new URL('sport-pose.js', import.meta.url), 'utf8');
    let section = '';
    const selected = [];
    for (const line of adapter.split('\n')) {
        if (line === '// @end') {
            if (!section) throw new Error('Unmatched end of Challenger adapter section');
            section = '';
        } else if (line === '// @draw' || line === '// @geometry') {
            const mode = line.slice(4);
            if (section && !(section === 'draw' && mode === 'geometry')) throw new Error('Nested Challenger adapter section');
            section = mode;
        } else if (!section || section === (geometry ? 'geometry' : 'draw')) {
            selected.push(line);
        }
    }
    if (section) throw new Error('Incomplete Challenger adapter section');
    sources.push(selected.join('\n'));
    return sources.join('\n');
}

const options = process.argv.slice(2);
if (options.length === 2 && options[0] === '--geometry') {
    await writeFile(options[1], await assemble(true));
} else if (options.length === 0 || (options.length === 1 && options[0] === '--check')) {
    for (const [file, geometry] of [[destination, false], [ruleProgram, true]]) {
        const program = await assemble(geometry);
        if (options[0] === '--check') {
            if (await readFile(file, 'utf8') !== program) {
                throw new Error('The packaged Challenger program differs from its sources: ' + file.pathname);
            }
        } else {
            await mkdir(new URL('.', file), { recursive: true });
            await writeFile(file, program);
        }
    }
    if (options[0] === '--check') console.log('Both Challenger programs reproduce their shared sources.');
} else {
    throw new Error('Usage: node tools/art/bundle-challenger.mjs [--check | --geometry OUTPUT]');
}
