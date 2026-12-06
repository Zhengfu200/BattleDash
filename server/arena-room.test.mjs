import assert from 'node:assert/strict';
import test from 'node:test';
import { bundledArenaSpawns, createArenaRoom } from './arena-room.mjs';
import { acceptCombatInput, advanceCombat, arenaSkill, createCombat, grantSkills, shieldCooldownRemaining, shieldRemaining } from './arena-combat.mjs';

const magic = 0x32304442;
const host = { session: 1n, port: 20001, role: 1 };
const guest = { session: 2n, port: 20002, role: 2 };
const lobbyRules = { version: 8, combat: true, point: true, rounds: true, deathEffects: true, lobby: true };
const networkRules = { ...lobbyRules, version: 9, network: true };
const shieldRules = { ...networkRules, version: 10, shield: true, effects: true };

function fixture(options) {
    let reply;
    const socket = { send: packet => { reply = packet; } };
    const arena = createArenaRoom(socket, (sequence, previous) => {
        const delta = (sequence - previous) >>> 0;
        return delta !== 0 && delta < 0x80000000;
    }, options);
    const send = (player, seq, now, {
        room = 0n, flags = 0, version = 1, x = 0, y = 0, combat = false, point = false, rounds = false,
        jump = 0, life = 0, round = 1, rematch = 0, effects = false, hitAck = 0,
        appearance = false, icon = 1, primary = 0xffffff, secondary = 0xffffff, glow = 0,
        deathEffects = false, deathEffect = 1, lobby = false, lobbyEpoch = 0, lobbyReady = 0, network = false, rtt = 0,
        shield = false, shieldRequest = 0, map = false, loadedMap = 0xffffffff, selection = 0xffffffff, environmentDeath = 0,
        avatarFlags = 1,
    } = {}) => {
        const packet = Buffer.alloc(map ? 264 : shield ? 256 : network ? 240 : lobby ? 224 : deathEffects ? 216 : appearance ? 200 : effects ? 192 : rounds ? 112 : point ? 96 : combat ? 88 : 64);
        packet.writeUInt32LE(magic, 0);
        packet.writeUInt32LE(seq, 4);
        packet.writeBigUInt64LE(player.session, 8);
        packet.writeBigUInt64LE(room, 16);
        packet.writeUInt32LE(version, 24);
        packet.writeUInt32LE(player.role, 28);
        packet.writeUInt32LE(flags, 32);
        packet.writeFloatLE(x, 36);
        packet.writeFloatLE(y, 40);
        packet.writeUInt32LE(icon, 48);
        packet.writeUInt32LE(primary, 52);
        packet.writeUInt32LE(secondary, 56);
        packet.writeUInt32LE(avatarFlags, 60);
        if (combat) {
            packet.writeUInt32LE(jump, 64);
            packet.writeUInt32LE(life, 68);
        }
        if (rounds) {
            packet.writeUInt32LE(round, 96);
            packet.writeUInt32LE(rematch, 100);
        }
        if (effects) packet.writeUInt32LE(hitAck, 108);
        if (appearance) packet.writeUInt32LE(glow, deathEffects ? 208 : 192);
        if (deathEffects) packet.writeUInt32LE(deathEffect, 212);
        if (lobby) {
            packet.writeUInt32LE(lobbyEpoch, 104);
            packet.writeUInt32LE(lobbyReady, 220);
        }
        if (network) packet.writeUInt32LE(rtt, 224);
        if (shield) packet.writeUInt32LE(shieldRequest, 240);
        if (map) {
            packet.writeUInt32LE(environmentDeath, 216);
            packet.writeUInt32LE(loadedMap, 256);
            packet.writeUInt32LE(selection, 260);
        }
        reply = undefined;
        assert.equal(arena.handle(packet, { address: '127.0.0.1', port: player.port }, now), true);
        if (!reply) return undefined;
        const result = { room: reply.readBigUInt64LE(16), phase: reply.readUInt32LE(24), side: reply.readUInt32LE(28),
            countdown: reply.readUInt32LE(32), peerX: reply.readFloatLE(36), peerY: reply.readFloatLE(40),
            peerVisible: (reply.readUInt32LE(60) & 1) !== 0, peerInverted: (reply.readUInt32LE(60) & 2) !== 0 };
        if (combat) {
            Object.assign(result, {
                hp: reply.readUInt32LE(64), peerHp: reply.readUInt32LE(68), life: reply.readUInt32LE(72),
                swing: reply.readUInt32LE(76), peerSwing: reply.readUInt32LE(80), peerLife: reply.readUInt32LE(84),
            });
        }
        if (point) result.score = [reply.readUInt32LE(88), reply.readUInt32LE(92)];
        if (rounds) Object.assign(result, {
            round: reply.readUInt32LE(96), winner: reply.readUInt32LE(100), rematchMask: reply.readUInt32LE(104),
        });
        if (effects) {
            result.hits = [];
            for (let offset = 112; offset < (deathEffects ? 208 : 192) && reply.readUInt32LE(offset); offset += deathEffects ? 24 : 20) {
                result.hits.push({
                    id: reply.readUInt32LE(offset), x: reply.readFloatLE(offset + 4), y: reply.readFloatLE(offset + 8),
                    flags: reply.readUInt32LE(offset + 12), life: reply.readUInt32LE(offset + 16),
                    ...(deathEffects ? { deathEffect: reply.readUInt32LE(offset + 20) } : {}),
                });
            }
        }
        if (appearance) result.appearance = {
            icon: reply.readUInt32LE(48), primary: reply.readUInt32LE(52), secondary: reply.readUInt32LE(56),
            glow: reply.readUInt32LE(deathEffects ? 208 : 192),
        };
        if (lobby) result.lobby = {
            epoch: reply.readUInt32LE(108), present: reply.readUInt32LE(216), ready: reply.readUInt32LE(220),
        };
        if (network) result.network = {
            peerRtt: reply.readUInt32LE(224), peerSilence: reply.readUInt32LE(228), closeReason: reply.readUInt32LE(232),
        };
        if (shield) result.shield = {
            self: reply.readUInt32LE(240), peer: reply.readUInt32LE(244), cooldown: reply.readUInt32LE(248), ack: reply.readUInt32LE(252),
        };
        if (map && version >= 21) {
            const decode = offset => {
                const word = reply.readUInt32LE(offset);
                return version >= 22 ? [word & 15, word >>> 4] : [word & 7, word >>> 3];
            };
            result.skills = { self: decode(212), peer: decode(236), refresh: reply.readUInt32LE(260) };
        }
        if (map) result.map = reply.readUInt32LE(256);
        return result;
    };
    send.query = now => {
        const packet = Buffer.alloc(16);
        packet.writeUInt32LE(0x51524442, 0);
        packet.writeUInt32LE(37, 4);
        packet.writeBigUInt64LE(0x12345678n, 8);
        reply = undefined;
        assert.equal(arena.handle(packet, { address: '127.0.0.1', port: 20003 }, now), true);
        assert.equal(reply.length, 32);
        assert.equal(reply.readUInt32LE(0), 0x53524442);
        assert.deepEqual(reply.subarray(4, 16), packet.subarray(4));
        return { room: reply.readBigUInt64LE(16), version: reply.readUInt32LE(24), state: reply.readUInt32LE(28) };
    };
    return send;
}

