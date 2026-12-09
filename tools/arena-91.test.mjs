import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import test from 'node:test';
import { bundledArenaSpawns } from '../server/arena-room.mjs';
import { buildArena91 } from './arena-91.mjs';
import { decodeLevel, parseRecord } from './community-arena.mjs';

const source = readFileSync('C:/Users/ROG/Downloads/arena 91.gdlvl');
const arena = buildArena91(source);
const delivered = readFileSync(new URL('../maps/arena-91/BD-Arena-91.gdlvl', import.meta.url));
const bundled = JSON.parse(readFileSync(new URL('../maps/arena-91/BD-Arena-91.transfer.json', import.meta.url)));

test('Arena 91 preserves all gameplay objects except editor Start Pos', () => {
    const original = decodeLevel(source);
    const output = decodeLevel(delivered);
    assert.equal(output.header.kA22, '1');
    assert.equal(output.objects.length, original.objects.length + 1);
    assert.equal(output.objects.filter(object => object[1] === '31').length, 0);
    assert.equal(output.objects.filter(object => object[1] === '4353').length, 1);
    for (const [id, count] of Object.entries({ '35': 2, '140': 5, '467': 25, '722': 4, '734': 6,
        '918': 2, '1330': 5, '1704': 10, '1705': 2, '3810': 2, '3812': 2 })) {
        assert.equal(output.objects.filter(object => object[1] === id).length, count, `Object #${id}`);
    }
    assert.deepEqual(bundled, arena.transfer);
});

test('spawn markers are clear, supported, and match the relay coordinates', () => {
    assert.deepEqual(bundled.spawns, bundledArenaSpawns[3]);
    const objects = arena.objects;
    assert.equal(objects.filter(object => object[1] === '914').length, 2);
    for (const [index, [x, worldY]] of bundled.spawns.entries()) {
        const editorY = worldY - 90;
        const marker = objects.find(object => object[1] === '914' && +object[2] === x && +object[3] === editorY);
        assert.equal(Buffer.from(marker[31], 'base64').toString(), `BattleDash: ${index ? 'Orange' : 'Cyan'} Spawn`);
        assert.ok(objects.some(object => object[1] === '1' && +object[2] === x && +object[3] === editorY - 30));
        assert.ok(!objects.some(object => object !== marker && object[1] !== '914' &&
            Math.abs(+object[2] - x) < 30 && Math.abs(+object[3] - editorY) < 30));
    }
});

test('Dash Orb properties and original object payload are preserved in the editable export', () => {
    const exported = decodeLevel(delivered);
    const original = decodeLevel(source);
    const originalIds = original.objects.filter(object => object[1] !== '31').map(object => object[1]);
    const exportedIds = exported.objects.filter(object => object[1] !== '914').map(object => object[1]);
    assert.deepEqual(exportedIds, originalIds);
    const dashOrbs = exported.objects.filter(object => object[1] === '4353');
    assert.deepEqual([+dashOrbs[0]['128'], +dashOrbs[0]['129']], [2.5, 2.5]);
});
