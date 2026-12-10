// Identify a repeated confirmed time while the same robot or projectile visibly moves across the gap.
export function inspectWorldHolds(columns, lines) {
    const fields = ['view_tick', 'latest_tick', 'game_frame_ms', 'court_ready', 'robot_id', 'robot_x', 'robot_y',
        'shot_id', 'shot_x', 'shot_y'];
    const indices = fields.map(field => columns.indexOf(field));
    if (indices.includes(-1)) throw new Error('Object and presentation-clock samples are required');
    const rows = lines.map(line => {
        const cells = line.split(',');
        return indices.map(i => Number(cells[i]));
    });
    const result = {robot:{count:0, longest:null}, projectile:{count:0, longest:null}};
    for (let first = 0; first + 2 < rows.length; ) {
        let last = first;
        const tick = rows[first][0];
        while (last + 1 < rows.length && rows[last + 1][0] === tick && rows[last + 1][3]) ++last;
        if (last > first && first > 0 && last + 1 < rows.length && rows[first][3] && tick >= 0) {
            for (const [kind, field] of [['robot', 4], ['projectile', 7]]) {
                const id = rows[first][field];
                if (!id) continue;
                // At each edge, find centimeters of travel on a continuous track with unchanged identity.
                const moved = (at, direction) => {
                    let elapsed = 0;
                    while (true) {
                        const next = at + direction;
                        if (!rows[next] || rows[next][field] !== id || !rows[next][3]) return false;
                        elapsed += rows[direction > 0 ? next : at][2];
                        if (elapsed > 75) return false;
                        if (Math.hypot(rows[next][field+1] - rows[first][field+1],
                            rows[next][field+2] - rows[first][field+2]) >= .02) return true;
                        at = next;
                    }
                };
                if (rows[last][field] !== id || !moved(first, -1) || !moved(last, 1)) continue;
                const held = rows.slice(first+1,last+1);
                if (held.some(row => row[field] !== id || row[field+1] !== rows[first][field+1] ||
                    row[field+2] !== rows[first][field+2])) continue;
                const ms = held.reduce((total,row) => total + row[2], 0);
                const item = result[kind];
                ++item.count;
                if (!item.longest || item.longest.ms < ms) item.longest = {ms:Number(ms.toFixed(3)), tick, id,
                    latestAtHold:rows[last][1], frames:last-first};
            }
        }
        first = last+1;
    }
    return result;
}