test('browsing never takes a seat or refreshes an old room, and stale room IDs cannot join a replacement', () => {
    const send = fixture();
    const empty = { room: 0n, version: 0, state: 0 };
    assert.deepEqual(send.query(0), empty);
    assert.equal(send(guest, 1, 5).phase, 5);
    const { room } = send(host, 1, 10);
    assert.deepEqual(send.query(15), { room, version: 1, state: 1 });
    assert.deepEqual(send.query(25), { room, version: 1, state: 1 });

    assert.equal(send(guest, 2, 30, { room }).phase, 2);
    assert.deepEqual(send.query(40), { room, version: 1, state: 2 });
    send(host, 2, 50, { room, flags: 1 });
    send(guest, 3, 60, { room, flags: 1 });
    assert.deepEqual(send.query(70), { room, version: 1, state: 3 });
    assert.deepEqual(send.query(6500), { room, version: 1, state: 3 });
    assert.deepEqual(send.query(6610), empty);
    const replacementHost = { ...host, session: 11n };
    const replacementGuest = { ...guest, session: 12n };
    const replacement = send(replacementHost, 1, 6700).room;
    assert.notEqual(room, replacement);
    assert.equal(send(replacementGuest, 1, 6730, { room }).phase, 8);
    assert.deepEqual(send.query(6740), { room: replacement, version: 1, state: 1 });
    assert.equal(send(replacementGuest, 2, 6750, { room: replacement }).phase, 2);
    send(replacementHost, 2, 6760, { room: replacement, flags: 2 });
    assert.deepEqual(send.query(6770), empty);
});

function shieldFight() {
    const combat = createCombat();
    const [left, right] = combat.fighters;
    const events = [];
    function frame(now, settings = {}) {
        for (const fighter of combat.fighters) {
            const inputs = fighter === left ? settings.left : settings.right;
            const { x = fighter === left ? 300 : 350, jump = 0, life = fighter.life, shield = 0 } = inputs ?? {};
            const packet = Buffer.alloc(88);
            packet.writeFloatLE(x, 36);
            packet.writeFloatLE(225, 40);
            packet.writeUInt32LE(1, 60);
            packet.writeUInt32LE(jump, 64);
            packet.writeUInt32LE(life, 68);
            acceptCombatInput(fighter, packet, true, true, now, (next, previous) => next > previous, shield);
        }
        advanceCombat(combat, now, hit => events.push(hit));
    }
    return { combat, left, right, events, frame };
}

test('one shield consumes one swing and starts the same cooldown even if another request arrives early', () => {
    const { left, right, frame, events } = shieldFight();
    frame(0, { left: { jump: 1 }, right: { shield: 1 } });
    assert.equal(events[0].blocked, true);
    assert.equal(right.hp, 4);
    assert.equal(left.hitBladeMask, 1);
    assert.equal(shieldRemaining(right, 0), 0);
    assert.equal(shieldCooldownRemaining(right, 0), 2500);
    frame(10, { right: { shield: 1 } });
    assert.equal(events.length, 1);
    frame(500, { left: { jump: 2 }, right: { shield: 2 } });
    assert.equal(events[1].blocked, false);
    assert.equal(right.hp, 3);
    frame(2500, { right: { shield: 2 } });
    assert.equal(shieldRemaining(right, 2500), 0);
    frame(2501, { right: { shield: 3 } });
    assert.equal(shieldRemaining(right, 2501), 450);
});

test('a graze preserves the shield, and the end of its timed window is exclusive', () => {
    const { right, frame, events } = shieldFight();
    frame(10, { left: { jump: 1 }, right: { x: 375, shield: 1 } });
    assert.equal(events.length, 0, 'the sword tip reaches the drawn circle but misses the cube');
    assert.equal(shieldRemaining(right, 10), 450);
    frame(460, { left: { jump: 2 } });
    assert.equal(events[0].blocked, false);
    assert.equal(right.hp, 3);
    assert.equal(shieldCooldownRemaining(right, 460), 2050);
});

test('an activation received after an interpolated contact cannot retroactively block it', () => {
    const { right, frame, events } = shieldFight();
    frame(0, { left: { jump: 1 }, right: { x: 377 } });
    frame(20, { right: { x: 340, shield: 1 } });
    assert.equal(events[0].blocked, false);
    assert.equal(right.hp, 3);
    assert.equal(shieldRemaining(right, 20), 450);
});

test('an expired shield does not save a life and respawning preserves the original cooldown', () => {
    const { right, frame, events } = shieldFight();
    right.hp = 1;
    frame(0, { right: { shield: 1 } });
    frame(500, { left: { jump: 1 } });
    assert.equal(events[0].lethal, true);
    assert.equal(right.hp, 0);
    frame(800, { right: { shield: 2 } });
    frame(1150);
    frame(1160, { right: { x: 510, shield: 2 } });
    assert.equal(right.hp, 4);
    assert.equal(shieldRemaining(right, 1160), 0);
    assert.equal(shieldCooldownRemaining(right, 1160), 1340);
    frame(2500, { right: { x: 510, shield: 3 } });
    assert.equal(shieldRemaining(right, 2500), 450);
});

test('both arena replies carry one shared block event while only the owner receives its cooldown', () => {
    const send = fixture();
    const { room } = send(host, 1, 0, shieldRules);
    const player = { ...shieldRules, room, lobbyEpoch: 1, x: 300, y: 225 };
    const opponent = { ...player, x: 350 };
    assert.equal(send(guest, 1, 5, { ...networkRules, room }).phase, 7);
    send(guest, 2, 10, opponent);
    send(host, 2, 20, { ...player, lobbyReady: 1 });
    send(guest, 3, 30, { ...opponent, lobbyReady: 1 });
    send(host, 3, 40, { ...player, flags: 1 });
    send(guest, 4, 50, { ...opponent, flags: 1 });
    const raised = send(guest, 5, 3050, { ...opponent, flags: 1, shieldRequest: 1 });
    assert.deepEqual(raised.shield, { self: 450, peer: 0, cooldown: 2500, ack: 1 });
    const defended = send(host, 4, 3060, { ...player, flags: 1, jump: 1 });
    assert.equal(defended.peerHp, 4);
    assert.deepEqual(defended.shield, { self: 0, peer: 0, cooldown: 0, ack: 0 });
    assert.equal(defended.hits.length, 1);
    assert.equal(defended.hits[0].flags, 5);
    assert.equal(defended.hits[0].deathEffect, 0);
    const otherView = send(guest, 6, 3070, { ...opponent, flags: 1, shieldRequest: 1 });
    assert.equal(otherView.hp, 4);
    assert.deepEqual(otherView.hits, defended.hits);
    assert.equal(otherView.shield.cooldown, 2480);
    const acked = send(guest, 7, 3080, { ...opponent, flags: 1, hitAck: defended.hits[0].id });
    assert.deepEqual(acked.hits, []);
});

