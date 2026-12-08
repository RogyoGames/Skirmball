import {spawn} from 'node:child_process';
import {once} from 'node:events';

// Both game endpoints use ordinary loopback UDP. WSL's stdio carries framed datagrams across the VM boundary.
export async function openWslGameLoopback(script, port = 17777) {
    const child = spawn('wsl.exe', ['-d','Ubuntu-26.04','--exec','python3','-B',script,String(port)],
        {windowsHide:true, stdio:['pipe','pipe','pipe']});
    const finished = once(child, 'close');
    const receivers = new Map();
    const roundTrips = [];
    let incoming = Buffer.alloc(0), dropped = 0, diagnostics = '', pong;
    child.stderr.on('data', chunk => { diagnostics = (diagnostics + chunk.toString()).slice(-1024); });
    child.stdin.on('error', () => {});
    child.stdout.on('data', chunk => {
        incoming = Buffer.concat([incoming,chunk]);
        let cursor = 0;
        while (incoming.length - cursor >= 3) {
            const seat = incoming[cursor], size = incoming.readUInt16BE(cursor+1);
            if (incoming.length - cursor < size + 3) break;
            const data = incoming.subarray(cursor+3, cursor+3+size);
            if (seat === 255) pong?.(data);
            else receivers.get(seat)?.(data);
            cursor += 3+size;
        }
        incoming = incoming.subarray(cursor);
    });
    function send(seat, data) {
        if (child.stdin.destroyed || child.stdin.writableLength > 256*1024) { ++dropped; return; }
        const packet = Buffer.allocUnsafe(data.length+3);
        packet[0] = seat;
        packet.writeUInt16BE(data.length,1);
        data.copy(packet,3);
        child.stdin.write(packet);
    }
    try {
        for (let i=0; i<17; ++i) {
            const started = performance.now();
            await new Promise((resolve,reject) => {
                const timer = setTimeout(()=>reject(new Error('WSL loopback handshake timed out')),10000);
                pong = data => { if (data.length === 1 && data[0] === i) { clearTimeout(timer); resolve(); } };
                send(255, Buffer.from([i]));
            });
            if (i) roundTrips.push(performance.now()-started);
        }
    } catch (error) { child.stdin.end(); await finished; throw error; }
    pong = undefined;
    roundTrips.sort((a,b)=>a-b);
    const measurements = {transport:'wsl-stdio-loopback-udp', warmEchoP50Ms:roundTrips[7],
        warmEchoP95Ms:roundTrips[15], windowsQueueDrops:0, linuxQueueDrops:null};
    return {
        attach(seat, receive) { receivers.set(seat,receive); },
        detach(seat) { receivers.delete(seat); },
        send, measurements,
        async close() {
            child.stdin.end();
            const [code] = await finished;
            measurements.windowsQueueDrops = dropped;
            const report = /relay_drops=(\d+)/.exec(diagnostics);
            measurements.linuxQueueDrops = report ? Number(report[1]) : null;
            if (code !== 0 || !report || dropped || measurements.linuxQueueDrops) throw new Error('WSL game relay lost data');
        }
    };
}
