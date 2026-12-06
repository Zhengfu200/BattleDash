import assert from 'node:assert/strict';
import { createHash } from 'node:crypto';
import { readFileSync } from 'node:fs';
import test from 'node:test';
import { bundledArenaSpawns } from '../server/arena-room.mjs';
import { decodeLevel, parseRecord } from './community-arena.mjs';

const map = path => readFileSync(new URL(`../maps/arena-67/${path}`, import.meta.url));
const transfer = JSON.parse(map('BD-Arena-67.transfer.json'));
const [header, ...records] = transfer.source.split(';').filter(Boolean);
const objects = records.map(parseRecord);

test('Arena 67 keeps the original native gameplay and visual records', () => {
    assert.equal(parseRecord(header).kA22, '1');
    const originals = records.filter(record => !record.startsWith('1,914,')).map(record => record.replace(/,99,1$/, ''));
    // Hash of the original header plus all original records except editor-only Start Pos.
    assert.equal(createHash('sha256').update([header, ...originals, ''].join(';')).digest('hex'),
        'a8ea1af9e34b68d580fa900bbe78ced82359f30a642cc7176a785f6e27ded3d4');
    const mechanics = Object.groupBy(objects, object => object[1]);
    assert.deepEqual(['36', '84', '1022', '35', '67', '10', '11'].map(id => mechanics[id].length), [1, 2, 2, 8, 10, 2, 2]);
    assert.ok(['36', '84', '1022'].every(id => mechanics[id].every(object => object[99] === '1')));
    assert.equal(mechanics[31], undefined);
});

test('both spawn markers match the relay and stand on clear native floor', () => {
    assert.deepEqual(transfer.spawns, bundledArenaSpawns[2]);
    assert.equal(objects.filter(object => object[1] === '914').length, 2);
    for (const [i, [x, worldY]] of transfer.spawns.entries()) {
        const y = worldY - 90;
        const marker = objects.find(o => o[1] === '914' && +o[2] === x && +o[3] === y);
        assert.equal(Buffer.from(marker[31], 'base64').toString(), `BattleDash: ${i ? 'Orange' : 'Cyan'} Spawn`);
        assert.ok(objects.some(o => o[1] === '1' && +o[2] === x && +o[3] === y - 30));
        assert.ok(!objects.some(o => o !== marker && Math.abs(+o[2] - x) < 30 && Math.abs(+o[3] - y) < 30));
        assert.ok(!objects.some(o => ['10', '11', '35', '36', '67', '84', '1022'].includes(o[1]) && Math.hypot(+o[2] - x, +o[3] - y) < 45));
    }
});

test('editable Arena 67 export matches the bundled objects plus one Platformer Start Pos', () => {
    const exported = decodeLevel(map('BD-Arena-67.gdlvl'));
    assert.equal(transfer.audio, 14, 'Arena 67 uses Electrodynamix');
    assert.match(exported.xml, new RegExp(`<k>k8</k><i>${transfer.audio}</i>`));
    assert.ok(exported.raw.startsWith(transfer.source));
    assert.deepEqual(exported.objects.slice(0, -1), objects);
    const start = exported.objects.at(-1);
    assert.deepEqual([start[1], +start[2], +start[3] + 90, start.kA22], ['31', ...transfer.spawns[0], '1']);
});