function startNetworkMatch(rules = networkRules, mapId = 0, options) {
    const send = fixture(options);
    const { room } = send(host, 1, 0, rules);
    const fields = { ...rules, room, lobbyEpoch: 1, loadedMap: mapId };
    send(guest, 1, 10, fields);
    const seq = [1, 1];
    if (mapId) {
        send(host, ++seq[0], 15, { ...fields, selection: mapId });
        fields.lobbyEpoch = 2;
    }
    send(host, ++seq[0], 20, { ...fields, lobbyReady: 1 });
    send(guest, ++seq[1], 30, { ...fields, lobbyReady: 1 });
    send(host, ++seq[0], 40, { ...fields, flags: 1, rtt: 19 });
    send(guest, ++seq[1], 50, { ...fields, flags: 1, rtt: 84 });
    return (player, now, update = {}) => send(player, ++seq[player.role - 1], now, { ...fields, flags: 1, ...update });
}

const arenaWithSpike = { ...shieldRules, version: 11 };
const currentArena = { ...shieldRules, version: 22, map: true };
const [[grandLeftX, grandLeftY], [grandRightX, grandRightY]] = bundledArenaSpawns[1];

test('Arena 67 loads for both seats and clears inverted gravity in relayed respawn poses', () => {
    const send = startNetworkMatch(currentArena, 2);
    const [left, right] = bundledArenaSpawns[2];
    let now = 3050;
    for (const [player, peer, spawn] of [[host, guest, left], [guest, host, right]]) {
        const [x, y] = spawn;
        const inverted = { x, y: y + 100, avatarFlags: 3 };
        const live = send(player, now++, inverted);
        assert.equal(live.phase, 4);
        assert.equal(live.map, 2);
        assert.equal(send(peer, now++).peerInverted, true);
        assert.equal(send(player, now++, { ...inverted, avatarFlags: 2 }), undefined);
        assert.equal(send(player, now++, { ...inverted, environmentDeath: 1 }).hp, 0);
        assert.equal(send(peer, now++).peerVisible, false);
        now += 650;
        const revived = send(peer, now++);
        assert.equal(revived.peerLife, 1);
        assert.deepEqual([revived.peerX, revived.peerY], spawn);
        assert.equal(revived.peerVisible, true);
        assert.equal(revived.peerInverted, false);
        send(player, now++, { x, y, life: 1 });
    }
});

test('the floor spike deals one shared hit per contact and the shield remains active', () => {
    const send = startNetworkMatch(arenaWithSpike);
    const safe = { x: 285, y: 225 };
    const onSpike = { x: 330, y: 225 };
    assert.equal(send(host, 3050, safe).hp, 4);
    const hit = send(host, 3060, { ...onSpike, shieldRequest: 1 });
    assert.equal(hit.hp, 3);
    assert.equal(hit.shield.self, 450);
    assert.equal(hit.hits.length, 1);
    assert.equal(hit.hits[0].flags, 0);
    const peer = send(guest, 3070, { x: 510, y: 225 });
    assert.equal(peer.peerHp, 3);
    assert.deepEqual(peer.hits, hit.hits);
    assert.equal(send(host, 3650, onSpike).hp, 3);
    assert.equal(send(host, 3700, safe).hp, 3);
    assert.equal(send(host, 3710, onSpike).hp, 3, 're-entry on cooldown is safe');
    assert.equal(send(host, 4000, onSpike).hp, 3, 'standing on the spike does not repeat');
    send(host, 4010, safe);
    assert.equal(send(host, 4020, onSpike).hp, 2);
    send(host, 4930, safe);
    assert.equal(send(host, 4940, onSpike).hp, 1);
    send(host, 5850, safe);
    const lethal = send(host, 5860, onSpike);
    assert.equal(lethal.hp, 0);
    assert.deepEqual(lethal.score, [0, 1]);
    assert.equal(lethal.hits.at(-1).flags, 2);
    assert.equal(lethal.hits.at(-1).deathEffect, 1);
    assert.equal(send(host, 6510, { x: 150, y: 225 }).life, 1);
    assert.equal(send(host, 6520, { x: 150, y: 225, life: 1 }).hp, 4);
});

test('jumping above the spike and traversing a portal are safe, but a floor crossing is swept', () => {
    const send = startNetworkMatch(arenaWithSpike);
    assert.equal(send(host, 3050, { x: 330, y: 250 }).hp, 4);
    send(host, 3060, { x: 90, y: 225, jump: 1 });
    send(guest, 3065, { x: 350, y: 270 });
    const arrival = send(host, 3070, { x: 540, y: 315, jump: 1 });
    assert.equal(arrival.hp, 4);
    assert.equal(arrival.peerHp, 4, 'the sword never passes through the portal midpoint');
    const peer = send(guest, 3075, { x: 350, y: 270 });
    assert.deepEqual([peer.peerX, peer.peerY], [540, 315]);
    send(host, 3080, { x: 290, y: 225 });
    assert.equal(send(host, 3090, { x: 370, y: 225 }).hp, 3);
});

test('the previous arena keeps its flat center floor', () => {
    const send = startNetworkMatch(shieldRules);
    assert.equal(send(host, 3050, { x: 330, y: 225 }).hp, 4);
});

test('each seat receives its opponent\'s latency and packet age, and the ages recover when updates resume', () => {
    const send = startNetworkMatch();
    const first = send(host, 1550);
    assert.deepEqual(first.network, { peerRtt: 84, peerSilence: 1500, closeReason: 0 });
    assert.equal(first.phase, 3);
    const reverse = send(guest, 2000, { rtt: 5001 });
    assert.deepEqual(reverse.network, { peerRtt: 19, peerSilence: 450, closeReason: 0 });
    assert.deepEqual(send(host, 3050).network, { peerRtt: 84, peerSilence: 1050, closeReason: 0 });
    send(guest, 3060, { rtt: 31 });
    const recovered = send(host, 3070);
    assert.deepEqual(recovered.network, { peerRtt: 31, peerSilence: 10, closeReason: 0 });
    assert.equal(recovered.phase, 4);
});

test('room closure identifies a deliberate leave, a reported lost link, and a relay-confirmed timeout', () => {
    for (const [flags, expectedReason] of [[2, 1], [3, 2], [null, 2]]) {
        const send = startNetworkMatch();
        assert.equal(send(host, 6000).phase, 4);
        if (flags !== null) assert.equal(send(guest, 6010, { flags }), undefined);
        const final = send(host, 6550);
        assert.equal(final.phase, 8);
        assert.equal(final.network.closeReason, expectedReason);
        if (flags !== 2) assert.equal(send(guest, 6560).network.closeReason, 3);
    }
});

