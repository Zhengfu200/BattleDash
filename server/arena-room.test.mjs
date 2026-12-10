import assert from 'node:assert/strict';
import test from 'node:test';
import { bundledArenaSpawns, createArenaRoom } from './arena-room.mjs';
import { bombTerrainForMap, jetpackTerrainForMap } from './bomb-terrain.mjs';
import { acceptCombatInput, acceptJetpackInput, advanceCombat, arenaSkill, createCombat, equippedSkill, grantSkills,
    jetpackActive, reportEnvironmentDeath, shieldCooldownRemaining, shieldRemaining, visibleJetpackShots } from './arena-combat.mjs';

const magic = 0x32304442;
const host = { session: 1n, port: 20001, role: 1 };
const guest = { session: 2n, port: 20002, role: 2 };
const lobbyRules = { version: 8, combat: true, point: true, rounds: true, deathEffects: true, lobby: true };
const networkRules = { ...lobbyRules, version: 9, network: true };
const shieldRules = { ...networkRules, version: 10, shield: true, effects: true };

function fixture(options) {
    let reply;
    let sentPackets = [];
    const socket = { send: packet => { reply = packet; sentPackets.push(Buffer.from(packet)); } };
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
        avatarFlags = 1, rotation = 0, lobbySkill = 0, castRequest = 0, swordSkin = 0, poseGeneration = 0,
        transformRequest = 0, fireRequest = 0, fireHeading = 0, fireHeld = false, jetpackAppearance = 0,
    } = {}) => {
        const packet = Buffer.alloc(map ? version >= 37 ? 976 : version >= 36 ? 544 :
            version >= 35 ? 376 : version >= 26 ? 352 : version >= 25 ? 344 : 264 :
            shield ? 256 : network ? 240 : lobby ? 224 : deathEffects ? 216 : appearance ? 200 : effects ? 192 : rounds ? 112 : point ? 96 : combat ? 88 : 64);
        packet.writeUInt32LE(magic, 0);
        packet.writeUInt32LE(seq, 4);
        packet.writeBigUInt64LE(player.session, 8);
        packet.writeBigUInt64LE(room, 16);
        packet.writeUInt32LE(version, 24);
        packet.writeUInt32LE(player.role, 28);
        packet.writeUInt32LE(flags, 32);
        packet.writeFloatLE(x, 36);
        packet.writeFloatLE(y, 40);
        packet.writeFloatLE(rotation, 44);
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
            packet.writeUInt32LE(lobbySkill, 112);
            packet.writeUInt32LE(environmentDeath, 216);
            packet.writeUInt32LE(loadedMap, 256);
            packet.writeUInt32LE(selection, 260);
        }
        if (packet.length >= 344) packet.writeUInt32LE(castRequest, 264);
        if (packet.length >= 352) packet.writeUInt32LE(swordSkin, 344);
        if (packet.length >= 376) packet.writeUInt32LE(poseGeneration, 352);
        if (packet.length >= 544) {
            packet.writeUInt32LE(transformRequest, 376);
            packet.writeUInt32LE(fireRequest, 380);
            packet.writeFloatLE(fireHeading, 384);
        }
        if (packet.length >= 976) {
            packet.writeUInt32LE(Number(fireHeld), 388);
            packet.writeUInt32LE(jetpackAppearance, 392);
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
        if (map && version >= 24 && result.phase === 1) {
            result.lobbySkills = { self: reply.readUInt32LE(212), peer: reply.readUInt32LE(236) };
        } else if (map && version >= 21) {
            const decode = offset => {
                const word = reply.readUInt32LE(offset);
                return version >= 22 ? [word & 15, word >>> 4] : [word & 7, word >>> 3];
            };
            result.skills = { self: decode(212), peer: decode(236), refresh: reply.readUInt32LE(260) };
        }
        if (map) result.map = reply.readUInt32LE(256);
        if (reply.length >= 344) {
            const cast = offset => ({
                id: reply.readUInt32LE(offset), kind: reply.readUInt32LE(offset + 4),
                x: reply.readFloatLE(offset + 8), y: reply.readFloatLE(offset + 12), age: reply.readUInt32LE(offset + 20),
            });
            result.equipped = {
                ack: reply.readUInt32LE(264), cooldown: reply.readUInt32LE(268),
                frozen: reply.readUInt32LE(272), peerFrozen: reply.readUInt32LE(276),
                freezePose: [reply.readFloatLE(280), reply.readFloatLE(284), reply.readFloatLE(288), reply.readUInt32LE(292)],
                self: cast(296), peer: cast(320),
            };
        }
        if (reply.length >= 352) result.swordSkins = [reply.readUInt32LE(344), reply.readUInt32LE(348)];
        if (reply.length >= 376) result.snapshot = {
            inputAck: reply.readUInt32LE(352), tick: reply.readUInt32LE(356),
            sequence: reply.readUInt32LE(360), time: reply.readUInt32LE(364), peerGeneration: reply.readUInt32LE(368),
        };
        return result;
    };
    send.tick = now => {
        sentPackets = [];
        arena.tick(now);
        return sentPackets;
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

function startNetworkMatch(rules = networkRules, mapId = 0, options = {}) {
    const send = fixture(options);
    const { room } = send(host, 1, 0, rules);
    const fields = { ...rules, room, lobbyEpoch: 1, loadedMap: mapId };
    send(guest, 1, 10, fields);
    const seq = [1, 1];
    if (mapId) {
        send(host, ++seq[0], 15, { ...fields, selection: mapId });
        fields.lobbyEpoch = 2;
    }
    const [hostSkill, guestSkill] = options.loadouts ?? [0, 0];
    if (hostSkill) send(host, ++seq[0], 16, { ...fields, lobbySkill: hostSkill });
    if (guestSkill) send(guest, ++seq[1], 17, { ...fields, lobbySkill: guestSkill });
    send(host, ++seq[0], 20, { ...fields, lobbySkill: hostSkill, lobbyReady: 1 });
    send(guest, ++seq[1], 30, { ...fields, lobbySkill: guestSkill, lobbyReady: 1 });
    send(host, ++seq[0], 40, { ...fields, flags: 1, rtt: 19 });
    send(guest, ++seq[1], 50, { ...fields, flags: 1, rtt: 84 });
    const update = (player, now, avatar = {}) =>
        send(player, ++seq[player.role - 1], now, { ...fields, flags: 1, ...avatar });
    update.tick = now => send.tick(now);
    return update;
}

const arenaWithSpike = { ...shieldRules, version: 11 };
const currentArena = { ...shieldRules, version: 23, map: true };
const readyRoom = { ...currentArena, version: 24, appearance: true, loadedMap: 0 };
const equippedRoom = { ...readyRoom, version: 25 };
const swordSkinRoom = { ...readyRoom, version: 26 };
const persistentLaserRoom = { ...readyRoom, version: 27 };

test('new rooms default to Grand Arena and cannot select Classic', () => {
    const send = fixture();
    const rules = { ...readyRoom, version: 29, loadedMap: 1 };
    const opened = send(host, 1, 0, rules);
    assert.equal(opened.map, 1);
    const room = { ...rules, room: opened.room, lobbyEpoch: opened.lobby.epoch };
    assert.equal(send(guest, 1, 10, room).map, 1);
    assert.equal(send(host, 2, 20, { ...room, selection: 3 }).map, 3);
    const updated = { ...room, lobbyEpoch: opened.lobby.epoch + 1, loadedMap: 3 };
    const rejected = send(host, 3, 30, { ...updated, selection: 0 });
    assert.equal(rejected.map, 3);
    assert.equal(rejected.lobby.epoch, updated.lobbyEpoch);
    assert.equal(send(host, 4, 40, { ...updated, selection: 2 }).map, 2);
    assert.equal(fixture()(host, 1, 0, { ...rules, version: 28 }).map, 0);
});

test('sword skins are confirmed in seat order and locked by the ready handshake', () => {
    const send = fixture();
    const opened = send(host, 1, 0, { ...swordSkinRoom, swordSkin: 5 });
    const rules = { ...swordSkinRoom, room: opened.room, lobbyEpoch: opened.lobby.epoch };
    assert.deepEqual(opened.swordSkins, [0, 0], 'a saved preference still needs a room and epoch');
    assert.deepEqual(send(host, 2, 10, { ...rules, swordSkin: 5 }).swordSkins, [5, 0]);
    assert.deepEqual(send(guest, 1, 20, { ...rules, swordSkin: 2 }).swordSkins, [5, 2]);
    assert.deepEqual(send(host, 3, 30, { ...rules, swordSkin: 5 }).swordSkins, [5, 2]);
    let seq = 3;
    for (let skin = 0; skin <= 5; ++skin) {
        assert.deepEqual(send(host, ++seq, seq * 10, { ...rules, swordSkin: skin }).swordSkins, [skin, 2]);
    }
    for (const invalid of [6, 0xffffffff]) {
        assert.deepEqual(send(host, ++seq, seq * 10, { ...rules, swordSkin: invalid }).swordSkins, [5, 2]);
    }
    const unconfirmed = send(host, ++seq, seq * 10, { ...rules, swordSkin: 3, lobbyReady: 1 });
    assert.equal(unconfirmed.lobby.ready, 0);
    assert.deepEqual(unconfirmed.swordSkins, [5, 2]);
    assert.equal(send(host, ++seq, seq * 10, { ...rules, swordSkin: 5, lobbyReady: 1 }).lobby.ready, 1);
    const locked = send(host, ++seq, seq * 10, { ...rules, swordSkin: 3, lobbyReady: 1 });
    assert.equal(locked.lobby.ready, 1);
    assert.deepEqual(locked.swordSkins, [5, 2]);
    const cancelled = send(host, ++seq, seq * 10, { ...rules, swordSkin: 3 });
    assert.equal(cancelled.lobby.ready, 0);
    assert.deepEqual(cancelled.swordSkins, [5, 2]);
    assert.deepEqual(send(host, ++seq, seq * 10, { ...rules, swordSkin: 3 }).swordSkins, [3, 2]);
    assert.equal(send(host, seq - 1, seq * 10 + 1, { ...rules, swordSkin: 4 }), undefined);
    assert.deepEqual(send(guest, 2, seq * 10 + 2, { ...rules, swordSkin: 2 }).swordSkins, [3, 2]);
});

test('both sword skins survive map selection, play, respawn and a rematch', () => {
    const send = fixture();
    const { room } = send(host, 1, 0, swordSkinRoom);
    const initial = { ...swordSkinRoom, room, lobbyEpoch: 1 };
    const hostLoadout = { swordSkin: 1, lobbySkill: equippedSkill.laser };
    const guestLoadout = { swordSkin: 4 };
    const skins = [1, 4];
    send(host, 2, 10, { ...initial, ...hostLoadout });
    send(guest, 1, 15, { ...initial, ...guestLoadout });
    send(host, 3, 20, { ...initial, ...hostLoadout, lobbyReady: 1 });
    const changed = send(host, 4, 25, { ...initial, ...hostLoadout, selection: 1, swordSkin: 5 });
    assert.equal(changed.map, 1);
    assert.deepEqual(changed.lobby, { epoch: 2, present: 3, ready: 0 });
    assert.deepEqual(changed.swordSkins, skins);
    const selected = { ...initial, lobbyEpoch: 2, loadedMap: 1 };
    assert.deepEqual(send(guest, 2, 26, { ...initial, loadedMap: 1, swordSkin: 3 }).swordSkins, skins);
    assert.deepEqual(send(guest, 3, 27, { ...selected, loadedMap: 0, swordSkin: 3 }).swordSkins, skins);
    send(host, 5, 28, { ...selected, ...hostLoadout, lobbyReady: 1 });
    const loading = send(guest, 4, 29, { ...selected, ...guestLoadout, lobbyReady: 1 });
    assert.equal(loading.phase, 2);
    assert.deepEqual(loading.swordSkins, skins);

    const inGame = { ...selected, flags: 1, swordSkin: 5, y: 315 };
    const left = { ...inGame, x: 270 };
    const right = { ...inGame, x: 1200 };
    let hostSeq = 5;
    let guestSeq = 4;
    send(host, ++hostSeq, 40, left);
    assert.deepEqual(send(guest, ++guestSeq, 50, right).swordSkins, skins);
    const playing = send(host, ++hostSeq, 3050, { ...left, castRequest: 1 });
    assert.equal(playing.phase, 4);
    assert.equal(playing.equipped.ack, 1, 'the equipped skill prefix remains usable');
    assert.deepEqual(playing.swordSkins, skins);
    for (let life = 0; life < 10; ++life) {
        const now = 3200 + life * 750;
        const dead = send(guest, ++guestSeq, now, { ...right, life, environmentDeath: 1 });
        assert.deepEqual(dead.score, [life + 1, 0]);
        assert.deepEqual(dead.swordSkins, skins);
        assert.deepEqual(send(host, ++hostSeq, now + 651, left).swordSkins, skins);
    }
    const finished = send(host, ++hostSeq, 10700, { ...left, rematch: 1 });
    assert.equal(finished.phase, 10);
    const rematch = send(guest, ++guestSeq, 10710, { ...right, rematch: 1 });
    assert.equal(rematch.round, 2);
    assert.equal(rematch.map, 1);
    assert.deepEqual(rematch.swordSkins, skins);
    send(host, ++hostSeq, 10720, { ...left, round: 2 });
    send(guest, ++guestSeq, 10730, { ...right, round: 2 });
    assert.deepEqual(send(host, ++hostSeq, 13730, { ...left, round: 2 }).swordSkins, skins);
    assert.deepEqual(send(guest, ++guestSeq, 13731, { ...right, round: 2 }).swordSkins, skins);
});

test('protocols 25 and 26 get the version mismatch reply in their own packet layout', () => {
    for (const [hostRules, guestRules] of [[swordSkinRoom, equippedRoom], [equippedRoom, swordSkinRoom]]) {
        const send = fixture();
        const { room } = send(host, 1, 0, hostRules);
        const mismatch = send(guest, 1, 10, { ...guestRules, room });
        assert.equal(mismatch.phase, 7);
        assert.deepEqual(mismatch.swordSkins, guestRules.version === 26 ? [0, 0] : undefined);
        const compatible = send(guest, 2, 20, { ...hostRules, room });
        assert.equal(compatible.lobby.present, 3, 'the incompatible guest did not take a seat');
    }
});

test('fireball sweeps the eight rays for five tiles and the volley can only hit once', () => {
    for (const [x, y, expectedHp] of [[250, 400, 3], [185, 485, 3], [272, 400, 4], [220, 465, 4], [100, 400, 3]]) {
        const send = startNetworkMatch(equippedRoom, 0, { loadouts: [equippedSkill.fireball, 0] });
        const launch = { x: 100, y: 400, castRequest: 1 };
        send(guest, 3050, { x, y });
        const started = send(host, 3051, launch);
        assert.equal(started.equipped.self.kind, equippedSkill.fireball);
        assert.equal(started.equipped.cooldown, 5000);
        for (let now = 3100; now <= 3500; now += 50) send(guest, now, { x, y });
        const end = send(host, 3510, launch);
        assert.equal(end.peerHp, expectedHp, `target at ${x},${y}`);
        assert.equal(end.equipped.self.id, 0);
        assert.equal(end.hits.length, 4 - expectedHp);
    }
});

test('laser hits at long range along a cardinal ray only and a cooldown cannot be queued', () => {
    for (const [x, y, expectedHp] of [[6000, 400, 3], [100, 8000, 3], [6000, 4050, 4]]) {
        const send = startNetworkMatch(equippedRoom, 0, { loadouts: [equippedSkill.laser, 0] });
        const pose = { x: 100, y: 400 };
        send(host, 3030, { ...pose, castRequest: 1 });
        send(guest, 3050, { x, y });
        assert.equal(send(host, 3051, { ...pose, castRequest: 1 }).equipped.self.id, 0);
        const hit = send(host, 3060, { ...pose, castRequest: 2 });
        assert.equal(hit.peerHp, expectedHp);
        assert.equal(hit.equipped.self.kind, equippedSkill.laser);
        const opponent = send(guest, 3130, { x, y });
        assert.equal(opponent.equipped.cooldown, 0);
        assert.equal(opponent.equipped.peer.id, 2);
        assert.equal(send(host, 3140, { ...pose, castRequest: 3 }).equipped.ack, 3);
        send(guest, 7700, { x, y });
        assert.equal(send(host, 8060, { ...pose, castRequest: 3 }).equipped.self.id, 0);
        send(guest, 8061, { x, y });
        assert.equal(send(host, 8062, { ...pose, castRequest: 4 }).equipped.self.id, 4);
        assert.equal(send(host, 8063, { ...pose, castRequest: 3 }).equipped.ack, 4);
    }
});

test('persistent laser stays at the cast position until the first hit and both sides see it disappear', () => {
    const send = startNetworkMatch(persistentLaserRoom, 0, { loadouts: [equippedSkill.laser, 0] });
    const away = { x: 6050, y: 450 };
    send(guest, 3050, away);
    const launch = send(host, 3051, { x: 100, y: 400, castRequest: 1 });
    assert.deepEqual(launch.equipped.self, { id: 1, kind: equippedSkill.laser, x: 100, y: 400, age: 0 });
    assert.equal(launch.peerHp, 4);
    assert.equal(launch.equipped.cooldown, 5000);
    const moved = send(host, 5000, { x: 200, y: 450 });
    assert.deepEqual(moved.equipped.self, { ...launch.equipped.self, age: 1949 });
    const otherView = send(guest, 5001, away);
    assert.deepEqual(otherView.equipped.peer, { ...launch.equipped.self, age: 1950 });
    assert.equal(otherView.equipped.cooldown, 0);
    const hit = send(guest, 5011, { ...away, y: 400 });
    assert.equal(hit.hp, 3);
    assert.equal(hit.equipped.peer.id, 0);
    assert.equal(hit.hits.length, 1);
    const casterView = send(host, 5012, { x: 200, y: 450 });
    assert.equal(casterView.peerHp, 3);
    assert.equal(casterView.equipped.self.id, 0);
    assert.deepEqual(casterView.hits, hit.hits);
    const secondRay = send(guest, 5100, { x: 100, y: 400, hitAck: hit.hits[0].id });
    assert.equal(secondRay.hp, 3);
    assert.deepEqual(secondRay.hits, []);
});

test('persistent laser checks all four directions at launch with one shared hit at the center', () => {
    for (const [x, y] of [[-5000, 400], [5000, 400], [100, -5000], [100, 5000], [100, 400]]) {
        const send = startNetworkMatch(persistentLaserRoom, 0, { loadouts: [equippedSkill.laser, 0] });
        send(guest, 3050, { x, y });
        const launch = send(host, 3051, { x: 100, y: 400, castRequest: 1 });
        assert.equal(launch.peerHp, 3);
        assert.equal(launch.hits.length, 1);
        assert.equal(launch.equipped.self.id, 0);
    }
});

test('persistent laser sweeps fast movement, ignores the teleport path and respects Cube rotation', () => {
    for (const [startY, endY, rotation, hp] of [[350, 450, 0, 3], [310, 490, 0, 4], [427, 427, 0, 4], [427, 427, 45, 3]]) {
        const send = startNetworkMatch(persistentLaserRoom, 0, { loadouts: [equippedSkill.laser, 0] });
        send(guest, 3050, { x: 500, y: startY });
        send(host, 3051, { x: 100, y: 400, castRequest: 1 });
        const after = send(guest, 3053, { x: 500, y: endY, rotation });
        assert.equal(after.hp, hp, `start ${startY}, end ${endY}, rotation ${rotation}`);
        assert.equal(after.equipped.peer.id, hp === 3 ? 0 : 1);
    }
});

test('persistent laser stops at the three-second boundary and ignores stale or pre-cast motion', () => {
    for (const [touchAt, hp] of [[6050, 3], [6051, 4], [6052, 4]]) {
        const send = startNetworkMatch(persistentLaserRoom, 0, { loadouts: [equippedSkill.laser, 0] });
        const away = { x: 500, y: 450 };
        send(guest, 3050, away);
        send(host, 3051, { x: 100, y: 400, castRequest: 1 });
        const stillActive = send(guest, 6049, away);
        assert.equal(stillActive.equipped.peer.age, 2998);
        const ended = send(guest, touchAt, { ...away, y: 421 });
        assert.equal(ended.hp, hp);
        assert.equal(ended.equipped.peer.id, 0);
    }

    const send = startNetworkMatch(persistentLaserRoom, 0, { loadouts: [equippedSkill.laser, 0] });
    send(guest, 3050, { x: 500, y: 400 });
    const launch = send(host, 3350, { x: 100, y: 400, castRequest: 1 });
    assert.equal(launch.peerHp, 4);
    assert.equal(launch.equipped.self.id, 1);
    assert.equal(send(guest, 3351, { x: 500, y: 450 }).hp, 4);

    const beforeCast = startNetworkMatch(persistentLaserRoom, 0, { loadouts: [equippedSkill.laser, 0] });
    beforeCast(guest, 3050, { x: 500, y: 350 });
    beforeCast(host, 3090, { x: 100, y: 400, castRequest: 1 });
    assert.equal(beforeCast(guest, 3100, { x: 500, y: 450 }).hp, 4);
});

test('manual and invincible shields consume a persistent laser without losing health', () => {
    for (const invincible of [false, true]) {
        const send = startNetworkMatch(persistentLaserRoom, 0, {
            loadouts: [equippedSkill.laser, 0], drawSkill: () => arenaSkill.invincibleShield,
        });
        const origin = { x: 100, y: 400 };
        const away = { x: 500, y: 450 };
        if (invincible) {
            for (let now = 3050; now <= 23050; now += 1000) {
                send(host, now, origin);
                send(guest, now, away);
            }
        }
        const at = invincible ? 23100 : 3050;
        send(guest, at, { ...away, shieldRequest: 1 });
        send(host, at + 1, { ...origin, castRequest: 1 });
        const blocked = send(guest, at + 50, { ...away, y: 400 });
        assert.equal(blocked.hp, 4);
        assert.equal(blocked.equipped.peer.id, 0);
        assert.equal(blocked.hits.length, 1);
        assert.equal(blocked.hits[0].flags, 5);
        assert.equal(blocked.shield.self, invincible ? 400 : 0);
        assert.equal(send(host, at + 60, origin).equipped.self.id, 0);
    }
});

test('persistent laser can hit a confirmed respawn while it is still active', () => {
    const send = startNetworkMatch(persistentLaserRoom, 1, { loadouts: [equippedSkill.laser, 0] });
    const away = { x: 1410, y: 380 };
    send(guest, 3050, away);
    send(host, 3051, { x: 270, y: 315, castRequest: 1 });
    assert.equal(send(guest, 3100, { ...away, environmentDeath: 1 }).hp, 0);
    const unconfirmed = send(guest, 3800, { x: 1410, y: 315, life: 1 });
    assert.equal(unconfirmed.hp, 4);
    assert.equal(unconfirmed.equipped.peer.id, 1);
    const respawn = send(guest, 3801, { x: 1200, y: 315, life: 1 });
    assert.equal(respawn.hp, 3);
    assert.equal(respawn.equipped.peer.id, 0);
});

test('protocol 27 rejects protocol 26 peers, and protocol 26 keeps its instantaneous laser', () => {
    for (const [hostRules, guestRules] of [[persistentLaserRoom, swordSkinRoom], [swordSkinRoom, persistentLaserRoom]]) {
        const send = fixture();
        const { room } = send(host, 1, 0, hostRules);
        assert.equal(send(guest, 1, 5, { ...guestRules, room }).phase, 7);
    }
    const send = startNetworkMatch(swordSkinRoom, 0, { loadouts: [equippedSkill.laser, 0] });
    send(guest, 3050, { x: 500, y: 450 });
    assert.equal(send(host, 3051, { x: 100, y: 400, castRequest: 1 }).equipped.self.id, 1);
    const moved = send(guest, 3100, { x: 500, y: 400 });
    assert.equal(moved.hp, 4);
    assert.equal(moved.equipped.peer.id, 1);
    assert.equal(send(guest, 3231, { x: 500, y: 400 }).equipped.peer.id, 0);
});

test('homing spike follows a turning target, deals two hearts and expires after three seconds', () => {
    for (const reachable of [true, false]) {
        const send = startNetworkMatch(equippedRoom, 0, { loadouts: [equippedSkill.homingSpike, 0] });
        const x = reachable ? 380 : 3000;
        send(guest, 3050, { x, y: 400 });
        const started = send(host, 3051, { x: 100, y: 400, castRequest: 1 });
        assert.equal(started.equipped.self.kind, equippedSkill.homingSpike);
        const moving = send(guest, 3300, { x, y: 520 });
        assert.ok(moving.equipped.peer.x > 100);
        assert.ok(moving.equipped.peer.y > 400);
        for (let now = 3350; now <= 6050; now += 50) send(guest, now, { x, y: 520 });
        const end = send(host, 6051, { x: 100, y: 400 });
        assert.equal(end.peerHp, reachable ? 2 : 4);
        assert.equal(end.equipped.self.id, 0);
    }
});

test('protocol 30 freezes across the arena and reports a flight age above three seconds', () => {
    for (const version of [29, 30]) {
        const send = startNetworkMatch({ ...equippedRoom, version }, 2, {
            loadouts: [equippedSkill.freezeFireball, 0],
        });
        send(guest, 3050, { x: 1640, y: 400 });
        send(host, 3051, { x: 100, y: 400, castRequest: 1 });
        const midway = send(guest, 6052, { x: 1640, y: 400 });
        assert.equal(midway.equipped.peer.age, version === 30 ? 3001 : 0);
        const hit = send(guest, 6500, { x: 1640, y: 400 });
        assert.equal(hit.hp, 4);
        assert.equal(hit.equipped.frozen > 0, version === 30);
        assert.equal(send(host, 7051, { x: 100, y: 400 }).equipped.self.id, 0);
    }
});

test('protocol 30 halves homing spike speed and keeps its three-second lifetime', () => {
    for (const [version, x] of [[29, 268], [30, 184]]) {
        const send = startNetworkMatch({ ...equippedRoom, version }, 2, {
            loadouts: [equippedSkill.homingSpike, 0],
        });
        send(guest, 3050, { x: 3000, y: 400 });
        send(host, 3051, { x: 100, y: 400, castRequest: 1 });
        const moving = send(guest, 3451, { x: 3000, y: 400 });
        assert.equal(moving.equipped.peer.x, x);
        assert.equal(send(guest, 6051, { x: 3000, y: 400 }).equipped.peer.id, 0);
    }
});

test('bomb terrain uses the same floor under each bundled arena spawn', () => {
    for (let map = 1; map <= 3; ++map) {
        const terrain = bombTerrainForMap(map);
        for (const [x, y] of bundledArenaSpawns[map]) {
            assert.ok(terrain.some(tile => Math.abs(tile.x - x) <= tile.halfWidth && tile.y === y - 30));
        }
    }
});

test('bomb follows an arc, detonates on Arena 91 terrain and applies one shared blast', () => {
    for (const [targetX, shield, expectedHp] of [[4670, false, 6], [4670, true, 8], [4850, false, 8]]) {
        const send = startNetworkMatch({ ...equippedRoom, version: 33 }, 3, {
            loadouts: [equippedSkill.bomb, 0],
        });
        const target = { x: targetX, y: 285 };
        send(guest, 3050, target);
        const cast = send(host, 3051, { x: 4425, y: 285, castRequest: 1 }).equipped.self;
        assert.equal(cast.kind, equippedSkill.bomb);
        assert.equal(cast.x, 4425);
        let victim = send(guest, 3200, target);
        assert.equal(victim.equipped.peer.kind, equippedSkill.bomb);
        assert.equal(victim.hp, 8);
        for (let at = 3250; at <= 4100 && victim.equipped.peer.kind !== equippedSkill.bombBlast; at += 50) {
            victim = send(guest, at, { ...target, shieldRequest: shield && at >= 3500 ? 1 : 0 });
        }
        const blast = victim.equipped.peer;
        assert.equal(blast.kind, equippedSkill.bombBlast);
        assert.equal(blast.id, cast.id);
        assert.ok(blast.x > cast.x + 150);
        assert.equal(victim.hp, expectedHp);
        const hostView = send(host, 3840, { x: 4425, y: 285 });
        assert.equal(hostView.equipped.self.kind, equippedSkill.bombBlast);
        assert.equal(hostView.equipped.self.x, blast.x);
        assert.equal(hostView.peerHp, victim.hp);
        assert.equal(send(guest, 4500, target).equipped.peer.id, 0);
    }
});

test('protocol 34 uses the pose at the bomb impact through 160 ms packet gaps', () => {
    for (const [targetX, shield, expectedHp] of [[4670, false, 6], [4670, true, 8], [4850, false, 8]]) {
        const send = startNetworkMatch({ ...equippedRoom, version: 34 }, 3, {
            loadouts: [equippedSkill.bomb, 0],
        });
        const target = { x: targetX, y: 285 };
        send(guest, 3050, target);
        send(host, 3051, { x: 4425, y: 285, castRequest: 1 });
        for (const at of [3211, 3371, 3531, 3691, 3851]) {
            send(host, at - 1, { x: 4425, y: 285 });
            send(guest, at, { ...target, shieldRequest: shield && at === 3531 ? 1 : 0 });
        }
        const victim = send(guest, 3910, target);
        assert.equal(victim.equipped.peer.kind, equippedSkill.bombBlast);
        assert.equal(victim.hp, expectedHp);
        assert.equal(victim.hits.length, targetX === 4670 ? 1 : 0);
        assert.deepEqual(send(host, 3935, { x: 4425, y: 285 }).hits, victim.hits);
    }
});

test('protocol 35 advances on server ticks and broadcasts one shared snapshot to both seats', () => {
    const rules = { ...equippedRoom, version: 35 };
    const send = startNetworkMatch(rules, 3, { loadouts: [equippedSkill.bomb, 0] });
    send(host, 3055, { x: 4425, y: 285, poseGeneration: 2, castRequest: 1 });
    send(guest, 3056, { x: 4670, y: 285 });
    const snapshots = send.tick(3068);
    assert.equal(snapshots.length, 2);
    assert.ok(snapshots.every(packet => packet.length === 376));
    assert.equal(snapshots[0].readUInt32LE(4), snapshots[1].readUInt32LE(4));
    assert.equal(snapshots[0].readUInt32LE(356), snapshots[1].readUInt32LE(356));
    assert.ok(snapshots[0].readUInt32LE(356) > 0);
    assert.equal(snapshots[0].readUInt32LE(360), snapshots[0].readUInt32LE(4));
    assert.ok(snapshots[0].readUInt32LE(352) > 2);
    assert.equal(snapshots[1].readUInt32LE(368), 2);
});

function jetpackMatch({ distance = 50, terrain = [], rapidFire = false } = {}) {
    const spawns = [[300, 300], [300 + distance, 300]];
    const combat = createCombat(false, spawns, true, true, true, true, [], 2, true, terrain, rapidFire);
    const [left, right] = combat.fighters;
    const hits = [];
    const newer = (a, b) => a > b;
    function input(fighter, at, { jump = 0, shield = 0, cast = 0, transform = 0, fire = 0, heading = 0, held = false } = {}) {
        const packet = Buffer.alloc(88);
        packet.writeFloatLE(fighter.spawnX, 36);
        packet.writeFloatLE(fighter.spawnY, 40);
        packet.writeUInt32LE(1, 60);
        packet.writeUInt32LE(jump, 64);
        packet.writeUInt32LE(fighter.life, 68);
        acceptCombatInput(fighter, packet, true, true, at, newer, shield, cast);
        acceptJetpackInput(fighter, at, fighter.life, transform, fire, heading, newer, held);
        return packet;
    }
    function frame(at, a, b) {
        const packets = [input(left, at, a), input(right, at, b)];
        advanceCombat(combat, at, event => hits.push(event));
        return packets;
    }
    return { combat, left, right, frame, hits };
}

test('Jetpack counts three Cube sword deaths across environment deaths and recharges after use', () => {
    const { frame, left, right, hits } = jetpackMatch();
    let at = 100;
    let jump = 0;
    const knockOut = () => {
        right.hp = 1;
        frame(at, { jump: ++jump });
        assert.equal(right.hp, 0);
        at += 650;
        frame(at++);
    };
    knockOut();
    knockOut();
    const [, victim] = frame(at);
    reportEnvironmentDeath(right, victim, at, hit => hits.push(hit));
    assert.equal(right.jetpack.swordDeaths, 2);
    frame(at += 650);
    at++;
    knockOut();
    knockOut();
    assert.equal(right.jetpack.swordDeaths, 3);
    right.hp = 2.5;
    frame(at, undefined, { transform: 1 });
    assert.ok(jetpackActive(right, at + 19_999));
    assert.equal(right.jetpack.swordDeaths, 0);
    frame(at += 20_000, undefined, { transform: 1 });
    assert.equal(jetpackActive(right, at), false);
    assert.equal(right.hp, 2.5);
    assert.equal(left.hp, 4);
    at++;
    knockOut();
    knockOut();
    knockOut();
    assert.equal(right.jetpack.swordDeaths, 3);
});

test('Jetpacks overlap independently, and Cube sword damage kills a Jetpack through its paused shield', () => {
    const { frame, left, right, hits } = jetpackMatch();
    left.jetpack.swordDeaths = right.jetpack.swordDeaths = 3;
    frame(100, { transform: 1 });
    frame(200, undefined, { transform: 1, shield: 1 });
    assert.ok(jetpackActive(left, 200) && jetpackActive(right, 200));
    assert.equal(shieldRemaining(right, 201), 0);
    frame(201, { jump: 1 }, { jump: 1, shield: 2, cast: 1 });
    assert.equal(hits.length, 0);
    frame(20_101, { jump: 2 });
    assert.equal(right.hp, 0);
    assert.equal(hits.filter(hit => hit.lethal).length, 1);
    assert.equal(right.jetpack.swordDeaths, 0);
    frame(20_751);
    assert.equal(right.hp, 4);
    assert.equal(right.life, 1);
    assert.equal(jetpackActive(right, 20_751), false);
});

test('Jetpack fireball survives the shooter and deals one heart with one shared impact', () => {
    const { combat, frame, left, right, hits } = jetpackMatch({ distance: 200 });
    left.jetpack.swordDeaths = 3;
    frame(100, { transform: 1 });
    frame(110, { fire: 1 });
    frame(111, { fire: 2 });
    assert.equal(combat.jetpackShots.length, 1);
    const [shooter] = frame(115);
    reportEnvironmentDeath(left, shooter, 115, hit => hits.push(hit));
    frame(330);
    assert.equal(right.hp, 3);
    const [impact] = visibleJetpackShots(combat, 330);
    assert.equal(impact.id, 1);
    assert.equal(impact.burst, true);
    assert.ok(Math.abs(impact.x - 478) < 1);
    frame(420);
    assert.equal(right.hp, 3);
    assert.equal(hits.length, 2);
});

test('Jetpack fireball stops at the wall first and other Jetpacks take no fire damage', () => {
    for (const obstacle of [false, true]) {
        const terrain = obstacle ? [{ x: 400, y: 300, halfWidth: 15, halfHeight: 15, cos: 1, sin: 0 }] : [];
        const { combat, frame, left, right, hits } = jetpackMatch({ distance: 200, terrain });
        left.jetpack.swordDeaths = right.jetpack.swordDeaths = 3;
        frame(100, { transform: 1 }, obstacle ? {} : { transform: 1 });
        frame(110, { fire: 1 });
        frame(300);
        frame(360);
        assert.equal(right.hp, 4);
        assert.equal(hits.length, 0);
        const [shot] = visibleJetpackShots(combat, 360);
        assert.equal(Boolean(shot.burst), obstacle);
        if (obstacle) assert.equal(shot.x, 378);
        frame(1109, { fire: 2 });
        assert.equal(combat.nextJetpackShot, 2);
        frame(1110, { fire: 3 });
        assert.equal(combat.nextJetpackShot, 3);
    }
});

test('rapid Jetpack fire uses 200 ms boundaries and stops on release or a stale held input', () => {
    const { combat, frame, left, hits } = jetpackMatch({ distance: 200, rapidFire: true });
    left.jetpack.swordDeaths = 3;
    frame(100, { transform: 1 });
    frame(120, { held: true });
    frame(319, { held: true, heading: Math.PI / 2 });
    assert.equal(combat.nextJetpackShot, 2);
    frame(320, { held: true, heading: Math.PI / 2 });
    assert.equal(combat.nextJetpackShot, 3);
    assert.equal(combat.jetpackShots[1].heading, Math.PI / 2);
    frame(519, { held: true });
    frame(520);
    assert.equal(combat.nextJetpackShot, 3);
    frame(540, { held: true, heading: Math.PI / 2 });
    assert.equal(combat.nextJetpackShot, 4);
    advanceCombat(combat, 740, hit => hits.push(hit));
    assert.equal(combat.nextJetpackShot, 4);
});

test('rapid fire retains every projectile when both Jetpacks hold fire', () => {
    const { combat, frame, left, right } = jetpackMatch({ distance: 200, rapidFire: true });
    left.jetpack.swordDeaths = right.jetpack.swordDeaths = 3;
    frame(100, { transform: 1 }, { transform: 1 });
    const up = { held: true, heading: Math.PI / 2 };
    for (let at = 110; at <= 1910; at += 10) frame(at, up, up);
    assert.equal(visibleJetpackShots(combat, 1910).length, 20);
    assert.equal(new Set(visibleJetpackShots(combat, 1910).map(shot => shot.id)).size, 20);
});

test('protocol 37 carries the extended rapid fire snapshot and rejects mixed protocol 36 peers', () => {
    const rules = { ...equippedRoom, version: 37 };
    const join = fixture();
    const opened = join(host, 1, 0, rules);
    assert.equal(join(guest, 1, 1, { ...rules, version: 36, room: opened.room }).phase, 7);
    const send = startNetworkMatch(rules, 3);
    send(host, 3055, { x: 4425, y: 285, fireHeld: true });
    send(guest, 3056, { x: 4670, y: 285 });
    const replies = send.tick(3068);
    assert.equal(replies.length, 2);
    assert.ok(replies.every(packet => packet.length === 976));
    assert.equal(replies[0].readUInt32LE(400 + 23 * 24), 0);
});

test('protocol 37 relays each selected Cube and Jetpack together, with legacy and invalid replies safe', () => {
    const send = startNetworkMatch({ ...equippedRoom, version: 37 }, 3);
    const hostAppearance = 329 | (7 << 10) | (1 << 20);
    const guestAppearance = 23 | (39 << 10);
    send(host, 3055, { x: 4425, y: 285, icon: 329, jetpackAppearance: hostAppearance });
    send(guest, 3056, { x: 4670, y: 285, icon: 23, jetpackAppearance: guestAppearance });
    const [hostReply, guestReply] = send.tick(3068);
    assert.equal(hostReply.readUInt32LE(372), guestAppearance);
    assert.equal(guestReply.readUInt32LE(372), hostAppearance);
    assert.equal(guestReply.readUInt32LE(48), 329);
    // A turn can arrive while the player is still at the same coordinates.
    const hostRight = hostAppearance ^ (1 << 20);
    const guestLeft = guestAppearance ^ (1 << 20);
    send(host, 3080, { x: 4425, y: 285, icon: 329, jetpackAppearance: hostRight, rotation: 17 });
    send(guest, 3081, { x: 4670, y: 285, icon: 23, jetpackAppearance: guestLeft, rotation: -13, avatarFlags: 3 });
    const [turnedHost, turnedGuest] = send.tick(3101);
    assert.equal(turnedHost.readFloatLE(36), 4670);
    assert.equal(turnedHost.readFloatLE(44), -13);
    assert.equal(turnedHost.readUInt32LE(60), 3);
    assert.equal(turnedHost.readUInt32LE(372), guestLeft);
    assert.equal(turnedGuest.readFloatLE(36), 4425);
    assert.equal(turnedGuest.readFloatLE(44), 17);
    assert.equal(turnedGuest.readUInt32LE(372), hostRight);
    send(host, 3120, { x: 4425, y: 285, icon: 329, jetpackAppearance: 329 | (1023 << 10) });
    send(guest, 3121, { x: 4670, y: 285, icon: 23 });
    const [legacy, invalid] = send.tick(3135);
    assert.equal(legacy.readUInt32LE(372), 0);
    assert.equal(invalid.readUInt32LE(372), 0);
    assert.equal(invalid.readUInt32LE(48), 329);
});

test('protocol 36 sends Jetpack-sized snapshots and keeps trigger-only objects out of terrain', () => {
    const rules = { ...equippedRoom, version: 36 };
    const send = startNetworkMatch(rules, 3);
    send(host, 3055, { x: 4425, y: 285, fireRequest: 1 });
    send(guest, 3056, { x: 4670, y: 285 });
    const snapshots = send.tick(3068);
    assert.equal(snapshots.length, 2);
    assert.ok(snapshots.every(packet => packet.length === 544));
    assert.equal(snapshots[0].readUInt32LE(380), 1);
    assert.equal(snapshots[0].readUInt32LE(384), 0);
    assert.equal(snapshots[0].readUInt32LE(400), 0);
    const terrain = [1, 2, 3].map(id => [...new Set(jetpackTerrainForMap(id).map(tile => tile.id))].sort((a, b) => a - b));
    assert.deepEqual(terrain, [[1, 83], [1, 70, 71], [1, 8, 467, 918, 1705]]);
});

test('protocol 36 synchronizes a charged transformation, both fireball views, and the Jetpack knockout score', () => {
    const send = startNetworkMatch({ ...equippedRoom, version: 36 }, 3);
    let at = 3070;
    let guestLife = 0;
    let jump = 0;
    function update(time, leftInput, rightInput) {
        send(host, time, { x: 4700, y: 850, ...leftInput });
        send(guest, time, { x: 4750, y: 850, life: guestLife, ...rightInput });
        send.tick(time);
        return send.tick(time + 20);
    }
    for (let charge = 1; charge <= 3; ++charge) {
        for (let heart = 1; heart <= 4; ++heart) {
            const [leftReply, rightReply] = update(at, { jump: ++jump });
            assert.equal(rightReply.readUInt32LE(64), (4 - heart) * 2);
            assert.equal(leftReply.readUInt32LE(88), charge - (heart === 4 ? 0 : 1));
            at += 520;
        }
        at += 180;
        const [, rightReply] = update(at);
        guestLife = rightReply.readUInt32LE(72);
        assert.equal(guestLife, charge);
        assert.equal(rightReply.readUInt32LE(392), charge);
        update(at += 60, {}, { x: 5295, y: 285 });
        at += 60;
    }
    const [other, owner] = update(at, {}, { transformRequest: 1 });
    assert.equal(owner.readUInt32LE(376), 1);
    assert.equal(owner.readUInt32LE(392), 0);
    assert.ok(owner.readUInt32LE(384) > 19_900);
    assert.equal(owner.readUInt32LE(384), other.readUInt32LE(388));
    const [first, second] = update(at += 60, {}, { fireRequest: 1, fireHeading: Math.PI });
    assert.ok(first.readUInt32LE(400) > 0);
    assert.deepEqual(first.subarray(400), second.subarray(400));
    const [winner, knockedOut] = update(at += 120, { jump: ++jump });
    assert.equal(knockedOut.readUInt32LE(64), 0);
    assert.equal(knockedOut.readUInt32LE(384), 0);
    assert.equal(knockedOut.readUInt32LE(392), 0);
    assert.equal(winner.readUInt32LE(88), 4);
    assert.equal(knockedOut.readUInt32LE(88), 4);
});

test('freeze anchors the victim for three seconds and discards actions while frozen', () => {
    const send = startNetworkMatch(equippedRoom, 0, { loadouts: [equippedSkill.freezeFireball, equippedSkill.laser] });
    send(guest, 3050, { x: 150, y: 400, avatarFlags: 3 });
    send(host, 3051, { x: 100, y: 400, castRequest: 1 });
    const frozen = send(guest, 3140, { x: 150, y: 400, avatarFlags: 3 });
    assert.equal(frozen.hp, 4);
    assert.ok(frozen.equipped.frozen > 2900);
    assert.deepEqual(frozen.equipped.freezePose, [150, 400, 0, 3]);
    const until = 3140 + frozen.equipped.frozen;
    const actions = { x: 210, y: 610, jump: 1, shieldRequest: 1, castRequest: 1 };
    const rejected = send(guest, 3150, actions);
    assert.equal(rejected.shield.self, 0);
    assert.equal(rejected.swing, 0);
    assert.equal(rejected.equipped.cooldown, 0);
    const observer = send(host, 3170, { x: 100, y: 400 });
    assert.equal(observer.peerX, 150);
    assert.equal(observer.peerY, 400);
    assert.equal(observer.peerInverted, true);
    assert.ok(observer.equipped.peerFrozen > 0);
    assert.ok(send(guest, until - 1, actions).equipped.frozen <= 1);
    const thawed = send(guest, until, actions);
    assert.equal(thawed.equipped.frozen, 0);
    assert.equal(thawed.equipped.cooldown, 0);
    const ready = send(guest, until + 1, { ...actions, castRequest: 2, shieldRequest: 2 });
    assert.equal(ready.equipped.cooldown, 5000);
    assert.equal(ready.shield.self, 450);
});

test('manual and random invincible shields block equipped skills and prevent freezing', () => {
    for (const invincible of [false, true]) {
        const send = startNetworkMatch(equippedRoom, 0, {
            loadouts: [equippedSkill.freezeFireball, 0], drawSkill: () => arenaSkill.invincibleShield,
        });
        if (invincible) {
            for (let now = 3050; now <= 23050; now += 1000) {
                send(host, now, { x: 100, y: 400 });
                send(guest, now, { x: 150, y: 400 });
            }
        }
        const at = invincible ? 23100 : 3050;
        send(guest, at, { x: 150, y: 400, shieldRequest: 1 });
        send(host, at + 1, { x: 100, y: 400, castRequest: 1 });
        const blocked = send(guest, at + 100, { x: 150, y: 400 });
        assert.equal(blocked.equipped.frozen, 0);
        assert.equal(blocked.hp, 4);
        assert.equal(blocked.hits.length, 1);
        assert.equal(blocked.hits[0].flags, 5);
        assert.equal(blocked.shield.self, invincible ? 350 : 0);
    }
});

test('teleporting past a projectile does not cross its damage path', () => {
    const send = startNetworkMatch(equippedRoom, 0, { loadouts: [equippedSkill.fireball, 0] });
    send(guest, 3050, { x: 160, y: 290 });
    send(host, 3051, { x: 100, y: 400, castRequest: 1 });
    const teleported = send(guest, 3190, { x: 160, y: 510 });
    assert.equal(teleported.hp, 4);
    assert.deepEqual(teleported.hits, []);
});

test('death clears freeze, preserves cooldown and the rematch reloads the equipped skill', () => {
    const send = startNetworkMatch(equippedRoom, 1, { loadouts: [equippedSkill.freezeFireball, equippedSkill.laser] });
    send(guest, 3050, { x: 500, y: 400, castRequest: 1 });
    send(host, 3051, { x: 450, y: 420, castRequest: 1 });
    const frozen = send(guest, 3150, { x: 500, y: 400 });
    assert.ok(frozen.equipped.frozen > 0);
    assert.ok(frozen.equipped.cooldown > 0);
    for (let life = 0; life < 10; ++life) {
        const now = 3200 + life * 750;
        const dead = send(guest, now, { x: 1200, y: 315, life, environmentDeath: 1 });
        assert.deepEqual(dead.score, [life + 1, 0]);
        assert.equal(dead.equipped.frozen, 0);
        if (life === 0) {
            assert.equal(dead.equipped.cooldown, 4850);
            assert.equal(send(guest, now + 1, { x: 1200, y: 315, life, castRequest: 2 }).equipped.ack, 2);
        }
        send(host, now + 651, { x: 400, y: 400 });
    }
    send(host, 10700, { rematch: 1 });
    assert.equal(send(guest, 10710, { rematch: 1 }).round, 2);
    send(host, 10720, { round: 2, x: 270, y: 315 });
    send(guest, 10730, { round: 2, x: 1200, y: 315 });
    send(host, 13730, { round: 2, x: 270, y: 315 });
    const ready = send(guest, 13731, { round: 2, x: 1200, y: 315 });
    assert.equal(ready.equipped.cooldown, 0);
    const cast = send(guest, 13732, { round: 2, x: 1200, y: 315, castRequest: 3 });
    assert.equal(cast.equipped.self.kind, equippedSkill.laser);
    assert.equal(cast.peerHp, 3);
});

test('the ready room exchanges both Cube appearances and confirmed skill previews by seat', () => {
    const send = fixture();
    const hostCube = { icon: 126, primary: 0x22ffbb, secondary: 0xff4411, glow: 0x01ffffff };
    const guestCube = { icon: 99, primary: 0xff9944, secondary: 0x0022ff, glow: 0 };
    const opened = send(host, 1, 0, { ...readyRoom, ...hostCube });
    const rules = { ...readyRoom, room: opened.room, lobbyEpoch: opened.lobby.epoch };
    assert.deepEqual(opened.lobbySkills, { self: 0, peer: 0 });
    assert.equal(opened.lobby.present, 1);
    assert.equal(send(guest, 1, 5, { ...rules, version: 23 }).phase, 7);
    const joined = send(guest, 2, 10, { ...rules, ...guestCube, lobbySkill: 2 });
    assert.deepEqual(joined.appearance, hostCube);
    assert.deepEqual(joined.lobbySkills, { self: 2, peer: 0 });
    const hostView = send(host, 2, 20, { ...rules, ...hostCube, lobbySkill: 1 });
    assert.deepEqual(hostView.appearance, guestCube);
    assert.deepEqual(hostView.lobbySkills, { self: 1, peer: 2 });
    const guestView = send(guest, 3, 30, { ...rules, ...guestCube, lobbySkill: 2 });
    assert.deepEqual(guestView.lobbySkills, { self: 2, peer: 1 });
});

test('the ready room locks confirmed choices and ignores invalid, unconfirmed and reordered requests', () => {
    const send = fixture();
    const { room } = send(host, 1, 0, readyRoom);
    const rules = { ...readyRoom, room, lobbyEpoch: 1 };
    send(guest, 1, 10, rules);
    assert.equal(send(host, 2, 20, { ...rules, lobbySkill: 1, lobbyReady: 1 }).lobby.ready, 0);
    assert.equal(send(host, 3, 30, { ...rules, lobbySkill: 1 }).lobbySkills.self, 1);
    assert.equal(send(host, 4, 40, { ...rules, lobbySkill: 1, lobbyReady: 1 }).lobby.ready, 1);
    const locked = send(host, 5, 50, { ...rules, lobbySkill: 3, lobbyReady: 1 });
    assert.equal(locked.lobbySkills.self, 1);
    assert.equal(locked.lobby.ready, 1);
    const invalid = send(host, 6, 60, { ...rules, lobbySkill: 4 });
    assert.equal(invalid.lobbySkills.self, 1);
    assert.equal(invalid.lobby.ready, 1);
    const cancelled = send(host, 7, 70, { ...rules, lobbySkill: 3 });
    assert.equal(cancelled.lobby.ready, 0);
    assert.equal(cancelled.lobbySkills.self, 1);
    assert.equal(send(host, 8, 80, { ...rules, lobbySkill: 3 }).lobbySkills.self, 3);
    assert.equal(send(host, 7, 90, { ...rules, lobbySkill: 1, lobbyReady: 1 }), undefined);
    assert.deepEqual(send(guest, 2, 100, rules).lobbySkills, { self: 0, peer: 3 });
});

test('changing the arena preserves previews while departures and expiry reset the guest seat', () => {
    const send = fixture();
    const { room } = send(host, 1, 0, readyRoom);
    const initial = { ...readyRoom, room, lobbyEpoch: 1 };
    send(guest, 1, 10, { ...initial, lobbySkill: 2, icon: 35 });
    send(host, 2, 20, { ...initial, lobbySkill: 1 });
    send(host, 3, 30, { ...initial, lobbySkill: 1, lobbyReady: 1 });
    const changed = send(host, 4, 40, { ...initial, selection: 2 });
    assert.deepEqual(changed.lobbySkills, { self: 1, peer: 2 });
    assert.deepEqual(changed.lobby, { epoch: 2, present: 3, ready: 0 });
    assert.equal(changed.map, 2);
    const oldMap = send(guest, 2, 50, { ...initial, lobbySkill: 3, lobbyReady: 1 });
    assert.equal(oldMap.lobby.ready, 0);
    assert.equal(oldMap.lobbySkills.self, 2);
    const selected = { ...initial, lobbyEpoch: 2, loadedMap: 2 };
    assert.equal(send(host, 5, 60, { ...selected, lobbySkill: 1, loadedMap: 0, lobbyReady: 1 }).lobby.ready, 0);
    assert.equal(send(host, 6, 70, { ...selected, lobbySkill: 1, lobbyReady: 1 }).lobby.ready, 1);
    send(guest, 3, 80, { ...selected, flags: 2 });
    const left = send(host, 7, 90, { ...selected, lobbySkill: 1 });
    assert.deepEqual(left.lobby, { epoch: 3, present: 1, ready: 0 });
    assert.deepEqual(left.lobbySkills, { self: 1, peer: 0 });
    assert.equal(left.appearance.icon, 1);
    const replacement = { ...guest, session: 12n };
    const replacementRules = { ...selected, lobbyEpoch: 3 };
    const joined = send(replacement, 1, 100, replacementRules);
    assert.deepEqual(joined.lobbySkills, { self: 0, peer: 1 });
    send(host, 8, 6000, { ...replacementRules, lobbySkill: 1, lobbyReady: 1 });
    const expired = send(host, 9, 6600, { ...replacementRules, lobbySkill: 1 });
    assert.deepEqual(expired.lobby, { epoch: 4, present: 1, ready: 0 });
    assert.deepEqual(expired.lobbySkills, { self: 1, peer: 0 });
    send(guest, 4, 6700, { ...replacementRules, lobbyEpoch: 4, lobbySkill: 2 });
    send(host, 10, 6710, { ...replacementRules, lobbyEpoch: 4, lobbySkill: 1, lobbyReady: 1 });
    const loading = send(guest, 5, 6720, { ...replacementRules, lobbyEpoch: 4, lobbySkill: 2, lobbyReady: 1 });
    assert.equal(loading.phase, 2);
    assert.deepEqual(loading.skills, { self: [0, 0], peer: [0, 0], refresh: 0 });
});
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

test('a Super Speed sweep deals half a heart once until the cubes separate', () => {
    const { combat, frame, right, events } = equippedFight(arenaSkill.superSpeed, arenaSkill.none);
    combat.dashDamage = true;
    frame(0, { left: { x: 300 } });
    frame(25, { left: { x: 325 } });
    frame(50, { left: { x: 340 } });
    frame(75, { left: { x: 345 } });
    assert.equal(right.hp, 3.5);
    assert.equal(events.length, 1);
    frame(100, { left: { x: 300 } });
    frame(125, { left: { x: 405 } });
    assert.equal(right.hp, 3, 'a pass through between samples also counts');
});

test('Super Speed contact can be blocked and ignores standing still and teleport sweeps', () => {
    const { combat, frame, right, events } = equippedFight(arenaSkill.superSpeed, arenaSkill.none);
    combat.dashDamage = true;
    frame(0, { left: { x: 330 }, right: { shield: 1 } });
    frame(25, { left: { x: 330 } });
    assert.equal(events.length, 0);
    frame(50, { left: { x: 340 } });
    assert.equal(events[0].blocked, true);
    frame(75, { left: { x: 200 } });
    frame(100, { left: { x: 420 } });
    assert.equal(events.length, 1);
    assert.equal(right.hp, 4);
    right.hp = 0.5;
    frame(125, { left: { x: 365 } });
    assert.equal(right.hp, 0);
    assert.equal(events.at(-1).lethal, true);
});

test('timed Super Speed uses both trajectories regardless of arrival order at each time', () => {
    for (const [leftEnd, rightEnd, expected] of [[340, 371, 4], [360, 386, 3.5]]) {
        for (const reverse of [false, true]) {
            const combat = createCombat(false, undefined, false, false, true, false, [], 1);
            const [left, right] = combat.fighters;
            const skills = [arenaSkill.superSpeed, arenaSkill.none];
            grantSkills(combat, 0, () => skills.shift());
            const isNewer = (a, b) => a > b;
            for (const [at, xs] of [[0, [300, 331]], [40, [leftEnd, rightEnd]]]) {
                for (const side of reverse ? [1, 0] : [0, 1]) {
                    const packet = Buffer.alloc(88);
                    packet.writeFloatLE(xs[side], 36);
                    packet.writeUInt32LE(1, 60);
                    acceptCombatInput(side === 0 ? left : right, packet, true, true, at, isNewer);
                    advanceCombat(combat, at);
                }
            }
            assert.equal(right.hp, expected);
        }
    }
});

test('protocol 31 sends the same half-heart health to both seats', () => {
    for (const version of [30, 31]) {
        const send = startNetworkMatch({ ...equippedRoom, version }, 2, { drawSkill: () => arenaSkill.superSpeed });
        const left = { x: 2000, y: 500 };
        const right = { x: 2050, y: 500 };
        for (const at of [3050, 8050, 13050, 18050, 23050]) {
            send(host, at, left);
            send(guest, at, right);
        }
        const attacker = send(host, 23075, { ...left, x: 2025 });
        const victim = send(guest, 23100, right);
        assert.equal(attacker.peerHp, version === 31 ? 7 : 4);
        assert.equal(victim.hp, attacker.peerHp);
        assert.equal(victim.peerHp, version === 31 ? 8 : 4);
    }
});

test('Super Speed suppresses sword swings and casts but still deals collision damage', () => {
    const draws = [arenaSkill.superSpeed, arenaSkill.invisible];
    const send = startNetworkMatch({ ...equippedRoom, version: 32 }, 2, {
        loadouts: [equippedSkill.fireball, 0],
        drawSkill: () => draws.shift() ?? arenaSkill.heal,
    });
    const left = { x: 2000, y: 500 };
    const right = { x: 2050, y: 500 };
    for (const at of [3050, 8050, 13050, 18050, 23050]) {
        send(host, at, left);
        send(guest, at, right);
    }
    const disarmed = send(host, 23055, { ...left, jump: 1, castRequest: 1 });
    assert.equal(disarmed.swing, 0);
    assert.equal(disarmed.equipped.self.id, 0);
    assert.equal(disarmed.equipped.cooldown, 0);
    assert.equal(disarmed.equipped.ack, 1);
    assert.deepEqual(disarmed.skills.peer, [arenaSkill.invisible, 9995]);
    assert.equal(send(host, 23075, { ...left, x: 2025 }).peerHp, 7);
    for (const at of [28050, 33049]) {
        send(host, at, left);
        send(guest, at, right);
    }
    assert.deepEqual(send(host, 33050, left).skills.peer, [arenaSkill.none, 0]);
    send(guest, 38049, { ...right, x: 2300 });
    const recovered = send(host, 38050, { ...left, jump: 2, castRequest: 2 });
    assert.equal(recovered.swing, 450);
    assert.equal(recovered.equipped.self.kind, equippedSkill.fireball);
});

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

test('the rebalanced long sword reaches 94.5 units before the target hurtbox', () => {
    for (const [x, hp] of [[411, 3], [412, 4]]) {
        const { combat, frame, right } = equippedFight(arenaSkill.longSword, arenaSkill.none);
        combat.rebalancedSkills = true;
        frame(1, { left: { jump: 1 }, right: { x } });
        assert.equal(right.hp, hp);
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
