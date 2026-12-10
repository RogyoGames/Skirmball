import assert from 'node:assert/strict';
import {mkdtemp, rm, rmdir, writeFile} from 'node:fs/promises';
import {tmpdir} from 'node:os';
import {join} from 'node:path';
import test from 'node:test';
import {compareRobotAuthority, inspectCourtMotion} from './court-motion.mjs';

test('a clock stall includes the second moving robot and excludes resting or replaced tracks', async () => {
    const folder=await mkdtemp(join(tmpdir(),'skirmball-court-'));
    const binary=join(folder,'samples.bin'), csv=join(folder,'frames.csv');
    const ticks=[10,11,12,12,12,13,14], x=[0,.03,.06,.06,.06,.09,.12];
    const records=ticks.map((_,i)=>[[5,0,0],[17,x[i],0],[i<4 ? 21 : 22,x[i],.5]]);
    const ranges=records.length, points=ranges*3, body=12+12*ranges;
    const bytes=Buffer.alloc(body+12*points);
    [0x314d4353,ranges,points].forEach((value,i)=>bytes.writeUInt32LE(value,4*i));
    for (let frame=0; frame<ranges; ++frame) {
        const offset=12+frame*12;
        [frame,2,1].forEach((value,i)=>bytes.writeUInt32LE(value,offset+4*i));
        for (const [i,[id,px,py]] of records[frame].entries()) {
            const at=body+12*(3*frame+i);
            bytes.writeUInt32LE(id,at); bytes.writeFloatLE(px,at+4); bytes.writeFloatLE(py,at+8);
        }
    }
    try {
        await writeFile(binary,bytes);
        await writeFile(csv,'view_tick,latest_tick,game_frame_ms,court_ready\n'+ticks.map(t=>[t,t+1,5,1].join(',')).join('\n'));
        const sample=await inspectCourtMotion(binary,csv);
        assert.equal(sample.robot.uniqueIds,2);
        assert.equal(sample.robot.count,1);
        assert.deepEqual(sample.robot.longest,{id:17,tick:12,latestAtHold:13,ms:10,frames:2});
        assert.equal(sample.projectile.uniqueIds,2);
        assert.equal(sample.projectile.count,0);
        await writeFile(csv,'view_tick,latest_tick,game_frame_ms,court_ready\n'+ticks.map((_,i)=>[i,i+1,10,1].join(',')).join('\n'));
        const movingClock=await inspectCourtMotion(binary,csv);
        assert.equal(movingClock.robot.count,0);
        assert.equal(movingClock.advancingClock.robot.over16_67,1);
        assert.equal(movingClock.advancingClock.robot.longest.ms,20);
        assert.equal(movingClock.advancingClock.projectile.over16_67,0);
        // Same actor moves for one frame after the clock stalls, then genuinely freezes.
        await writeFile(csv,'view_tick,latest_tick,game_frame_ms,court_ready\n'+[10,12,12,12,12,13,14].map(t=>[t,14,10,1].join(',')).join('\n'));
        const partial = await inspectCourtMotion(binary,csv);
        assert.equal(partial.robot.count,0);
        assert.equal(partial.starvedClock.robot.longest.ms,20);
        assert.equal(partial.starvedClock.robot.longest.id,17);
        const runs=movingClock.advancingClock.robot.runs;
        const log=[2,3,4].map(t=>'Skirmball authority robots '+t+' 17:6:0').join('\n');
        assert.equal(compareRobotAuthority(runs,log).stationaryWithin2Cm,1);
        assert.equal(compareRobotAuthority(runs,log.replace('3 17:6:0','3 17:11:0')).diverged,1);
        assert.equal(compareRobotAuthority(runs,log.replace('3 17:6:0','3')).insufficient,1);

        bytes.writeUInt32LE(0x324d4353,0);
        const opacity=Buffer.from(ticks.map(t=>250-t*3));
        await writeFile(binary,Buffer.concat([bytes,opacity]));
        await writeFile(csv,'view_tick,latest_tick,game_frame_ms,court_ready,motion_tick\n'+ticks.map(t=>[t,t,5,1,t+1].join(',')).join('\n'));
        const truth=new Map(Array.from({length:6},(_,i)=>{
            const tick=i+10;
            return [tick,new Map([21,22].map(id=>[id,{x:0,y:50,style:2,born:1,team:0,heading:1,fade:250-tick*3}]))];
        }));
        const fading=await inspectCourtMotion(binary,csv,truth,6);
        assert.equal(fading.displayedFadingRounds.opacity.samples,ranges);
        assert.equal(fading.displayedFadingRounds.opacity.meanByteError,3);

        const header = Buffer.alloc(16), hidden = Buffer.alloc(3*8);
        [0x334d4353,ranges,points,3].forEach((value,i)=>header.writeUInt32LE(value,4*i));
        [0,1,2].forEach(i=>{
            hidden.writeUInt32LE(i,i*8);
            hidden.writeUInt32LE(30+i,i*8+4);
            truth.get(ticks[i]).set(30+i,{...truth.get(ticks[i]).get(21)});
        });
        truth.get(12).set(31,{...truth.get(12).get(21)});
        await writeFile(binary,Buffer.concat([header,bytes.subarray(12),opacity,hidden]));
        const withHidden=await inspectCourtMotion(binary,csv,truth,6);
        assert.deepEqual(withHidden.displayedFadingRounds.hidden,
            {absent:2,transition:0,stillPresent:1,maxExpectedOpacity:214});
        hidden.writeUInt32LE(ranges,16);
        await writeFile(binary,Buffer.concat([header,bytes.subarray(12),opacity,hidden]));
        await assert.rejects(inspectCourtMotion(binary,csv,truth,6),/Invalid hidden projectile frame/);
        await writeFile(binary,Buffer.concat([bytes,opacity.subarray(1)]));
        await assert.rejects(inspectCourtMotion(binary,csv,truth,6),/Missing court samples/);
    } finally {
        await rm(binary,{force:true}); await rm(csv,{force:true});
        await rmdir(folder);
    }
});