test('both ready states are required to leave the lobby, and cancelling or reordering packets keeps it open', () => {
    const send = fixture();
    const opened = send(host, 1, 0, lobbyRules);
    const { room } = opened;
    const rules = { ...lobbyRules, room, lobbyEpoch: opened.lobby.epoch };
    assert.deepEqual(opened.lobby, { epoch: 1, present: 1, ready: 0 });
    assert.equal(send(host, 2, 10, { ...rules, lobbyReady: 1 }).lobby.ready, 1);
    assert.equal(send(host, 4, 20, rules).lobby.ready, 0);
    assert.equal(send(host, 3, 21, { ...rules, lobbyReady: 1 }), undefined);
    const joined = send(guest, 1, 30, { ...rules, flags: 1, lobbyEpoch: 0, lobbyReady: 1 });
    assert.equal(joined.phase, 1);
    assert.deepEqual(joined.lobby, { epoch: 1, present: 3, ready: 0 });
    assert.equal(send.query(35).state, 2);
    assert.equal(send(guest, 2, 40, { ...rules, lobbyReady: 1 }).lobby.ready, 2);
    assert.equal(send(host, 5, 45, { ...rules, flags: 1 }).phase, 1);
    const loading = send(host, 6, 50, { ...rules, lobbyReady: 1 });
    assert.equal(loading.phase, 2);
    assert.equal(loading.countdown, 0);
    assert.equal(loading.lobby.ready, 3);
    assert.equal(send.query(55).state, 3);
    assert.equal(send(host, 7, 60, { ...rules, flags: 1 }).phase, 2);
    assert.equal(send(guest, 3, 70, { ...rules, flags: 1 }).countdown, 3000);
    assert.equal(send(host, 8, 3070, { ...rules, flags: 1 }).phase, 4);
    send(guest, 4, 3080, { ...rules, flags: 2 });
    assert.equal(send(host, 9, 3090, rules).phase, 8);
});

test('guest leave or expiry preserves the room and clears readiness for the replacement guest', () => {
    for (const disconnect of [false, true]) {
        const send = fixture();
        const { room } = send(host, 1, 0, lobbyRules);
        const rules = { ...lobbyRules, room, lobbyEpoch: 1 };
        send(guest, 1, 10, rules);
        send(host, 2, 100, { ...rules, lobbyReady: 1 });
        if (disconnect) send(host, 3, 6000, { ...rules, lobbyReady: 1 });
        else send(guest, 2, 6010, { ...rules, flags: 2 });
        assert.deepEqual(send.query(6510), { room, version: 8, state: 1 });
        const backToWaiting = send(host, 4, 6520, { ...rules, lobbyReady: 1 });
        assert.deepEqual(backToWaiting.lobby, { epoch: 2, present: 1, ready: 0 });
        assert.equal(send(guest, 3, 6530, rules).phase, 8);
        const replacement = { ...guest, session: 3n };
        assert.deepEqual(send(replacement, 1, 6540, rules).lobby, { epoch: 2, present: 3, ready: 0 });
        assert.equal(send(replacement, 2, 6550, { ...rules, lobbyEpoch: 2, lobbyReady: 1 }).phase, 1);
        send(host, 5, 6560, { ...rules, flags: 2 });
        assert.equal(send(replacement, 3, 6570, rules).phase, 8);
        assert.equal(send.query(6580).state, 0);
    }
});

test('lethal events retain the victim death effect through retries and invalid choices use fallback', () => {
    for (const selected of [1, 15, 17, 20, 999]) {
        const send = fixture();
        const rules = { version: 7, combat: true, point: true, rounds: true, effects: true, appearance: true, deathEffects: true };
        const { room } = send(host, 1, 0, rules);
        send(guest, 1, 10, rules);
        const ready = { ...rules, room, flags: 1, y: 225 };
        send(host, 2, 20, { ...ready, x: 300, deathEffect: 3 });
        send(guest, 2, 30, { ...ready, x: 350, deathEffect: selected });
        let last;
        for (let hit = 1; hit <= 4; hit++) {
            const at = 3100 + (hit - 1) * 600;
            send(guest, hit + 2, at - 1, { ...ready, x: 350, deathEffect: selected });
            last = send(host, hit + 2, at, { ...ready, x: 300, jump: hit, deathEffect: 3 });
        }
        const lethal = last.hits.find(hit => hit.flags & 2);
        assert.equal(lethal.deathEffect, selected <= 20 ? selected : 0);
        assert.equal(lethal.flags, 3);
        assert.ok(last.hits.slice(0, 3).every(hit => hit.deathEffect === 0));
        const victim = send(guest, 7, 4950, { ...ready, x: 350, deathEffect: 2 });
        assert.deepEqual(victim.hits, last.hits);
        const retry = send(host, 7, 4970, { ...ready, x: 300, jump: 4, deathEffect: 3 });
        assert.deepEqual(retry.hits, last.hits);
    }
});

test('appearance stays with the opposite seat and malformed glow leaves the match playable', () => {
    const send = fixture();
    const rules = { version: 6, combat: true, point: true, rounds: true, effects: true, appearance: true };
    const left = { icon: 23, primary: 0x386cf2, secondary: 0xfef324, glow: 0x01000000 };
    const right = { icon: 47, primary: 0x14d7aa, secondary: 0x2a113b, glow: 0x01ffd46b };
    const { room } = send(host, 1, 0, rules);
    const joined = send(guest, 1, 5, { ...rules, ...right });
    assert.equal(joined.appearance.glow, 0);
    assert.equal(send(guest, 2, 10, { ...rules, version: 5, appearance: false }).phase, 7);

    const ready = { ...rules, room, flags: 1, y: 225 };
    send(host, 2, 20, { ...ready, ...left, x: 150 });
    assert.deepEqual(send(guest, 3, 30, { ...ready, ...right, x: 510 }).appearance, left);
    const started = send(host, 3, 3030, { ...ready, ...left, x: 150 });
    assert.equal(started.phase, 4);
    assert.deepEqual(started.appearance, right);

    send(guest, 4, 3060, { ...ready, ...right, x: 510, glow: 0xff123456 });
    assert.deepEqual(send(host, 4, 3070, { ...ready, ...left, x: 150 }).appearance, { ...right, glow: 0 });
    send(guest, 5, 3080, { ...ready, ...right, x: 510, glow: 0 });
    assert.deepEqual(send(host, 5, 3090, { ...ready, ...left, x: 150 }).appearance, { ...right, glow: 0 });
});

