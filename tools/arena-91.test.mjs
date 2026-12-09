import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import test from 'node:test';
import { bundledArenaSpawns } from '../server/arena-room.mjs';
import { buildArena91 } from './arena-91.mjs';
import { decodeLevel } from './community-arena.mjs';

const exported = decodeLevel(readFileSync(new URL('../maps/arena-91/BD-Arena-91.gdlvl', import.meta.url)));
const bundled = JSON.parse(readFileSync(new URL('../maps/arena-91/BD-Arena-91.transfer.json', import.meta.url)));
const originalPath = process.env.BATTLEDASH_ARENA_91_SOURCE;

test('Arena 91 ships the Platformer gameplay objects without editor Start Pos', () => {
    assert.equal(exported.header.kA22, '1');
    assert.equal(exported.objects.length, 201);
    assert.equal(exported.objects.filter(object => object[1] === '31').length, 0);
    assert.equal(exported.objects.filter(object => object[1] === '4353').length, 1);
    for (const [id, count] of Object.entries({ '35': 2, '140': 5, '467': 25, '722': 4, '734': 6,
        '918': 2, '1330': 5, '1704': 10, '1705': 2, '3810': 2, '3812': 2 })) {
        assert.equal(exported.objects.filter(object => object[1] === id).length, count, `Object #${id}`);
    }
    assert.equal(exported.raw, bundled.source);
});

test('spawn markers are clear, supported, and match the relay coordinates', () => {
    assert.deepEqual(bundled.spawns, bundledArenaSpawns[3]);
    const objects = exported.objects;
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

test('Dash Orb properties are preserved in the editable export', () => {
    const dashOrb = exported.objects.find(object => object[1] === '4353');
    assert.deepEqual([+dashOrb[128], +dashOrb[129]], [2.5, 2.5]);
});

test('Arena 91 regenerates from the original source', { skip: originalPath ? false : 'Set BATTLEDASH_ARENA_91_SOURCE to the original .gdlvl' }, () => {
    const arena = buildArena91(readFileSync(originalPath));
    assert.deepEqual(bundled, arena.transfer);
    assert.deepEqual(exported.objects, arena.objects);
    assert.deepEqual(arena.objects.slice(0, -2), arena.input.objects.filter(object => object[1] !== '31'));
});
