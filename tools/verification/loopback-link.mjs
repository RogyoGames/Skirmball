import dgram from 'node:dgram';
import { once } from 'node:events';

const pessimistic = {latency: [12, 24, 35, 45, 55, 65, 75, 85], jitter: 25, loss: .02, burst: true, duplicate: .015, reorder: .04};

// Per-device lab assumptions: one-way delay/jitter in milliseconds and per-datagram probabilities.
export const simulatedPlayerLinks = [
    {latency:[12],jitter:2,loss:0},
    {latency:[16],jitter:3,loss:.001},
    {latency:[24],jitter:4,loss:.002},
    {latency:[29],jitter:5,loss:.003},
    {latency:[35],jitter:6,loss:.004},
    {latency:[45],jitter:8,loss:.005,reorder:.002},
    {latency:[58],jitter:10,loss:.008,reorder:.005},
    {latency:[72],jitter:12,loss:.01,reorder:.01}
];

export const profiles = {
    clean: {latency: [0, 0]},
    pessimistic,
    'severe-eight': {latency:[25,45,65,85,105,125,145,165], jitter:40, loss:.045, burst:true, duplicate:.02, reorder:.08},
    'pessimistic-duel': {...pessimistic, latency:[12,85]},
    balanced: {latency: [30, 30]},
    asymmetric: {latency: [10, 50]},
    reversed: {latency: [50, 10]},
    loss: {latency: [10, 50], loss: .02},
    unstable: {latency: [30, 50], jitter: 25, burst: true, duplicate: .015, reorder: .04}
};