test('two assigned seats wait for both players, then share one deadline and exchange positions', () => {
    const send = fixture();
    assert.equal(send(guest, 1, 0).phase, 5);
    const waiting = send(host, 1, 10);
    const { room } = waiting;
    assert.equal(waiting.phase, 1);
    assert.equal(waiting.side, 0);
    assert.equal(send(guest, 2, 20, { version: 2 }).phase, 7);
    const joined = send(guest, 3, 30);
    assert.equal(joined.room, room);
    assert.equal(joined.phase, 2);
    assert.equal(joined.side, 1);
    assert.equal(send({ ...guest, session: 3n, port: 20003 }, 1, 40).phase, 6);

    const firstReady = send(host, 2, 200, { room, flags: 1, x: 150 });
    assert.equal(firstReady.phase, 2);
    assert.equal(firstReady.peerVisible, false);
    const secondReady = send(guest, 4, 1500, { room, flags: 1, x: 510 });
    assert.equal(secondReady.phase, 3);
    assert.equal(secondReady.countdown, 3000);
    assert.equal(secondReady.peerX, 150);
    assert.equal(secondReady.peerVisible, true);
    const hostCountdown = send(host, 3, 2500, { room, flags: 1, x: 150 });
    assert.equal(hostCountdown.countdown, 2000);
    assert.equal(hostCountdown.peerX, 510);
    assert.equal(send(host, 2, 2510, { room, flags: 1, x: 190 }), undefined);
    assert.equal(send(guest, 5, 4499, { room, flags: 1, x: 500 }).countdown, 1);
    assert.equal(send(host, 4, 4500, { room, flags: 1, x: 225 }).peerX, 500);
    const playing = send(guest, 6, 4500, { room, flags: 1, x: 475 });
    assert.equal(playing.phase, 4);
    assert.equal(playing.peerX, 225);
});

test('leaving invalidates an old match and another host can create a room', () => {
    const send = fixture();
    const { room } = send(host, 1, 0);
    send(guest, 1, 10);
    assert.equal(send(guest, 2, 20, { room, flags: 2 }), undefined);
    assert.equal(send(host, 2, 30, { room }).phase, 8);
    assert.equal(send(host, 3, 40).phase, 8);
    const replacement = send({ ...host, session: 3n }, 1, 50);
    assert.equal(replacement.phase, 1);
    assert.notEqual(replacement.room, room);
});

test('a timed-out room cannot be resumed by a delayed packet', () => {
    const send = fixture();
    const { room } = send(host, 1, 0);
    assert.equal(send(host, 2, 7000, { room }).phase, 8);
    assert.equal(send(guest, 1, 7010).phase, 5);
});

function startCombat(x = 350, y = 225, point = false, rounds = false, effects = false, lobby = false) {
    const send = fixture();
    const rules = lobby ? shieldRules : { version: effects ? 5 : rounds ? 4 : point ? 3 : 2, combat: true, point, rounds, effects };
    const { room } = send(host, 1, 0, rules);
    assert.equal(send(guest, 1, 10, { version: 2 }).phase, 7);
    send(guest, 2, 20, rules);
    const seq = [2, 3];
    if (lobby) {
        send(host, seq[0]++, 22, { ...rules, room, lobbyEpoch: 1, lobbyReady: 1 });
        assert.equal(send(guest, seq[1]++, 23, { ...rules, room, lobbyEpoch: 1, lobbyReady: 1 }).phase, 2);
    }
    send(host, seq[0], 30, { ...rules, room, flags: 1, x: 300, y });
    send(guest, seq[1], 40, { ...rules, room, flags: 1, x, y });
    return (player, now, fields = {}) => send(player, ++seq[player.role - 1], now, {
        ...rules, room, flags: 1, x: player === host ? 300 : x, y, ...fields,
    });
}

test('only a rotating blade deals damage, once per accepted jump, then the server respawns the victim', () => {
    const send = startCombat();
    assert.equal(send(host, 1000, { jump: 1 }).swing, 0);
    assert.equal(send(guest, 3040).hp, 4);
    assert.equal(send(host, 3041, { jump: 1 }).peerHp, 4);

    for (let hit = 1; hit <= 4; ++hit) {
        const at = 3100 + 550 * (hit - 1);
        send(guest, at - 1);
        const swing = send(host, at, { jump: hit + 1 });
        assert.equal(swing.swing, 450);
        assert.equal(swing.peerHp, 4 - hit);
        const victim = send(guest, at + 50, { jump: hit === 4 ? 1 : 0 });
        assert.equal(victim.hp, 4 - hit);
        assert.equal(victim.swing, 0);
        assert.ok(victim.peerSwing > 0);
        assert.equal(send(host, at + 100, { jump: hit + 1 }).peerHp, 4 - hit);
    }

    const defeated = send(host, 5200, { jump: 5 });
    assert.equal(defeated.peerHp, 0);
    assert.equal(defeated.peerVisible, false);
    assert.equal(send(guest, 5399).hp, 0);
    const revived = send(guest, 5400);
    assert.equal(revived.hp, 4);
    assert.equal(revived.life, 1);
    const visibleToHost = send(host, 5410, { jump: 5 });
    assert.equal(visibleToHost.peerHp, 4);
    assert.equal(visibleToHost.peerLife, 1);
    assert.equal(visibleToHost.peerX, 510);
    assert.equal(visibleToHost.peerY, 225);
    assert.equal(visibleToHost.peerVisible, true);
    send(guest, 5430, { life: 1, x: 510, jump: 1 });
    send(guest, 5460, { life: 1, x: 490, jump: 1 });
    assert.equal(send(host, 5465, { jump: 5 }).peerX, 490);
});

test('time on the center platform and untrusted death reports on the default map do not score', () => {
    const send = startNetworkMatch(currentArena);
    for (let now = 3050; now <= 13100; now += 50) {
        send(guest, now, { x: 510, y: 225 });
        const state = send(host, now, { x: 330, y: 315, environmentDeath: 1 });
        assert.deepEqual(state.score, [0, 0]);
        assert.equal(state.hp, 4);
    }
});

test('bundled arena death is counted only for the reporting seat and once per current life', () => {
    const send = startNetworkMatch(currentArena, 1);
    const death = { x: 720, y: 319, environmentDeath: 1 };
    assert.deepEqual(send(guest, 3049, death).score, [0, 0]);
    assert.deepEqual(send(guest, 3050, { ...death, round: 2 }).score, [0, 0]);
    assert.deepEqual(send(guest, 3051, { ...death, flags: 0 }).score, [0, 0]);
    const defeated = send(guest, 3060, death);
    assert.deepEqual(defeated.score, [1, 0]);
    assert.equal(defeated.hp, 0);
    assert.deepEqual(defeated.hits, [{ id: 1, x: 720, y: 319, flags: 3, life: 0, deathEffect: 1 }]);
    assert.deepEqual(send(guest, 3100, death).score, [1, 0]);
    assert.deepEqual(send(host, 3110).hits, defeated.hits);
    const revived = send(host, 3710);
    assert.equal(revived.peerLife, 1);
    assert.equal(revived.peerX, grandRightX);
    assert.equal(revived.peerY, grandRightY);
    assert.deepEqual(send(guest, 3720, death).score, [1, 0]);
    assert.deepEqual(send(host, 3730, { x: 120, y: 240, environmentDeath: 1 }).score, [1, 1]);
});

