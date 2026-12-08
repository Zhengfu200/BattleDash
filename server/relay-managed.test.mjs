import assert from 'node:assert/strict';
import { spawn } from 'node:child_process';
import { createSocket } from 'node:dgram';
import { once } from 'node:events';
import { createServer } from 'node:net';
import { createInterface } from 'node:readline';
import test from 'node:test';
import { fileURLToPath } from 'node:url';

const relayPath = fileURLToPath(new URL('./relay.mjs', import.meta.url));

function launch(t, port) {
    const process = spawn(globalThis.process.execPath, [relayPath, '--managed', '--port', String(port)], {
        stdio: ['pipe', 'pipe', 'pipe'],
    });
    const lines = createInterface({ input: process.stdout })[Symbol.asyncIterator]();
    const exit = once(process, 'exit');
    t.after(() => {
        if (process.exitCode === null) process.kill();
    });
    return { process, lines, exit };
}

test('managed hosting signals actual readiness, reports port conflicts and releases the bound port', { timeout: 10000 }, async t => {
    const host = launch(t, 0);
    assert.equal((await host.lines.next()).value, 'BATTLEDASH_RELAY_READY');
    const listening = (await host.lines.next()).value;
    const [, portText] = /127\.0\.0\.1:(\d+)/.exec(listening);
    const port = Number(portText);

    const conflict = launch(t, port);
    assert.equal((await conflict.lines.next()).value, 'BATTLEDASH_RELAY_PORT_UNAVAILABLE');
    assert.equal((await conflict.exit)[0], 1);

    const client = createSocket('udp4');
    t.after(() => client.close());
    const reply = once(client, 'message');
    const query = Buffer.alloc(16);
    query.write('BDRQ');
    client.send(query, port, '127.0.0.1');
    assert.equal((await reply)[0].subarray(0, 4).toString(), 'BDRS');

    host.process.stdin.end();
    assert.equal((await host.exit)[0], 0);
    const replacement = launch(t, port);
    assert.equal((await replacement.lines.next()).value, 'BATTLEDASH_RELAY_READY');
    replacement.process.stdin.end();
    assert.equal((await replacement.exit)[0], 0);
});

test('the relay needs only the UDP port', { timeout: 7000 }, async t => {
    const occupied = createServer();
    occupied.listen(0, '127.0.0.1');
    await once(occupied, 'listening');
    t.after(() => occupied.close());
    const relay = launch(t, occupied.address().port);
    assert.equal((await relay.lines.next()).value, 'BATTLEDASH_RELAY_READY');
    relay.process.stdin.end();
    assert.equal((await relay.exit)[0], 0);
});

test('only the host can select a bundled arena and ready state follows the current selection', { timeout: 12000 }, async t => {
    const relay = launch(t, 0);
    assert.equal((await relay.lines.next()).value, 'BATTLEDASH_RELAY_READY');
    const [, portText] = /127\.0\.0\.1:(\d+)/.exec((await relay.lines.next()).value);
    const port = Number(portText);
    const host = { udp: createSocket('udp4'), session: 13n, role: 1, seq: 0 };
    const guest = { udp: createSocket('udp4'), session: 17n, role: 2, seq: 0 };
    const replacement = { udp: createSocket('udp4'), session: 19n, role: 2, seq: 0 };
    t.after(() => [host, guest, replacement].forEach(seat => seat.udp.close()));

    let room = 0n;
    const tick = async (seat, { version = 23, epoch = 0, loadedMap = 0xffffffff, selection = 0xffffffff, ready = false, leave = false } = {}) => {
        const update = Buffer.alloc(264);
        update.write('BD02');
        update.writeUInt32LE(++seat.seq, 4);
        update.writeBigUInt64LE(seat.session, 8);
        update.writeBigUInt64LE(room, 16);
        update.writeUInt32LE(version, 24);
        update.writeUInt32LE(seat.role, 28);
        update.writeUInt32LE(leave ? 2 : 0, 32);
        update.writeUInt32LE(1, 48);
        update.writeUInt32LE(epoch, 104);
        update.writeUInt32LE(Number(ready), 220);
        update.writeUInt32LE(loadedMap, 256);
        update.writeUInt32LE(selection, 260);
        const message = leave ? null : once(seat.udp, 'message');
        seat.udp.send(update, port, '127.0.0.1');
        if (!message) return;
        const [reply] = await message;
        assert.equal(reply.length, update.length);
        return {
            room: reply.readBigUInt64LE(16), phase: reply.readUInt32LE(24), epoch: reply.readUInt32LE(108),
            present: reply.readUInt32LE(216), ready: reply.readUInt32LE(220), map: reply.readUInt32LE(256),
        };
    };

    const initial = await tick(host);
    room = initial.room;
    assert.equal(initial.epoch, 1);
    assert.equal(initial.map, 0);
    assert.equal((await tick(guest, { version: 21 })).phase, 7);
    assert.equal((await tick(guest, { version: 22 })).phase, 7, 'visual-only mini clients cannot join native-mini rooms');
    assert.equal((await tick(guest, { epoch: 1, selection: 1 })).map, 0);
    assert.equal((await tick(host, { epoch: 1, selection: 3 })).map, 0, 'unknown map ID is rejected');
    assert.equal((await tick(host, { epoch: 1, loadedMap: 0, ready: true })).ready, 1);

    const changed = await tick(host, { epoch: 1, selection: 1 });
    assert.equal(changed.map, 1);
    assert.equal(changed.epoch, 2);
    assert.equal(changed.ready, 0);
    assert.equal((await tick(host, { epoch: 1, selection: 0 })).map, 1);
    assert.equal((await tick(guest, { epoch: 2, loadedMap: 0, ready: true })).ready, 0);
    assert.equal((await tick(guest, { epoch: 2, loadedMap: 1, ready: true })).ready, 2);
    assert.equal((await tick(host, { epoch: 2, selection: 0 })).map, 0);
    assert.equal((await tick(guest, { epoch: 2, loadedMap: 1, ready: true })).ready, 0);

    await tick(guest, { leave: true, epoch: 3 });
    let current;
    for (let i = 0; i < 10; i++) {
        current = await tick(host);
        if (current.present === 1) break;
    }
    assert.equal(current.epoch, 4);
    assert.equal((await tick(replacement)).map, 0);
    assert.equal((await tick(host, { epoch: 4, loadedMap: 0, ready: true })).ready, 1);
    assert.equal((await tick(replacement, { epoch: 4, loadedMap: 0, ready: true })).phase, 2);
    assert.equal((await tick(host, { epoch: 4, selection: 1 })).map, 0, 'the selected arena is locked after start');
    relay.process.stdin.end();
    assert.equal((await relay.exit)[0], 0);
});
