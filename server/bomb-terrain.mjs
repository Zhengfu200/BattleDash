import { readFileSync } from 'node:fs';

const arenaFiles = [
    null,
    'grand-arena/BD-Grand-Arena-v1.transfer.json',
    'arena-67/BD-Arena-67.transfer.json',
    'arena-91/BD-Arena-91.transfer.json',
];
const tileIds = new Set([1, 83, 70, 71, 1826]);
const spikeId = 8;
const worldYOffset = 90;
const cached = new Map();

export function bombTerrainForMap(mapId) {
    if (cached.has(mapId)) return cached.get(mapId);
    const path = arenaFiles[mapId];
    if (!path) return [];
    const bundled = new URL(path.split('/').at(-1), import.meta.url);
    let json;
    try {
        json = readFileSync(bundled, 'utf8');
    } catch (error) {
        if (error.code !== 'ENOENT') throw error;
        json = readFileSync(new URL(`../maps/${path}`, import.meta.url), 'utf8');
    }
    const [, ...objects] = JSON.parse(json).source.split(';');
    const terrain = [];
    for (const record of objects) {
        const values = record.split(',');
        const object = {};
        for (let i = 0; i + 1 < values.length; i += 2) object[values[i]] = +values[i + 1];
        if (object[121] || (!tileIds.has(object[1]) && object[1] !== spikeId)) continue;
        const scale = object[32] || 1;
        const angle = -(object[6] || 0) * Math.PI / 180;
        terrain.push({
            x: object[2], y: object[3] + worldYOffset,
            halfWidth: 15 * Math.abs(object[128] || scale),
            halfHeight: (object[1] === spikeId ? 12 : 15) * Math.abs(object[129] || scale),
            cos: Math.cos(angle), sin: Math.sin(angle),
        });
    }
    cached.set(mapId, terrain);
    return terrain;
}
