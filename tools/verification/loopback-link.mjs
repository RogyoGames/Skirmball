import dgram from 'node:dgram';
import { once } from 'node:events';

export const profiles = {
    clean: {latency: [0, 0]},
    balanced: {latency: [30, 30]},
    asymmetric: {latency: [10, 50]},
    reversed: {latency: [50, 10]},
    loss: {latency: [10, 50], loss: .02},
    unstable: {latency: [30, 50], jitter: 25, burst: true, duplicate: .015, reorder: .04}
};

// Each client has a separate upstream socket, as it would behind a home router.
export async function connectLink(server, port, profile, clientIndex, seed) {
    const front = dgram.createSocket('udp4');
    const back = dgram.createSocket('udp4');
    const timers = new Set();
    const counts = {up: 0, down: 0, upBytes: 0, downBytes: 0, dropped: 0, duplicates: 0, reordered: 0};
    let peer;
    let blackoutUntil = 0;
    let blackoutDrops = 0;
    function random() {
        seed = (Math.imul(seed, 1664525) + 1013904223) >>> 0;
        return seed / 4294967296;
    }
    function forward(data, direction, send) {
        const index = ++counts[direction];
        counts[direction + 'Bytes'] += data.length;
        if ((profile.burst && index % 151 >= 148) || random() < (profile.loss || 0)) {
            ++counts.dropped;
            return;
        }
        if (performance.now() < blackoutUntil) {
            ++blackoutDrops;
            ++counts.dropped;
            return;
        }
        let wait = profile.latency[clientIndex % 2] + (random() * 2 - 1) * (profile.jitter || 0);
        if (random() < (profile.reorder || 0)) { wait += 90; ++counts.reordered; }
        function deliver(ms) {
            if (ms <= 0) { send(); return; }
            const timer = setTimeout(() => { timers.delete(timer); send(); }, ms);
            timers.add(timer);
        }
        deliver(wait);
        if (random() < (profile.duplicate || 0)) { ++counts.duplicates; deliver(wait + 7); }
    }
    front.on('message', (data, origin) => {
        if (peer && (peer.port !== origin.port || peer.address !== origin.address)) return;
        peer = origin;
        forward(data, 'up', () => back.send(data, port, server));
    });
    back.on('message', (data, origin) => {
        if (!peer || origin.port !== port || origin.address !== server) return;
        forward(data, 'down', () => front.send(data, peer.port, peer.address));
    });
    for (const socket of [front, back]) {
        const bound = once(socket, 'listening');
        socket.bind(0, socket === front ? '127.0.0.1' : '0.0.0.0');
        await bound;
    }
    const openedAt = performance.now();
    function measure() {
        const elapsedSeconds = (performance.now() - openedAt) / 1000;
        return {...counts,elapsedSeconds,upBytesPerSecond:counts.upBytes/elapsedSeconds,downBytesPerSecond:counts.downBytes/elapsedSeconds};
    }
    return {port: front.address().port, counts, measure,
        interrupt(milliseconds) { blackoutUntil = performance.now() + milliseconds; },
        interruptedDatagrams() { return blackoutDrops; },
        close() {
        for (const timer of timers) clearTimeout(timer);
        front.close();
        back.close();
    }};
}
