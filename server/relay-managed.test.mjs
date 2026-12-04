import assert from 'node:assert/strict';
import { spawn } from 'node:child_process';
import { createSocket } from 'node:dgram';
import { once } from 'node:events';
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