// The shipped v17+ protocol has 264-byte packets and no synchronized takeoff Orb.
// Local double-jump physics is verified in the game, not through the relay fixture.
function finishRound(winner) {
    const send = startNetworkMatch(currentArena, 1);
    const loser = winner === host ? guest : host;
    for (let life = 0; life < 10; ++life) {
        const now = 3200 + 800 * life;
        const previous = send(winner, now - 1, { x: winner === host ? 150 : 510, y: 225, rematch: 1 });
        assert.equal(previous.phase, 4);
        assert.equal(previous.rematchMask, 0);
        assert.equal(previous.score[winner.role - 1], life);
        const result = send(loser, now, { x: 330, y: 315, life, environmentDeath: 1 });
        assert.equal(result.score[winner.role - 1], life + 1);
        assert.equal(result.hp, 0);
        assert.equal(result.phase, life === 9 ? 10 : 4);
    }
    const result = send(winner, 10410);
    assert.equal(result.phase, 10);
    assert.equal(result.round, 1);
    assert.equal(result.winner, winner.role);
    assert.equal(result.hp, 4);
    return send;
}

test('a simultaneous double kill at 9–9 awards both points and the next lead wins', () => {
    const send = startNetworkMatch(currentArena, 1);
    for (let life = 0; life < 9; ++life) {
        const now = 3200 + 800 * life;
        send(host, now, { x: 150, y: 225, life, environmentDeath: 1 });
        assert.deepEqual(send(guest, now + 10, { x: 510, y: 225, life, environmentDeath: 1 }).score, [life + 1, life + 1]);
    }
    send(host, 10400, { x: grandLeftX, y: grandLeftY, life: 9 });
    send(guest, 10400, { x: grandRightX, y: grandRightY, life: 9 });
    send(host, 10401, { x: grandLeftX, y: grandLeftY, life: 9 });
    for (let swing = 1; swing <= 4; ++swing) {
        const now = 10500 + 550 * (swing - 1);
        send(host, now, { x: 260, y: 315, life: 9, jump: swing });
        send(guest, now, { x: 400, y: 315, life: 9, jump: swing });
        const exchange = send(host, now, { x: 350, y: 315, life: 9, jump: swing, environmentDeath: Number(swing === 4) });
        assert.equal(exchange.hp, 4 - swing);
        assert.equal(exchange.peerHp, 4 - swing);
        assert.equal(exchange.phase, 4);
        assert.equal(exchange.winner, 0);
        assert.deepEqual(exchange.score, swing === 4 ? [10, 10] : [9, 9]);
    }
    const retry = send(guest, 12200, { x: 400, y: 315, life: 9, environmentDeath: 1 });
    assert.deepEqual(retry.score, [10, 10], 'the same life was already defeated by a blade');
    send(host, 12800, { x: 150, y: 225, life: 10 });
    const winningDeath = send(guest, 12800, { x: 510, y: 225, life: 10, environmentDeath: 1 });
    assert.deepEqual(winningDeath.score, [11, 10]);
    assert.equal(winningDeath.winner, 1);
    assert.equal(winningDeath.phase, 10);
});

test('at ten points both see one frozen result; two confirmations restart with fresh readiness and full health', () => {
    const send = finishRound(host);
    const waiting = send(host, 10800, { x: 150, y: 225, jump: 2, rematch: 1 });
    assert.deepEqual(waiting.score, [10, 0]);
    assert.equal(waiting.phase, 10);
    assert.equal(waiting.hp, 4);
    assert.equal(waiting.swing, 0);
    assert.equal(waiting.rematchMask, 1);
    const stillWaiting = send(guest, 10860, { x: 330, y: 315, jump: 2 });
    assert.equal(stillWaiting.peerX, 150);
    assert.equal(stillWaiting.peerHp, 4);
    assert.equal(stillWaiting.rematchMask, 1);
    assert.equal(send(host, 10900, { rematch: 1 }).phase, 10);

    const fresh = send(guest, 10910, { rematch: 1, jump: 3 });
    assert.equal(fresh.phase, 2);
    assert.deepEqual(fresh.score, [0, 0]);
    assert.equal(fresh.round, 2);
    assert.equal(fresh.winner, 0);
    assert.equal(fresh.rematchMask, 0);
    assert.equal(fresh.hp, 4);
    assert.equal(fresh.peerHp, 4);
    assert.equal(fresh.life, 0);
    assert.equal(fresh.peerVisible, false);
    assert.deepEqual(fresh.shield, { self: 0, peer: 0, cooldown: 0, ack: 0 });

    assert.equal(send(host, 10920, { round: 2, x: 150, y: 225 }).phase, 2);
    assert.equal(send(guest, 10930, { round: 1, rematch: 1, x: 330, y: 315 }).phase, 2);
    const restart = send(guest, 10940, { round: 2, x: 510, y: 225 });
    assert.equal(restart.phase, 3);
    assert.equal(restart.countdown, 3000);
    assert.equal(restart.peerX, 150);
    assert.equal(send(host, 10940, { round: 2, x: 150, y: 225 }).peerX, 510);
    assert.equal(send(host, 13939, { round: 2, x: 150, y: 225 }).countdown, 1);
    const reopened = send(host, 13940, { round: 2, x: 150, y: 225, shieldRequest: 2 });
    assert.equal(reopened.phase, 4);
    assert.deepEqual(reopened.shield, { self: 450, peer: 0, cooldown: 2500, ack: 2 });
});

test('the right side can win, and leaving while the opponent waits closes the room', () => {
    const send = finishRound(guest);
    assert.equal(send(guest, 10590, { rematch: 1 }).rematchMask, 2);
    assert.equal(send(host, 10600, { flags: 2 }), undefined);
    assert.equal(send(guest, 10610, { rematch: 1 }).phase, 8);
});

test('both seats get the same hit until each acknowledges it, and lethal hits preserve the impact position', () => {
    const send = startCombat(510, 225, true, true, true);
    send(guest, 3040);
    const miss = send(host, 3040, { jump: 1 });
    assert.deepEqual(miss.hits, []);
    assert.deepEqual(send(guest, 3490).hits, []);

    for (let i = 0; i < 4; ++i) {
        const now = 3600 + i * 550;
        const id = i + 1;
        const expected = [{ id, x: 350, y: 225, flags: i === 3 ? 3 : 1, life: 0 }];
        send(guest, now - 1, { x: 350, hitAck: i });
        // The receiving game can miss this first snapshot and still get the event.
        const attacker = send(host, now, { jump: id + 1, hitAck: i });
        assert.deepEqual(attacker.hits, expected);
        assert.equal(attacker.peerHp, 3 - i);
        assert.deepEqual(attacker.score, [i === 3 ? 1 : 0, 0]);
        assert.deepEqual(send(host, now + 20, { jump: id + 1, hitAck: id }).hits, []);
        const victim = send(guest, now + 50, { x: 350, hitAck: i });
        assert.deepEqual(victim.hits, expected);
        assert.equal(victim.hp, 3 - i);
        assert.equal(attacker.peerVisible, i !== 3);
        // An ack for an event that does not exist cannot advance the cursor.
        assert.deepEqual(send(guest, now + 65, { x: 350, hitAck: id + 1 }).hits, expected);
        assert.deepEqual(send(guest, now + 90, { x: 350, hitAck: id }).hits, []);
    }
});

