import assert from 'node:assert/strict';
import { createHash } from 'node:crypto';
import { mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { parseRecord, pack, unpack } from './community-arena.mjs';

const name = 'BD Arena 67';
const electrodynamixTrack = 14;
const originalHash = 'ffbe6bd1c2495578cf299def745910cf7c5d1e85ad11808517a8f8244aa23bb8';
const editorSpawns = [[1695, 375], [2685, 405]];
const ringIds = new Set(['36', '84', '1022']);
const sha256 = text => createHash('sha256').update(text).digest('hex');

export function buildArena67(bytes) {
    assert.equal(sha256(bytes), originalHash, 'Expected the supplied BD arena 67 export');
    const xml = unpack(bytes.toString('utf8'));
    const level = xml.match(/<k>k4<\/k><s>([^<]+)<\/s>/)?.[1];
    assert(level, 'No native level data');
    const [header, ...records] = unpack(level).split(';').filter(Boolean);
    const settings = parseRecord(header);
    assert.deepEqual([settings.kA22, settings.kA2, settings.kA8, settings.kA11], ['1', '0', '0', '0']);

    const start = records.filter(record => parseRecord(record)[1] === '31');
    assert.equal(start.length, 1, 'Expected one editor start position');
    const original = records.filter(record => parseRecord(record)[1] !== '31');
    const runtimeObjects = original.map(record => {
        const object = parseRecord(record);
        if (!ringIds.has(object[1])) return record;
        assert(!Object.hasOwn(object, '99'));
        return `${record},99,1`; // Native Multi Activate; keep placement, type and all other flags.
    });

    const [cyan, orange] = editorSpawns.map(([x, y], i) => {
        const label = Buffer.from(`BattleDash: ${i ? 'Orange' : 'Cyan'} Spawn`).toString('base64');
        return `1,914,2,${x},3,${y},31,${label},32,0.35,20,4`;
    });
    const source = [header, ...runtimeObjects, cyan, orange, ''].join(';');
    const transfer = { name, source, audio: electrodynamixTrack, spawns: editorSpawns.map(([x, y]) => [x, y + 90]) };

    // Keep the editor's test-play start on the cyan side, in Platformer mode.
    // The transfer resource never passes Start Pos to the live match.
    const editorStart = start[0].replace(/^1,31,2,[^,]+,3,[^,]+/, `1,31,2,${editorSpawns[0][0]},3,${editorSpawns[0][1]}`)
        .replace(',kA22,0,', ',kA22,1,');
    const editorSource = `${source}${editorStart};`;
    const gdlvl = pack(xml.replace('<k>k2</k><s>BD arena 67</s>', `<k>k2</k><s>${name}</s><k>k8</k><i>${electrodynamixTrack}</i>`)
        .replace(level, pack(editorSource)).replace(/<k>k48<\/k><i>\d+<\/i>/, `<k>k48</k><i>${runtimeObjects.length + 3}</i>`));
    return { transfer, gdlvl, original };
}

if (process.argv[1]?.replaceAll('\\', '/').endsWith('/arena-67.mjs')) {
    assert(process.argv[2], 'Usage: node tools/arena-67.mjs <BD arena 67.gdlvl>');
    const { transfer, gdlvl } = buildArena67(readFileSync(process.argv[2]));
    const dir = new URL('../maps/arena-67/', import.meta.url);
    mkdirSync(dir, { recursive: true });
    writeFileSync(new URL('BD-Arena-67.transfer.json', dir), JSON.stringify(transfer) + '\n');
    writeFileSync(new URL('BD-Arena-67.gdlvl', dir), gdlvl);
    console.log(`Generated ${transfer.name}: ${transfer.source.split(';').length - 2} objects including two spawn markers`);
}