// Each client has a separate upstream socket, as it would behind a home router.
export async function connectLink(server, port, profile, clientIndex, seed, bridge, traceDownstream = false) {
    const front = dgram.createSocket('udp4');
    const back = bridge ? undefined : dgram.createSocket('udp4');
    const timers = new Set();
    const counts = {up: 0, down: 0, upBytes: 0, downBytes: 0, dropped: 0, duplicates: 0, reordered: 0};
    const delivery = Object.fromEntries(['up','down'].map(key=>[key,{sent:0,dropped:0,totalMs:0,maxMs:0,
        highestDelivered:0, outOfOrderOriginals:0, maxOvertakenBy:0, bins:new Uint32Array(1001)}]));
    const downstreamTrace = traceDownstream ? [] : null;
    const datagramSizes = {up:new Map(), down:new Map()};
    let peer;
    let blackoutUntil = 0;
    let blackoutDrops = 0;
    let downBlackoutUntil = 0;
    let downBlackoutDrops = 0;
    function random() {
        seed = (Math.imul(seed, 1664525) + 1013904223) >>> 0;
        return seed / 4294967296;
    }
    function forward(data, direction, send) {
        const receivedAt = performance.now();
        const meter = delivery[direction];
        const conditions = profile[direction] ?? profile;
        const index = ++counts[direction];
        counts[direction + 'Bytes'] += data.length;
        const sizes = datagramSizes[direction];
        sizes.set(data.length, (sizes.get(data.length) ?? 0) + 1);
        if ((conditions.burst && index % 151 >= 148) || random() < (conditions.loss || 0)) {
            ++meter.dropped;
            ++counts.dropped;
            return;
        }
        if (performance.now() < blackoutUntil) {
            ++blackoutDrops;
            ++meter.dropped;
            ++counts.dropped;
            return;
        }
        let wait = conditions.latency[clientIndex % conditions.latency.length] + (random() * 2 - 1) * (conditions.jitter || 0);
        if (random() < (conditions.reorder || 0)) { wait += 90; ++counts.reordered; }
        let seen = false;
        function transmit() {
            if (direction === 'down' && performance.now() < downBlackoutUntil) {
                ++downBlackoutDrops;
                ++meter.dropped;
                ++counts.dropped;
            } else {
                const elapsedMs = performance.now()-receivedAt;
                if (!seen) {
                    const overtakenBy = meter.highestDelivered - index;
                    if (overtakenBy > 0) {
                        ++meter.outOfOrderOriginals;
                        meter.maxOvertakenBy = Math.max(meter.maxOvertakenBy, overtakenBy);
                    }
                    meter.highestDelivered = Math.max(meter.highestDelivered, index);
                }
                if (downstreamTrace && direction === 'down') {
                    downstreamTrace.push([Number(process.hrtime.bigint() / 100n), index, data.length, Number(seen),
                        Math.max(0, meter.highestDelivered - index)]);
                }
                seen = true;
                ++meter.sent;
                meter.totalMs += elapsedMs;
                meter.maxMs = Math.max(meter.maxMs, elapsedMs);
                ++meter.bins[Math.min(1000,Math.ceil(elapsedMs))];
                send();
            }
        }
        function deliver(ms) {
            if (ms <= 0) { transmit(); return; }
            const timer = setTimeout(() => { timers.delete(timer); transmit(); }, ms);
            timers.add(timer);
        }
        deliver(wait);
        if (random() < (conditions.duplicate || 0)) { ++counts.duplicates; deliver(wait + 7); }
    }
    front.on('message', (data, origin) => {
        if (peer && (peer.port !== origin.port || peer.address !== origin.address)) return;
        peer = origin;
        forward(data, 'up', () => bridge ? bridge.send(clientIndex, data) : back.send(data, port, server));
    });
    function downstream(data) {
        if (peer) forward(data, 'down', () => front.send(data, peer.port, peer.address));
    }
    if (bridge) bridge.attach(clientIndex, downstream);
    else back.on('message', (data, origin) => {
        if (origin.port === port && origin.address === server) downstream(data);
    });
    for (const socket of back ? [front, back] : [front]) {
        const bound = once(socket, 'listening');
        socket.bind(0, socket === front ? '127.0.0.1' : '0.0.0.0');
        await bound;
    }
    const openedAt = performance.now();
    function measure() {
        const elapsedSeconds = (performance.now() - openedAt) / 1000;
        const deliveryByDirection = Object.fromEntries(Object.entries(delivery).map(([name,meter])=>{
            let count = 0;
            const p95Bin = meter.bins.findIndex(amount=>{ count += amount; return count >= meter.sent*.95; });
            const sizes = [...datagramSizes[name]].sort(([a],[b]) => a-b);
            let seen = 0;
            const p95Bytes = sizes.find(([,amount]) => (seen += amount) >= counts[name] * .95)?.[0] ?? 0;
            return [name,{sent:meter.sent,dropped:meter.dropped,outOfOrderOriginals:meter.outOfOrderOriginals,
                maxOvertakenBy:meter.maxOvertakenBy,receivedDatagramP95Bytes:p95Bytes,
                receivedDatagramMaxBytes:sizes.at(-1)?.[0] ?? 0, meanProxyMs:meter.sent ? meter.totalMs/meter.sent : null,
                p95ProxyUpperBoundMs:meter.sent && p95Bin < 1000 ? p95Bin : null, maxProxyMs:meter.maxMs}];
        }));
        return {device:clientIndex,...counts,elapsedSeconds,deliveryByDirection,
            upBytesPerSecond:counts.upBytes/elapsedSeconds,downBytesPerSecond:counts.downBytes/elapsedSeconds};
    }
    return {port: front.address().port, counts, measure, downstreamTrace,
        interrupt(milliseconds) { blackoutUntil = performance.now() + milliseconds; },
        interruptedDatagrams() { return blackoutDrops; },
        interruptDownstream(milliseconds) { downBlackoutUntil = performance.now() + milliseconds; },
        discardedDownstream() { return downBlackoutDrops; },
        close() {
        for (const timer of timers) clearTimeout(timer);
        front.close();
        if (bridge) bridge.detach(clientIndex);
        else back.close();
    }};
}