test('a new round discards unacknowledged hit effects and ignores earlier round acknowledgements', () => {
    const send = finishRound(host);
    const final = send(host, 10600, { rematch: 1, x: 330, y: 315 });
    assert.equal(final.phase, 10);
    assert.equal(final.hits[0].id, 1);
    const next = send(guest, 10610, { rematch: 1, hitAck: 1 });
    assert.equal(next.round, 2);
    assert.deepEqual(next.hits, []);
    const stale = send(host, 10620, { round: 1, hitAck: 1 });
    assert.equal(stale.round, 2);
    assert.deepEqual(stale.hits, []);
    send(host, 10630, { round: 2 });
    send(guest, 10640, { round: 2 });
    send(guest, 13640, { round: 2, x: 350, y: 315 });
    const newHit = send(host, 13640, { round: 2, x: 300, y: 315, jump: 1 });
    assert.deepEqual(newHit.hits, [{ id: 1, x: 350, y: 315, flags: 1, life: 0, deathEffect: 0 }]);
});

test('the sweep finds a hit between snapshots while stationary or out-of-range blades deal no damage', () => {
    const send = startCombat(350, 180);
    send(guest, 3040, { y: 270 });
    send(host, 3041, { y: 225, jump: 1 });
    for (let at = 3071; at <= 3221; at += 30) {
        send(guest, at, { x: 300, y: 275 });
        send(host, at + 3, { y: 225, jump: 1 });
    }
    assert.equal(send(guest, 3226, { x: 300, y: 275 }).hp, 3);
    send(guest, 3610, { x: 405, y: 225 });
    send(host, 3611, { y: 225, jump: 2 });
    for (let at = 3660; at <= 4100; at += 50) {
        send(guest, at, { x: 405, y: 225 });
        send(host, at + 2, { y: 225, jump: 2 });
    }
    assert.equal(send(guest, 4110, { x: 405, y: 225 }).hp, 3);
});

test('skills use the round clock and both seats recover the same draws after missed replies', () => {
    const draws = [arenaSkill.invincibleShield, arenaSkill.longSword, arenaSkill.longSword, arenaSkill.longSword];
    const send = startNetworkMatch(currentArena, 1, { drawSkill: () => {
        assert.ok(draws.length, 'only one draw per fighter per interval');
        return draws.shift();
    } });
    const empty = [0, 0];
    assert.deepEqual(send(host, 3049).skills, { self: empty, peer: empty, refresh: 0 });
    assert.equal(send(host, 3050).skills.refresh, 20000);
    for (const now of [6050, 11050, 16050, 21050]) {
        send(host, now);
        send(guest, now);
    }
    assert.deepEqual(send(host, 23049).skills, { self: empty, peer: empty, refresh: 1 });
    assert.deepEqual(send(host, 23050).skills, { self: [4, 5000], peer: [3, 10000], refresh: 20000 });
    assert.deepEqual(send(guest, 23250).skills, { self: [3, 9800], peer: [4, 4800], refresh: 19800 });
    const down = send(host, 23300, { environmentDeath: 1 });
    assert.equal(down.hp, 0);
    assert.equal(down.score[1], 1);
    assert.deepEqual(send(guest, 23950).skills.peer, [4, 4100]);
    const up = send(host, 23951, { life: 1, x: grandLeftX, y: grandLeftY });
    assert.equal(up.hp, 4);
    assert.deepEqual(up.skills.self, [4, 4099]);
    assert.deepEqual(send(host, 28049).skills.self, [4, 1]);
    assert.deepEqual(send(guest, 28050).skills.peer, empty);
    assert.deepEqual(send(host, 33049).skills.peer, [3, 1]);
    assert.deepEqual(send(guest, 33050).skills.self, empty);
    for (const player of [host, guest]) send(player, 38050);
    assert.deepEqual(send(guest, 43051).skills, { self: [3, 9999], peer: [3, 9999], refresh: 19999 });
    assert.equal(draws.length, 0);
});

function equippedFight(leftSkill, rightSkill, at = 0) {
    const fight = shieldFight();
    const skills = [leftSkill, rightSkill];
    grantSkills(fight.combat, at, () => skills.shift());
    return fight;
}

test('either opposing blade deals two damage once per swing, including lethal hits at one or two HP', () => {
    for (const x of [250, 350]) {
        const { right, frame, events } = equippedFight(arenaSkill.dualSwords, arenaSkill.longSword);
        frame(0, { left: { jump: 1 }, right: { x } });
        frame(225, { right: { x } });
        assert.equal(right.hp, 2);
        assert.equal(events.length, 1);
        frame(500, { left: { jump: 2 }, right: { x } });
        assert.equal(right.hp, 0);
        assert.equal(events[1].lethal, true);
    }
    const { right, frame, events } = equippedFight(arenaSkill.dualSwords, arenaSkill.miniCube);
    right.hp = 1;
    frame(100, { left: { jump: 1 } });
    assert.equal(right.hp, 0);
    assert.equal(events[0].lethal, true);
});

test('extended blade and mini hurtbox agree with the drawn tip and cube size', () => {
    for (const [attack, target, x, hp] of [
        [arenaSkill.none, arenaSkill.none, 374, 3], [arenaSkill.none, arenaSkill.miniCube, 374, 4],
        [arenaSkill.none, arenaSkill.miniCube, 368, 3], [arenaSkill.none, arenaSkill.none, 399, 4],
        [arenaSkill.longSword, arenaSkill.none, 399, 3], [arenaSkill.longSword, arenaSkill.none, 400, 4],
        [arenaSkill.longSword, arenaSkill.miniCube, 393, 3], [arenaSkill.longSword, arenaSkill.miniCube, 394, 4],
    ]) {
        const { frame, right } = equippedFight(attack, target);
        frame(1, { left: { jump: 1 }, right: { x } });
        assert.equal(right.hp, hp, `attack ${attack}, target ${target}, x ${x}`);
    }
});

test('the automatic shield repeatedly blocks dual damage and preserves an overlapping manual shield', () => {
    const { frame, right, events } = equippedFight(arenaSkill.dualSwords, arenaSkill.invincibleShield);
    frame(0, { left: { jump: 1 } });
    frame(500, { left: { jump: 2 } });
    frame(4900, { left: { jump: 3 }, right: { shield: 1 } });
    assert.equal(right.hp, 4);
    assert.equal(shieldRemaining(right, 4900), 450);
    assert.deepEqual(events.map(hit => hit.blocked), [true, true, true]);
    frame(5350, { left: { jump: 4 } });
    assert.equal(right.hp, 2);
});

