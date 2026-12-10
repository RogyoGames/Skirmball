import test from 'node:test';
import assert from 'node:assert/strict';
import {readProjectileAuthority, reviewDisplayedFadingRounds, reviewDisplayedFleetRounds} from './review-projectile-motion.mjs';

test('a drawn fleet round is compared on its bounded display clock and transitions remain visible in the report', () => {
    const log = [
        'Skirmball authority projectiles 50 1:10:0:4:-1:0:255:1 2:10:0:3:-1:0:255:4 3:10:0:3:-1:0:255:5',
        'Skirmball authority projectiles 51 1:20:0:4:-1:0:255:1 2:20:0:3:0:0:255:4',
        'Skirmball authority projectiles 52 1:30:0:4:-1:0:255:1 2:30:0:3:0:0:255:4',
        'Skirmball authority projectiles 53 1:40:0:4:-1:0:255:1',
    ].join('\n');
    const truth = readProjectileAuthority(log,50,53);
    const points = Buffer.alloc(36);
    function at(index,id,x) { points.writeUInt32LE(id,index*12); points.writeFloatLE(x,index*12+4); }
    at(0,1,.25); at(1,2,.1); at(2,3,.12);
    const frame = {ready:1, latest:50, tick:50, motion:51.5, offset:0, robots:0, shots:3};
    const report = reviewDisplayedFleetRounds(truth,[frame],points,3);
    assert.deepEqual([report.advanced, report.changed, report.expired, report.advancedAcrossTransition], [1,1,1,1]);
    assert.equal(report.displayed.meanCm,0);
    assert.equal(report.held.meanCm,15);
    frame.motion = 60;
    frame.shots = 1;
    assert.equal(reviewDisplayedFleetRounds(truth,[frame],points,3).displayed.meanCm,15);
    frame.latest = 51;
    assert.equal(reviewDisplayedFleetRounds(truth,[frame],points,3).emptyFrames,0);
});

test('fading positions exclude active shots, grenades and samples after disappearance', () => {
    const log = [
        'Skirmball authority projectiles 50 1:10:0:2:0:0:248:1 2:10:0:1:0:0:248:1 3:10:0:3:0:0:255:1 4:10:0:2:0:0:5:1',
        'Skirmball authority projectiles 51 1:22:0:2:0:0:239:1 2:20:0:1:0:0:200:1 3:20:0:3:0:0:245:1',
    ].join('\n');
    const points = Buffer.alloc(48);
    for (let i=0; i<4; ++i) {
        points.writeUInt32LE(i+1,i*12);
        points.writeFloatLE(.22,i*12+4);
    }
    const frame = {ready:1, latest:50, tick:50, motion:51, offset:0, robots:0, shots:4};
    const report = reviewDisplayedFadingRounds(readProjectileAuthority(log,50,51),[frame],points,6);
    assert.deepEqual([report.advanced, report.expired, report.distinctRounds], [1,1,2]);
    assert.equal(report.displayed.meanCm,0);
    assert.equal(report.held.meanCm,12);
});
