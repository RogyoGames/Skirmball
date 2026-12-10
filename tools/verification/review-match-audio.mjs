// Inspect the voices actually started by the focused client after duplicate and cooldown suppression.
const reference = {
    rifle: [.048, .32, 3], dash: [.13, .26, 1], salvo: [.2, .33, 1], armor: [.08, .17, 3],
    crowd_swell: [1, .6, 1], gate: [.5, .26, 1], rapid: [.12, .25, 2], heavy: [.22, .39, 2], plasma: [.45, .36, 1]
};

export function reviewMatchAudio(log) {
    const groups = {};
    for (const match of log.matchAll(/Skirmball voice sound=(\w+) sequence=(\d+) time=([\d.]+) gain=([\d.]+) pan=([-\d.]+)/g)) {
        const [,sound,serial,clock,gain,pan] = match;
        const family = sound.replace(/_\d+$/, '');
        if (!Object.hasOwn(reference, family)) throw new Error('Unrecognised match voice '+sound);
        const [interval, volume, variants] = reference[family];
        const state = groups[family] ??= {count:0,lastSeconds:null};
        const sequence = Number(serial), seconds = Number(clock);
        const expected = variants > 1 ? family+'_'+(1+sequence%variants) : family;
        if (sequence !== state.count%600 || sound !== expected) throw new Error('Unexpected variant or sequence for '+sound);
        if (state.lastSeconds !== null && seconds-state.lastSeconds < interval-.00001) throw new Error('Voice repeated inside its cooldown: '+sound);
        const levels = family === 'armor' ? [.65,1] : [({rifle:.8,gate:.85})[family] ?? 1];
        if (!levels.some(level => Math.abs(Number(gain)-volume*level)<.0001) || Math.abs(Number(pan))>.8001) {
            throw new Error('Unexpected match voice gain or stereo pan for '+sound);
        }
        ++state.count;
        state.lastSeconds = seconds;
    }
    if (!Object.keys(groups).length) throw new Error('No playback from the audio-enabled match client');
    return Object.fromEntries(Object.entries(groups).map(([name,state])=>[name,state.count]));
}
