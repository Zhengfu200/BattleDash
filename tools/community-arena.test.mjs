import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import test from 'node:test';
import { gzipSync, gunzipSync } from 'node:zlib';
import { buildArena, decodeLevel, pack, validateArena } from './community-arena.mjs';

const arena = buildArena(readFileSync(new URL('../Grand Arena Showdown.gdlvl', import.meta.url)));

test('pack preserves native padding for all three compressed-length remainders', () => {
    const remainders = new Set();
    for (let i = 0; i < 128; i++) {
        const input = `padding regression ${i}:${'x'.repeat(i)}`;
        const compressed = gzipSync(input, { level: 9 });
        const encoded = pack(input);
        remainders.add(compressed.length % 3);
        assert.equal(encoded.length % 4, 0);
        assert.equal(encoded, compressed.toString('base64').replaceAll('+', '-').replaceAll('/', '_'));
        assert.equal(gunzipSync(Buffer.from(encoded, 'base64url')).toString(), input);
    }
    assert.deepEqual([...remainders].sort(), [0, 1, 2]);
});

test('delivered map is reproducible and passes all arena checks', () => {
    const delivered = readFileSync(new URL('../maps/grand-arena/BD-Grand-Arena-v1.gdlvl', import.meta.url));
    const bundled = readFileSync(new URL('../maps/grand-arena/BD-Grand-Arena-v1.transfer.json', import.meta.url));
    const exported = decodeLevel(delivered);
    const rebuilt = decodeLevel(Buffer.from(arena.gdlvl));
    // Gzip bytes vary by platform. Compare the metadata and the decoded level.
    assert.equal(exported.xml.replace(exported.source, ''), rebuilt.xml.replace(rebuilt.source, ''));
    assert.equal(exported.raw, arena.raw);
    assert.deepEqual(JSON.parse(bundled), arena.transfer);
    assert.equal(validateArena(arena).length, 12);
    assert.equal(validateArena({ ...arena, gdlvl: delivered.toString(), source: exported.source }).length, 12);
});

test('regression: Node can read the unpadded outer layer, but validation rejects it', () => {
    const xml = gunzipSync(Buffer.from(arena.gdlvl, 'base64url')).toString();
    const padded = Array.from({ length: 32 }, (_, i) => pack(xml + ' '.repeat(i))).find(s => s.endsWith('='));
    assert(padded, 'Fixture must exercise a partial quartet');
    const unpadded = padded.replace(/=+$/, '');
    assert.equal(decodeLevel(Buffer.from(unpadded)).raw, arena.raw);
    assert.throws(() => validateArena({ ...arena, gdlvl: unpadded }), /container: preserve native Base64URL padding/);
});

test('padding validation also protects the compressed inner level data', () => {
    const padded = Array.from({ length: 128 }, (_, i) => pack(`inner fixture ${i}`)).find(s => s.endsWith('='));
    assert(padded);
    assert.throws(() => validateArena({ ...arena, source: padded.replace(/=+$/, '') }), /level data: preserve native Base64URL padding/);
});
