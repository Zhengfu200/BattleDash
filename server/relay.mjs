import { createSocket } from 'node:dgram';
import { performance } from 'node:perf_hooks';
import { parseArgs } from 'node:util';
import { createArenaRoom } from './arena-room.mjs';

const magic = 0x31304442; // BD01, little endian.
const updateSize = 48;
const snapshotHeaderSize = 16;
const playerSize = 32;
const maxRooms = 256;
const maxPlayers = 32;
const expiryMs = 2000;
const minUpdateIntervalMs = 20;
const leave = 2;

const { values } = parseArgs({
    options: {
        host: { type: 'string', default: '127.0.0.1' },
        port: { type: 'string', default: '32145' },
        managed: { type: 'boolean', default: false },
    },
});
const port = Number(values.port);
if (!/^\d+$/.test(values.port) || port > 65535) {
    throw new Error('--port must be an integer between 0 and 65535');
}

const socket = createSocket('udp4');
const rooms = new Map();
const arena = createArenaRoom(socket, isNewer, { localHostOnly: values.managed });

function isNewer(sequence, previous) {
    const delta = (sequence - previous) >>> 0;
    return delta !== 0 && delta < 0x80000000;
}

function isActive(member, now) {
    return member.state !== null && now - member.seenAt < expiryMs;
}

function removeExpired(now) {
    arena.expire(now);
    for (const [room, members] of rooms) {
        for (const [session, member] of members) {
            if (now - member.seenAt >= expiryMs) {
                members.delete(session);
            }
        }
        if (members.size === 0) {
            rooms.delete(room);
        }
    }
}

function sendSnapshot(members, self, sequence, sender, now) {
    const packet = Buffer.alloc(snapshotHeaderSize + (maxPlayers - 1) * playerSize);
    packet.writeUInt32LE(magic, 0);
    packet.writeUInt32LE(sequence, 4);
    let count = 0;
    for (const [session, member] of members) {
        if (session !== self && isActive(member, now)) {
            member.state.copy(packet, snapshotHeaderSize + count * playerSize);
            count++;
        }
    }
    packet.writeUInt32LE(count, 8);
    socket.send(packet.subarray(0, snapshotHeaderSize + count * playerSize), sender.port, sender.address, () => {});
}

socket.on('message', (packet, sender) => {
    const now = performance.now();
    if (arena.handle(packet, sender, now)) return;
    if (packet.length !== updateSize || packet.readUInt32LE(0) !== magic || packet.readUInt32LE(44) !== 0) {
        return;
    }

    const sequence = packet.readUInt32LE(4);
    const room = packet.readBigUInt64LE(8);
    const session = packet.readBigUInt64LE(16);
    const flags = packet.readUInt32LE(40);
    const coordinatesInRange = Math.abs(packet.readFloatLE(24)) <= 1e8 &&
        Math.abs(packet.readFloatLE(28)) <= 1e8 && Math.abs(packet.readFloatLE(32)) <= 1e7;
    if (session === 0n || flags > leave || !coordinatesInRange) {
        return;
    }

    let members = rooms.get(room);
    if (!members) {
        if (rooms.size >= maxRooms) {
            return;
        }
        members = new Map();
        rooms.set(room, members);
    }

    const endpoint = `${sender.address}:${sender.port}`;
    const previous = members.get(session);
    if (previous && (previous.endpoint !== endpoint || !isNewer(sequence, previous.sequence) ||
        (flags !== leave && now - previous.seenAt < minUpdateIntervalMs))) {
        return;
    }
    if (!previous && members.size >= maxPlayers) {
        return;
    }

    members.set(session, {
        endpoint,
        sequence,
        seenAt: now,
        state: flags === leave ? null : packet.subarray(16),
    });
    if (flags !== leave) {
        sendSnapshot(members, session, sequence, sender, now);
    }
});

let shutdown;
if (values.managed) {
    // Allow the last leave packet and the remaining player's polls to reach the relay.
    process.stdin.once('end', () => { shutdown = setTimeout(() => socket.close(), 750); });
    process.stdin.resume();
    socket.once('close', () => {
        clearTimeout(shutdown);
        process.stdin.destroy();
    });
}

function listenerFailure(error) {
    if (values.managed && (error.code === 'EADDRINUSE' || error.code === 'EACCES')) {
        console.log('BATTLEDASH_RELAY_PORT_UNAVAILABLE');
    }
    console.error(`BattleDash relay: ${error.message}`);
    process.exitCode = 1;
    socket.close();
}

socket.on('error', listenerFailure);

socket.on('listening', () => {
    const address = socket.address();
    if (values.managed) console.log('BATTLEDASH_RELAY_READY');
    console.log(`BattleDash relay listening at ${address.address}:${address.port} (UDP)`);
});

setInterval(() => removeExpired(performance.now()), 500).unref();
setInterval(() => arena.tick(performance.now()), 1000 / 60).unref();
socket.bind(port, values.host);
