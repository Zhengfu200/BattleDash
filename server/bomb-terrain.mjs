import { readFileSync } from 'node:fs';

const arenaFiles = [
    null,
    'grand-arena/BD-Grand-Arena-v1.transfer.json',
    'arena-67/BD-Arena-67.transfer.json',
    'arena-91/BD-Arena-91.transfer.json',
];
const tileIds = new Set([1, 83, 70, 71, 1826]);
const jetpackObjects = new Map([
    [1, [15, 15]], [70, [15, 15]], [71, [15, 15]], [83, [15, 15]], [467, [15, 15]],
    [8, [15, 12]], [918, [24, 24]], [1705, [41, 41, true]],
]);
const spikeId = 8;
const worldYOffset = 90;
const cached = new Map();

function terrainForMap(mapId, jetpack) {
    const key = `${mapId}:${jetpack}`;
    if (cached.has(key)) return cached.get(key);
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
        if (object[121]) continue;
        const id = object[1];
        const dimensions = jetpack ? jetpackObjects.get(id)
            : tileIds.has(id) || id === spikeId ? [15, id === spikeId ? 12 : 15] : undefined;
        if (!dimensions) continue;
        const scale = object[32] || 1;
        const angle = -(object[6] || 0) * Math.PI / 180;
        terrain.push({
            x: object[2], y: object[3] + worldYOffset,
            halfWidth: dimensions[0] * Math.abs(object[128] || scale),
            halfHeight: dimensions[1] * Math.abs(object[129] || scale),
            cos: Math.cos(angle), sin: Math.sin(angle),
            ...(jetpack ? { id, round: dimensions[2] === true } : {}),
        });
    }
    cached.set(key, terrain);
    return terrain;
}

export const bombTerrainForMap = mapId => terrainForMap(mapId, false);
export const jetpackTerrainForMap = mapId => terrainForMap(mapId, true);