test('swept contacts use the skill at the sample time across activation and expiration', () => {
    for (const [at, jumpAt, sampleAt, hp] of [[100, 80, 120, 3], [100, 5080, 5120, 4]]) {
        const { right, frame } = equippedFight(arenaSkill.miniCube, arenaSkill.invincibleShield, at);
        frame(jumpAt, { left: { jump: 1 }, right: { x: 375 } });
        frame(sampleAt, { right: { x: 340 } });
        assert.equal(right.hp, hp);
    }
    for (const [time, hp] of [[9999, 3], [10000, 4]]) {
        const { right, frame } = equippedFight(arenaSkill.longSword, arenaSkill.dualSwords);
        frame(time, { left: { jump: 1 }, right: { x: 399 } });
        assert.equal(right.hp, hp);
    }
});

test('finishing and replaying a round discard active skills and start a new 20 second clock', () => {
    const send = startNetworkMatch(currentArena, 1, { drawSkill: () => arenaSkill.miniCube });
    for (const now of [5000, 10000, 15000, 20000]) {
        send(host, now);
        send(guest, now);
    }
    for (let life = 0; life < 10; ++life) {
        const now = 23050 + 750 * life;
        assert.deepEqual(send(host, now).skills.self, [2, 10000 - 750 * life]);
        const death = send(guest, now, { life, environmentDeath: 1 });
        if (life === 9) assert.deepEqual(death.skills, { self: [0, 0], peer: [0, 0], refresh: 0 });
    }
    send(host, 30000, { rematch: 1 });
    assert.equal(send(guest, 30001, { rematch: 1 }).round, 2);
    send(guest, 30002, { round: 2 });
    send(host, 30003, { round: 2 });
    assert.deepEqual(send(guest, 33003, { round: 2 }).skills, { self: [0, 0], peer: [0, 0], refresh: 20000 });
});

test('a two-damage knockout gives exactly one point and both seats receive one lethal event', () => {
    const send = startNetworkMatch(currentArena, 1, { drawSkill: () => arenaSkill.dualSwords });
    for (const now of [5000, 10000, 15000, 20000, 23050]) {
        send(host, now, { x: 300, y: 315 });
        send(guest, now, { x: 350, y: 315 });
    }
    const first = send(host, 23051, { x: 300, y: 315, jump: 1 });
    assert.equal(first.peerHp, 2);
    assert.deepEqual(first.score, [0, 0]);
    send(guest, 23550, { x: 350, y: 315, hitAck: 1 });
    const lethal = send(host, 23551, { x: 300, y: 315, jump: 2, hitAck: 1 });
    const victim = send(guest, 23552, { x: 350, y: 315, hitAck: 1 });
    assert.equal(lethal.peerHp, 0);
    assert.equal(victim.hp, 0);
    assert.deepEqual(lethal.score, [1, 0]);
    assert.deepEqual(victim.score, lethal.score);
    assert.equal(lethal.hits.length, 1);
    assert.equal(lethal.hits[0].flags, 3);
    assert.deepEqual(victim.hits, lethal.hits);
});

test('quad swords can hit with all four blades in one jump and consume a manual block on only one blade', () => {
    for (const manual of [0, 1]) {
        const { right, events, frame } = equippedFight(arenaSkill.quadSwords, arenaSkill.none);
        frame(0, { left: { jump: 1 }, right: { shield: manual } });
        for (let time = 5; time <= 450; time += 5) frame(time);
        assert.equal(events.length, 4);
        assert.equal(events.filter(hit => hit.blocked).length, manual);
        assert.equal(right.hp, manual);
        assert.equal(events.filter(hit => hit.lethal).length, 1 - manual);
    }
    const guarded = equippedFight(arenaSkill.quadSwords, arenaSkill.invincibleShield);
    guarded.frame(0, { left: { jump: 1 } });
    for (let t = 10; t <= 450; t += 10) guarded.frame(t);
    assert.deepEqual(guarded.events.map(hit => hit.blocked), [true, true, true, true]);
    const expired = equippedFight(arenaSkill.quadSwords, arenaSkill.none);
    expired.frame(5000, { left: { jump: 1 }, right: { x: 250 } });
    assert.deepEqual(expired.events, []);
});

test('auto attack rotates while grounded, hitting once per rotation independently of jump input', () => {
    const { right, frame, events } = equippedFight(arenaSkill.autoAttack, arenaSkill.none, 100);
    frame(99);
    assert.equal(right.hp, 4);
    frame(100);
    assert.equal(right.hp, 3);
    for (let time = 110; time <= 550; time += 10) frame(time, { left: { jump: time } });
    assert.equal(right.hp, 2);
    assert.equal(events.length, 2);
    const late = equippedFight(arenaSkill.autoAttack, arenaSkill.none);
    late.frame(10000);
    late.frame(10450);
    assert.deepEqual(late.events, []);
    late.frame(10451, { left: { jump: 1 } });
    assert.equal(late.right.hp, 3);
});

test('heal is immediate once, has no stored charge at full HP, and cannot revive a defeated fighter', () => {
    for (const hp of [1, 2, 3, 4, 0]) {
        const { combat, right, frame } = shieldFight();
        right.hp = hp;
        grantSkills(combat, 100, () => arenaSkill.heal);
        frame(100);
        assert.equal(right.hp, hp ? 4 : 0);
        frame(101, { left: { jump: 1 } });
        frame(120);
        assert.equal(right.hp, hp ? 3 : 0);
    }
});

test('v22 broadcasts the eight-skill pool, a brief heal notice and the 15-second speed window to both seats', () => {
    const draws = [arenaSkill.superSpeed, arenaSkill.heal];
    const send = startNetworkMatch(currentArena, 0, { drawSkill: max => {
        assert.equal(max, 8);
        return draws.shift();
    } });
    for (const t of [5000, 10000, 15000, 20000]) {
        send(host, t);
        send(guest, t);
    }
    assert.deepEqual(send(host, 23050).skills, { self: [7, 15000], peer: [8, 1500], refresh: 20000 });
    assert.deepEqual(send(guest, 23050).skills, { self: [8, 1500], peer: [7, 15000], refresh: 20000 });
    assert.deepEqual(send(guest, 24550).skills.self, [0, 0]);
    for (const t of [28000, 33000, 38049]) {
        const live = send(host, t);
        assert.deepEqual(live.skills.self, [7, 38050 - t]);
        send(guest, t);
    }
    assert.deepEqual(send(host, 38050).skills.self, [0, 0]);
    const legacy = startNetworkMatch({ ...currentArena, version: 21 }, 0,
        { drawSkill: max => { assert.equal(max, 4); return arenaSkill.invincibleShield; } });
    for (const t of [5000, 10000, 15000, 20000]) { legacy(host, t); legacy(guest, t); }
    assert.deepEqual(legacy(host, 23050).skills.self, [4, 5000]);
});
