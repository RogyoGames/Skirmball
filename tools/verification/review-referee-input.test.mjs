import assert from 'node:assert/strict';
import test from 'node:test';
import {reviewRefereeInput} from './review-referee-input.mjs';

test('time spent before the network receive and outside the focused interval is excluded', () => {
    const log = [
        'Skirmball referee input arrival seat=2 seq=12 stamp=9.0000000',
        'Skirmball referee input applied seat=2 seq=12 depth=10 retired=0 tick=15 stamp=9.2000000',
        'Skirmball referee input arrival seat=2 seq=24 stamp=10.0500000',
        'Skirmball referee input applied seat=2 seq=24 depth=4 retired=0 tick=29 stamp=10.0750000',
        'Skirmball referee input applied seat=2 seq=27 depth=5 retired=2 tick=30 stamp=10.0820000'
    ].join('\n');
    const [seat] = reviewRefereeInput(log, 20, 40);
    assert.deepEqual(seat, {seat:2,residenceMs:{samples:1,median:25,p95:25,maximum:25},
        depth:{samples:1,median:4,p95:4,maximum:4},retired:2});
    assert.throws(() => reviewRefereeInput(log.replace('seq=24 stamp=10.050','seq=48 stamp=10.050'), 20, 40));
});
