import assert from 'node:assert/strict';
import { createHash } from 'node:crypto';
import { mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { parseRecord, pack, decodeLevel } from './community-arena.mjs';

const name = 'BD Arena 91';
const originalHash = '4051296f6fd401c253caefbbd9788ba5e461a7ae0edd01ac28d260ba3b1949e8';
const spawns = [[4425, 285], [5295, 285]];
const sha256 = bytes => createHash('sha256').update(bytes).digest('hex');

export function buildArena91(bytes) {
    assert.equal(sha256(bytes), originalHash, 'Expected the supplied arena 91 source');
    const input = decodeLevel(bytes);
    assert.equal(input.objects.length, 200, 'Source object layout changed');
    assert.equal(input.header.kA22, '1', 'Arena 91 must be a Platformer level');
    assert.equal(input.header.kA2, '0', 'Arena 91 must start as a Cube');
    const start = input.objects.filter(object => object[1] === '31');
    assert.equal(start.length, 1, 'Expected one editor-only Start Pos');

    const objects = input.objects.filter(object => object[1] !== '31');
    for (const [index, [x, worldY]] of spawns.entries()) {
        const editorY = worldY - 90;
        assert(objects.some(object => object[1] === '1' && +object[2] === x && +object[3] === editorY - 30),
            `Spawn ${index + 1} has no support block`);
        assert(!objects.some(object => object[1] !== '914' && Math.abs(+object[2] - x) < 30 &&
            Math.abs(+object[3] - editorY) < 30), `Spawn ${index + 1} intersects a map object`);
        const text = Buffer.from(`BattleDash: ${index ? 'Orange' : 'Cyan'} Spawn`).toString('base64');
        objects.push({ '1': '914', '2': String(x), '3': String(editorY), '31': text, '32': '0.35', '20': '4' });
    }

    const raw = [input.raw.split(';')[0], ...objects.map(record => Object.entries(record).flat().join(',')), ''].join(';');
    const transfer = { name, source: raw, audio: Number(input.xml.match(/<k>k8<\/k><i>(\d+)<\/i>/)?.[1] ?? 0), spawns };
    const levelData = pack(raw);
    const xml = input.xml.replace(/<k>k2<\/k><s>.*?<\/s>/, `<k>k2</k><s>${name}</s>`)
        .replace(/<k>k4<\/k><s>.*?<\/s>/s, `<k>k4</k><s>${levelData}</s>`)
        .replace(/<k>k48<\/k><i>\d+<\/i>/, `<k>k48</k><i>${objects.length}</i>`)
        .replace(/<k>k14<\/k><t\s*\/>/, '<k>k14</k><f />');
    const gdlvl = pack(xml);
    return { input, objects, raw, transfer, gdlvl };
}

if (process.argv[1]?.replaceAll('\\', '/').endsWith('/arena-91.mjs')) {
    assert(process.argv[2], 'Usage: node tools/arena-91.mjs <arena 91.gdlvl>');
    const arena = buildArena91(readFileSync(process.argv[2]));
    const directory = new URL('../maps/arena-91/', import.meta.url);
    mkdirSync(directory, { recursive: true });
    writeFileSync(new URL('BD-Arena-91.transfer.json', directory), JSON.stringify(arena.transfer) + '\n');
    writeFileSync(new URL('BD-Arena-91.gdlvl', directory), arena.gdlvl);
    writeFileSync(new URL('BD-Arena-91.level.txt', directory), arena.raw);
    console.log(`Generated ${name}: ${arena.objects.length} objects, spawns ${JSON.stringify(arena.transfer.spawns)}`);
}
