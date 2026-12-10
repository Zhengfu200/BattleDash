import { randomBytes, randomInt } from 'node:crypto';
import { bombTerrainForMap, jetpackTerrainForMap } from './bomb-terrain.mjs';
import { acceptCombatInput, activeSkill, advanceCombat, arenaSkill, combatAvatar, createCombat, grantSkills,
    reportEnvironmentDeath, shieldCooldownRemaining, shieldRemaining, skillRefreshMs, swingRemaining,
    acceptJetpackInput, castCooldownRemaining, equippedSkill, freezeRemaining, jetpackActive, visibleCast,
    visibleJetpackShots } from './arena-combat.mjs';

const magic = 0x32304442; // BD02, little endian.
const roomQueryMagic = 0x51524442; // BDRQ
const roomStatusMagic = 0x53524442; // BDRS
const roomQuerySize = 16;
const roomStatusSize = 32;
const listing = { empty: 0, open: 1, full: 2, inMatch: 3 };
const packetSize = 64;
const combatPacketSize = 88;
const scorePacketSize = 96;
const roundPacketSize = 112;
const hitOffset = 112;
const hitSize = 20;
const hitsPerReply = 4;
const hitHistoryLimit = 32;
const hitPacketSize = hitOffset + hitSize * hitsPerReply;
const glowOffset = hitPacketSize;
const appearancePacketSize = glowOffset + 8;
const deathHitSize = hitSize + 4;
const deathGlowOffset = hitOffset + deathHitSize * hitsPerReply;
const deathEffectOffset = deathGlowOffset + 4;
const deathPacketSize = deathEffectOffset + 4;
const lobbyPacketSize = deathPacketSize + 8;
const networkPacketSize = lobbyPacketSize + 16;
const shieldPacketSize = networkPacketSize + 16;
const shieldOffset = networkPacketSize;
const mapPacketSize = shieldPacketSize + 8;
const equippedSkillPacketSize = mapPacketSize + 80;
// Protocol 26 appends the requested skin (and a reserved word), or the two confirmed skins in seat order.
const swordSkinPacketSize = equippedSkillPacketSize + 8;
const snapshotPacketSize = swordSkinPacketSize + 24;
const jetpackOffset = snapshotPacketSize;
const jetpackShotOffset = jetpackOffset + 24;
const jetpackAppearanceOffset = jetpackOffset + 16;
const peerJetpackAppearanceOffset = snapshotPacketSize - 4;
const jetpackShotSize = 24;
const jetpackShotsPerReply = 6;
const rapidFireShotsPerReply = 24;
const jetpackPacketSize = jetpackShotOffset + jetpackShotSize * jetpackShotsPerReply;
const rapidFirePacketSize = jetpackShotOffset + jetpackShotSize * rapidFireShotsPerReply;
const swordSkinOffset = equippedSkillPacketSize;
const lastSwordSkin = 5;
const castOffset = mapPacketSize + 32;
const castSize = 24;
const mapOffset = shieldPacketSize;
const mapSelectionOffset = mapOffset + 4;
// Version 21 uses three previously reserved reply words. Request offsets are unchanged.
const selfSkillOffset = deathEffectOffset;
const peerSkillOffset = lobbyPacketSize + 12;
const skillRefreshOffset = mapSelectionOffset;
const bundledArenaVersion = 14;
const nativeCollisionArenaVersion = 15;
const doubleJumpArenaVersion = 17;
const retiredMapArenaVersion = 19;
const arena67Version = 20;
const randomSkillArenaVersion = 21;
const expandedSkillArenaVersion = 22;
const nativeMiniArenaVersion = 23;
const readyRoomArenaVersion = 24;
const equippedSkillArenaVersion = 25;
const swordSkinArenaVersion = 26;
const persistentLaserArenaVersion = 27;
const arena91Version = 28;
const grandArenaDefaultVersion = 29;
const rebalancedSkillsVersion = 30;
const dashDamageArenaVersion = 31;
const mobilitySkillsVersion = 32;
const bombArenaVersion = 33;
const timedCombatArenaVersion = 34;
const snapshotArenaVersion = 35;
const jetpackArenaVersion = 36;
const rapidFireArenaVersion = 37;
const floorSpikeArenaVersion = 11;
const mapsArenaVersion = 12;
const killScoreArenaVersion = 13;
const networkRttOffset = lobbyPacketSize;
const peerSilenceOffset = networkRttOffset + 4;
const closeReasonOffset = peerSilenceOffset + 4;
const maxRttMs = 5000;
const lobbyEpochOffset = 104;
const lobbyAckEpochOffset = 108;
const lobbyPresenceOffset = deathPacketSize;
const environmentDeathOffset = deathPacketSize;
const lobbyReadyOffset = deathPacketSize + 4;
const lobbySkillOffset = hitOffset;
const lastLobbySkill = 3; // LobbySkill::Heal in MatchClient.hpp.
const glowMask = 0x01ffffff;
const lastStockDeathEffect = 20;
const avatarOffset = 36;
const countdownMs = 3000;
const staleAfterMs = 6500;
const hostRole = 1;
const guestRole = 2;
const ready = 1;
const leave = 2;
const connectionLost = 3;
const closeReason = { none: 0, opponentLeft: 1, opponentTimedOut: 2, localExpired: 3 };
const winScore = 10;
const phase = { waiting: 1, loading: 2, countdown: 3, playing: 4, noRoom: 5, full: 6, wrongArena: 7, closed: 8, finished: 10 };
const invisible = Buffer.alloc(packetSize - avatarOffset);
invisible.writeUInt32LE(1, 12);
// IDs match ArenaMapId in MatchClient.hpp. These are world coordinates from the packaged maps.
export const bundledArenaSpawns = [undefined, [[270, 315], [1200, 315]], [[1695, 465], [2685, 495]],
    [[4425, 285], [5295, 285]]];

function newCombat(version, mapId = 0) {
    const hasDefaultSpike = mapId === 0 &&
        [floorSpikeArenaVersion, mapsArenaVersion, killScoreArenaVersion, bundledArenaVersion,
            nativeCollisionArenaVersion, doubleJumpArenaVersion, retiredMapArenaVersion, arena67Version,
            randomSkillArenaVersion, expandedSkillArenaVersion, nativeMiniArenaVersion, readyRoomArenaVersion,
            equippedSkillArenaVersion, swordSkinArenaVersion, persistentLaserArenaVersion, arena91Version].includes(version);
    return createCombat(hasDefaultSpike, bundledArenaSpawns[mapId], version >= persistentLaserArenaVersion,
        version >= rebalancedSkillsVersion, version >= dashDamageArenaVersion, version >= mobilitySkillsVersion,
        version >= bombArenaVersion ? bombTerrainForMap(mapId) : [],
        version >= snapshotArenaVersion ? 2 : Number(version >= timedCombatArenaVersion), version >= jetpackArenaVersion,
        version >= jetpackArenaVersion ? jetpackTerrainForMap(mapId) : [], version >= rapidFireArenaVersion);
}

function writeJetpack(response, combat, fighter, opponent, now, shotSlots) {
    response.writeUInt32LE(fighter.jetpack.transformAck, jetpackOffset);
    response.writeUInt32LE(fighter.jetpack.fireAck, jetpackOffset + 4);
    for (const [index, owner] of [fighter, opponent].entries()) {
        if (owner.hp && jetpackActive(owner, now)) {
            response.writeUInt32LE(Math.ceil(owner.jetpack.until - now), jetpackOffset + 8 + index * 4);
        }
    }
    response.writeUInt32LE(fighter.jetpack.swordDeaths, jetpackOffset + 16);
    response.writeUInt32LE(Math.max(0, Math.ceil(fighter.jetpack.shotReadyAt - now)), jetpackOffset + 20);
    for (const [index, shot] of visibleJetpackShots(combat, now).slice(0, shotSlots).entries()) {
        const offset = jetpackShotOffset + index * jetpackShotSize;
        response.writeUInt32LE(shot.id, offset);
        response.writeUInt32LE(shot.burst ? 1 : 0, offset + 4);
        response.writeFloatLE(shot.x, offset + 8);
        response.writeFloatLE(shot.y, offset + 12);
        response.writeFloatLE(shot.heading, offset + 16);
        response.writeUInt32LE(shot.remaining, offset + 20);
    }
}

function inLobby(room) {
    return room.lobby && !room.lobby.started;
}

function validAvatar(packet, version) {
    const icon = packet.readUInt32LE(48);
    const flags = packet.readUInt32LE(60);
    return Math.abs(packet.readFloatLE(36)) <= 10000 && Math.abs(packet.readFloatLE(40)) <= 10000 &&
        Math.abs(packet.readFloatLE(44)) <= 1e7 && icon >= 1 && icon <= 1000 &&
        (flags <= 1 || (version >= arena67Version && flags === 3));
}

function jetpackAppearanceWord(word) {
    const cube = word & 1023;
    const vehicle = (word >>> 10) & 1023;
    return word >>> 21 === 0 && cube >= 1 && cube <= 1000 && vehicle >= 1 && vehicle <= 1000 ? word : 0;
}

function skillWord(fighter, now, version) {
    const { kind, remainingMs } = activeSkill(fighter, now);
    return (remainingMs << (version >= expandedSkillArenaVersion ? 4 : 3)) | kind;
}

function startHitHistory() {
    return { nextId: 1, events: [] };
}

function recordHit(history, hit) {
    history.events.push({ id: history.nextId++, ...hit });
    if (history.events.length > hitHistoryLimit) history.events.shift();
}

function startNextRound(room) {
    room.round = { number: (room.round.number + 1) >>> 0 || 1, winner: 0, rematchMask: 0 };
    room.startAt = null;
    room.combat = newCombat(room.version, room.mapId);
    equipFighters(room);
    room.scores = [0, 0];
    if (room.hits) room.hits = startHitHistory();
    for (const player of room.players) {
        player.loaded = false;
        player.avatar = invisible;
        player.glow = 0;
        player.deathEffect = 0;
        player.hitAck = 0;
    }
}

function equipFighters(room) {
    if (room.version < equippedSkillArenaVersion) return;
    for (const fighter of room.combat.fighters) fighter.equipped = room.players[fighter.side].lobbySkill;
}

function writeEquippedSkills(response, fighter, opponent, now) {
    response.writeUInt32LE(fighter.lastCastRequest, mapPacketSize);
    response.writeUInt32LE(castCooldownRemaining(fighter, now), mapPacketSize + 4);
    const frozen = freezeRemaining(fighter, now);
    response.writeUInt32LE(frozen, mapPacketSize + 8);
    response.writeUInt32LE(freezeRemaining(opponent, now), mapPacketSize + 12);
    if (frozen) {
        const { x, y, rotation, flags } = fighter.freeze.pose;
        response.writeFloatLE(x, mapPacketSize + 16);
        response.writeFloatLE(y, mapPacketSize + 20);
        response.writeFloatLE(rotation, mapPacketSize + 24);
        response.writeUInt32LE(flags, mapPacketSize + 28);
    }
    for (const [index, owner] of [fighter, opponent].entries()) {
        const cast = visibleCast(owner, now);
        if (!cast) continue;
        const offset = castOffset + index * castSize;
        response.writeUInt32LE(cast.id, offset);
        response.writeUInt32LE(cast.kind, offset + 4);
        response.writeFloatLE(cast.x, offset + 8);
        response.writeFloatLE(cast.y, offset + 12);
        response.writeFloatLE(cast.heading, offset + 16);
        response.writeUInt32LE(Math.floor(now - cast.at), offset + 20);
    }
}

// A relay hosts one arena match. Match admission and the start time are owned here.
export function createArenaRoom(socket, isNewer,
    { localHostOnly = false, drawSkill = lastSkill => randomInt(1, lastSkill + 1) } = {}) {
    let room;
    let snapshotSequence = 0;
    const retired = new Map();

    function retire(member, now, reason = closeReason.none) {
        retired.set(member.session, { id: room.id, until: now + staleAfterMs, reason });
    }

    function endRoom(now, departedSide, timedOut) {
        for (const [side, member] of room.players.entries()) {
            if (!member) continue;
            const reason = side === departedSide ? (timedOut ? closeReason.localExpired : closeReason.none)
                : timedOut ? closeReason.opponentTimedOut : closeReason.opponentLeft;
            retire(member, now, reason);
        }
        room = undefined;
    }

    function removeGuest(now) {
        retire(room.players[1], now);
        room.players[1] = null;
        room.players[0].lobbyReady = false;
        // A ready packet for the previous opponent cannot apply to the new roster.
        room.lobby.epoch = (room.lobby.epoch + 1) >>> 0 || 1;
    }

    function isPresent(member, now) {
        return member && now - member.lastSeen < staleAfterMs;
    }

    function expire(now) {
        if (room) {
            const [host, guest] = room.players;
            if (!isPresent(host, now)) endRoom(now, 0, true);
            else if (guest && !isPresent(guest, now)) {
                if (inLobby(room)) removeGuest(now);
                else endRoom(now, 1, true);
            }
        }
        for (const [session, old] of retired) {
            if (old.until <= now) retired.delete(session);
        }
        while (retired.size > 64) retired.delete(retired.keys().next().value);
    }

    function handle(packet, sender, now) {
        if (packet.length === roomQuerySize && packet.readUInt32LE(0) === roomQueryMagic) {
            const response = Buffer.alloc(roomStatusSize);
            packet.copy(response, 4, 4);
            response.writeUInt32LE(roomStatusMagic, 0);
            if (room && isPresent(room.players[0], now) &&
                (inLobby(room) || !room.players[1] || isPresent(room.players[1], now))) {
                response.writeBigUInt64LE(room.id, 16);
                response.writeUInt32LE(room.version, 24);
                const status = !isPresent(room.players[1], now) ? listing.open
                    : inLobby(room) || (!room.lobby && room.startAt === null && (room.round?.number ?? 1) === 1)
                        ? listing.full : listing.inMatch;
                response.writeUInt32LE(status, 28);
            }
            socket.send(response, sender.port, sender.address, () => {});
            return true;
        }
        const withRapidFire = packet.length === rapidFirePacketSize;
        const withJetpack = withRapidFire || packet.length === jetpackPacketSize;
        const withSnapshots = withJetpack || packet.length === snapshotPacketSize;
        const withSwordSkins = packet.length === swordSkinPacketSize || withSnapshots;
        const withEquippedSkills = withSwordSkins || packet.length === equippedSkillPacketSize;
        const withMap = withEquippedSkills || packet.length === mapPacketSize;
        const withShield = withMap || packet.length === shieldPacketSize;
        const withNetwork = withShield || packet.length === networkPacketSize;
        const withLobby = withNetwork || packet.length === lobbyPacketSize;
        const withDeathEffects = withLobby || packet.length === deathPacketSize;
        const withAppearance = withDeathEffects || packet.length === appearancePacketSize;
        const packetGlowOffset = withDeathEffects ? deathGlowOffset : glowOffset;
        const withHits = withAppearance || packet.length === hitPacketSize;
        const withRounds = withHits || packet.length === roundPacketSize;
        const withScore = withRounds || packet.length === scorePacketSize;
        const withCombat = withScore || packet.length === combatPacketSize;
        if ((!withCombat && packet.length !== packetSize) || packet.readUInt32LE(0) !== magic) return false;
        const sequence = packet.readUInt32LE(4);
        const session = packet.readBigUInt64LE(8);
        const knownRoom = packet.readBigUInt64LE(16);
        const version = packet.readUInt32LE(24);
        if (withEquippedSkills !== (version >= equippedSkillArenaVersion)) return true;
        if (withSwordSkins !== (version >= swordSkinArenaVersion)) return true;
        if (withJetpack !== (version >= jetpackArenaVersion)) return true;
        if (withRapidFire !== (version >= rapidFireArenaVersion)) return true;
        const withSkills = withMap && version >= randomSkillArenaVersion;
        const withLobbySkills = withMap && version >= readyRoomArenaVersion;
        const role = packet.readUInt32LE(28);
        const flags = packet.readUInt32LE(32);
        const wantsReady = withLobby ? packet.readUInt32LE(lobbyReadyOffset) : 0;
        if (localHostOnly && role === hostRole && sender.address !== '127.0.0.1') return true;
        if (!session || !version || (role !== hostRole && role !== guestRole) ||
            flags > (withNetwork ? connectionLost : leave) ||
            wantsReady > 1 || !validAvatar(packet, version)) return true;

        expire(now);
        const side = role === hostRole ? 0 : 1;
        const endpoint = `${sender.address}:${sender.port}`;
        function reply(status, id, match = null, delay = 0, peer = invisible, peerGlow = 0, snapshot = null) {
            const snapshotNow = snapshot?.at ?? now;
            const response = Buffer.alloc(packet.length);
            response.writeUInt32LE(magic, 0);
            response.writeUInt32LE(snapshot?.sequence ?? sequence, 4);
            response.writeBigUInt64LE(session, 8);
            response.writeBigUInt64LE(id, 16);
            response.writeUInt32LE(status, 24);
            response.writeUInt32LE(side, 28);
            response.writeUInt32LE(delay, 32);
            peer.copy(response, avatarOffset);
            if (match?.combat) {
                const { fighters } = match.combat;
                const self = fighters[side];
                const opponent = fighters[1 - side];
                const healthScale = version >= dashDamageArenaVersion ? 2 : 1;
                response.writeUInt32LE(self.hp * healthScale, 64);
                response.writeUInt32LE(opponent.hp * healthScale, 68);
                response.writeUInt32LE(self.life, 72);
                if (status !== phase.finished) {
                    response.writeUInt32LE(swingRemaining(self, snapshotNow), 76);
                    response.writeUInt32LE(swingRemaining(opponent, snapshotNow), 80);
                }
                response.writeUInt32LE(opponent.life, 84);
                if (withShield) {
                    if (status === phase.playing) {
                        response.writeUInt32LE(shieldRemaining(self, snapshotNow), shieldOffset);
                        response.writeUInt32LE(shieldRemaining(opponent, snapshotNow), shieldOffset + 4);
                        response.writeUInt32LE(shieldCooldownRemaining(self, snapshotNow), shieldOffset + 8);
                    }
                    response.writeUInt32LE(self.lastShieldRequest, shieldOffset + 12);
                }
                if (withSkills && status === phase.playing) {
                    const roundElapsed = snapshotNow - match.startAt;
                    response.writeUInt32LE(skillWord(self, snapshotNow, version), selfSkillOffset);
                    response.writeUInt32LE(skillWord(opponent, snapshotNow, version), peerSkillOffset);
                    response.writeUInt32LE(Math.ceil(skillRefreshMs - roundElapsed % skillRefreshMs), skillRefreshOffset);
                    if (withEquippedSkills) writeEquippedSkills(response, self, opponent, snapshotNow);
                    if (withJetpack) writeJetpack(response, match.combat, self, opponent, snapshotNow,
                        withRapidFire ? rapidFireShotsPerReply : jetpackShotsPerReply);
                }
            }
            if (match?.scores) {
                response.writeUInt32LE(match.scores[0], 88);
                response.writeUInt32LE(match.scores[1], 92);
            }
            if (match?.round) {
                response.writeUInt32LE(match.round.number, 96);
                response.writeUInt32LE(match.round.winner, 100);
                response.writeUInt32LE(match.round.rematchMask, 104);
            }
            if (match?.hits) {
                const ack = match.players[side].hitAck;
                const pending = match.hits.events.filter(hit => hit.id > ack).slice(0, hitsPerReply);
                for (const [i, hit] of pending.entries()) {
                    const offset = hitOffset + i * (withDeathEffects ? deathHitSize : hitSize);
                    response.writeUInt32LE(hit.id, offset);
                    response.writeFloatLE(hit.x, offset + 4);
                    response.writeFloatLE(hit.y, offset + 8);
                    response.writeUInt32LE(hit.victim | (hit.lethal ? 2 : 0) | (hit.blocked ? 4 : 0), offset + 12);
                    response.writeUInt32LE(hit.life, offset + 16);
                    if (withDeathEffects) response.writeUInt32LE(hit.deathEffect, offset + 20);
                }
            }
            if (withAppearance) response.writeUInt32LE(peerGlow, packetGlowOffset);
            if (match?.lobby) {
                const [host, guest] = match.players;
                response.writeUInt32LE(match.lobby.epoch, lobbyAckEpochOffset);
                response.writeUInt32LE(guest ? 3 : 1, lobbyPresenceOffset);
                response.writeUInt32LE((host.lobbyReady ? 1 : 0) | (guest?.lobbyReady ? 2 : 0), lobbyReadyOffset);
                if (withSwordSkins) {
                    response.writeUInt32LE(host.swordSkin, swordSkinOffset);
                    response.writeUInt32LE(guest?.swordSkin ?? 0, swordSkinOffset + 4);
                }
                if (withLobbySkills && status === phase.waiting) {
                    response.writeUInt32LE(match.players[side].lobbySkill, selfSkillOffset);
                    response.writeUInt32LE(match.players[1 - side]?.lobbySkill ?? 0, peerSkillOffset);
                }
            }
            if (match && withMap) response.writeUInt32LE(match.mapId, mapOffset);
            if (withSnapshots) {
                response.writeUInt32LE(snapshot ? match.players[side].sequence : sequence, 352);
                response.writeUInt32LE(snapshot?.tick ?? 0, 356);
                response.writeUInt32LE(snapshot?.sequence ?? 0, 360);
                response.writeUInt32LE(snapshot?.time ?? 0, 364);
                response.writeUInt32LE(snapshot ? match?.combat?.fighters[1 - side]?.poseGeneration ?? 0 : 0, 368);
                if (withRapidFire && snapshot) {
                    const opponent = match.players[1 - side];
                    response.writeUInt32LE(opponent?.loaded ? opponent.jetpackAppearance ?? 0 : 0,
                        peerJetpackAppearanceOffset);
                }
            }
            if (withNetwork) {
                const opponent = match?.players[1 - side];
                response.writeUInt32LE(opponent?.rttMs ?? 0, networkRttOffset);
                response.writeUInt32LE(opponent ? Math.max(0, Math.ceil(snapshotNow - opponent.lastSeen)) : staleAfterMs, peerSilenceOffset);
                if (status === phase.closed) {
                    response.writeUInt32LE(retired.get(session)?.reason ?? closeReason.none, closeReasonOffset);
                }
            }
            socket.send(response, sender.port, sender.address, () => {});
        }

        const previous = room?.players[side];
        const currentMember = previous?.session === session && previous.endpoint === endpoint;
        if (flags === leave || flags === connectionLost) {
            if (currentMember && (!knownRoom || knownRoom === room.id) && isNewer(sequence, previous.sequence)) {
                if (side === 1 && inLobby(room)) removeGuest(now);
                else endRoom(now, side, flags === connectionLost);
            }
            return true;
        }
        if (retired.has(session) || (knownRoom && knownRoom !== room?.id)) {
            reply(phase.closed, knownRoom || retired.get(session).id);
            return true;
        }
        if (!room) {
            if (role === guestRole) {
                reply(phase.noRoom, 0n);
                return true;
            }
            const mapId = version >= grandArenaDefaultVersion ? 1 : 0;
            room = {
                id: randomBytes(8).readBigUInt64LE() | 1n,
                version, wireSize: packet.length, players: [null, null], startAt: null,
                combat: withCombat ? newCombat(version, mapId) : null,
                scores: withScore ? [0, 0] : null,
                round: withRounds ? { number: 1, winner: 0, rematchMask: 0 } : null,
                hits: withHits ? startHitHistory() : null,
                lobby: withLobby ? { epoch: 1, started: false } : null,
                mapId,
            };
        }
        if (room.version !== version || room.wireSize !== packet.length) {
            reply(phase.wrongArena, knownRoom);
            return true;
        }
        if (previous && !currentMember) {
            reply(phase.full, knownRoom);
            return true;
        }
        if (currentMember && !isNewer(sequence, previous.sequence)) return true;

        const member = previous ?? {
            session, endpoint, address: sender.address, loaded: false, lobbyReady: false, avatar: invisible, hitAck: 0,
            glow: 0, deathEffect: 0, lobbySkill: 0, swordSkin: 0,
        };
        member.sequence = sequence;
        member.snapshotReply = reply;
        member.lastSeen = now;
        if (withNetwork) {
            const rttMs = packet.readUInt32LE(networkRttOffset);
            if (rttMs > 0 && rttMs <= maxRttMs) member.rttMs = rttMs;
        }
        room.players[side] = member;
        const peer = room.players[1 - side];
        if (inLobby(room)) {
            if (withLobbySkills) {
                member.avatar = packet.subarray(avatarOffset, avatarOffset + invisible.length);
                const glow = packet.readUInt32LE(packetGlowOffset);
                member.glow = glow <= glowMask ? glow : 0;
            }
            if (knownRoom === room.id && packet.readUInt32LE(lobbyEpochOffset) === room.lobby.epoch) {
                const selection = withMap ? packet.readUInt32LE(mapSelectionOffset) : room.mapId;
                const mapCount = room.version >= arena91Version ? bundledArenaSpawns.length :
                    room.version >= arena67Version ? bundledArenaSpawns.length - 1 : 2;
                const firstMap = room.version >= grandArenaDefaultVersion ? 1 : 0;
                if (side === 0 && selection >= firstMap && selection < mapCount && selection !== room.mapId) {
                    room.mapId = selection;
                    room.lobby.epoch = (room.lobby.epoch + 1) >>> 0 || 1;
                    for (const player of room.players) if (player) player.lobbyReady = false;
                    room.combat = newCombat(room.version, selection);
                } else {
                    const mapMatches = !withMap || packet.readUInt32LE(mapOffset) === room.mapId;
                    const skill = withLobbySkills ? packet.readUInt32LE(lobbySkillOffset) : 0;
                    const skin = withSwordSkins ? packet.readUInt32LE(swordSkinOffset) : 0;
                    const maxSkill = room.version >= bombArenaVersion ? equippedSkill.bomb :
                        withEquippedSkills ? equippedSkill.freezeFireball : lastLobbySkill;
                    if (skill <= maxSkill && skin <= lastSwordSkin) {
                        if (!member.lobbyReady && !wantsReady) {
                            member.lobbySkill = skill;
                            if (mapMatches) member.swordSkin = skin;
                        }
                        if (!wantsReady || (skill === member.lobbySkill && skin === member.swordSkin)) {
                            member.lobbyReady = wantsReady === 1 && mapMatches;
                        }
                    }
                }
            }
            room.lobby.started = member.lobbyReady && !!peer?.lobbyReady;
            // Arena loading is acknowledged separately, after both players have entered the level.
            if (room.lobby.started) {
                equipFighters(room);
                reply(phase.loading, room.id, room);
            }
            else reply(phase.waiting, room.id, room, 0, peer?.avatar, peer?.glow);
            return true;
        }
        const requestRound = withRounds ? packet.readUInt32LE(96) : null;
        const roundMatches = !room.round || requestRound === room.round.number;
        if (room.hits && roundMatches && knownRoom === room.id) {
            const ack = packet.readUInt32LE(108);
            if (ack > member.hitAck && ack < room.hits.nextId) member.hitAck = ack;
        }
        if (roundMatches && room.round?.winner && knownRoom === room.id && packet.readUInt32LE(100) === 1) {
            room.round.rematchMask |= 1 << side;
            if (room.round.rematchMask === 3) startNextRound(room);
        } else if (roundMatches && !room.round?.winner) {
            member.loaded = knownRoom === room.id && flags === ready;
            member.avatar = member.loaded ? packet.subarray(avatarOffset, avatarOffset + invisible.length) : invisible;
            if (withRapidFire) {
                member.jetpackAppearance = member.loaded ? jetpackAppearanceWord(packet.readUInt32LE(jetpackAppearanceOffset)) : 0;
            }
            const glow = withAppearance && member.loaded ? packet.readUInt32LE(packetGlowOffset) : 0;
            member.glow = glow <= glowMask ? glow : 0;
            const deathEffect = withDeathEffects && member.loaded ? packet.readUInt32LE(deathEffectOffset) : 0;
            member.deathEffect = deathEffect <= lastStockDeathEffect ? deathEffect : 0;
        }
        if (member.loaded && peer?.loaded && room.startAt === null) {
            room.startAt = now + countdownMs;
            if (room.version >= snapshotArenaVersion) {
                room.nextTickAt = room.startAt;
                room.tickNumber = 0;
            }
        }

        const remaining = room.startAt === null ? 0 : Math.max(0, Math.ceil(room.startAt - now));
        let status = peer ? phase.loading : phase.waiting;
        if (room.startAt !== null) status = remaining ? phase.countdown : phase.playing;
        let peerAvatar = peer?.loaded ? peer.avatar : invisible;
        if (room.combat) {
            const { fighters } = room.combat;
            if (withSkills && status === phase.playing && !room.round?.winner) {
                const interval = Math.floor((now - room.startAt) / skillRefreshMs);
                const drawAt = room.startAt + interval * skillRefreshMs;
                if (interval > 0 && drawAt !== room.combat.skillDrawAt) {
                    const lastSkill = room.version >= mobilitySkillsVersion ? arenaSkill.invisible :
                        room.version >= expandedSkillArenaVersion ? arenaSkill.heal : arenaSkill.invincibleShield;
                    grantSkills(room.combat, drawAt, () => drawSkill(lastSkill));
                }
            }
            if (!room.round?.winner && (!room.round || requestRound === room.round.number)) {
                const shieldRequest = withShield ? packet.readUInt32LE(shieldOffset) : 0;
                const castRequest = withEquippedSkills ? packet.readUInt32LE(mapPacketSize) : 0;
                acceptCombatInput(fighters[side], packet, member.loaded, status === phase.playing, now, isNewer,
                    shieldRequest, castRequest, withSnapshots ? packet.readUInt32LE(352) : undefined);
                if (status === phase.playing) {
                    if (withJetpack && member.loaded && packet.readUInt32LE(environmentDeathOffset) === 0 &&
                        packet.readUInt32LE(60) !== 0) {
                        acceptJetpackInput(fighters[side], now, packet.readUInt32LE(68),
                            packet.readUInt32LE(jetpackOffset), packet.readUInt32LE(jetpackOffset + 4),
                            packet.readFloatLE(jetpackOffset + 8), isNewer,
                            withRapidFire && packet.readUInt32LE(jetpackOffset + 12) === 1);
                    }
                    const onHit = hit => {
                        if (hit.lethal && room.scores) ++room.scores[1 - hit.victim];
                        if (room.hits) {
                            const deathEffect = hit.lethal ? room.players[hit.victim].deathEffect : 0;
                            recordHit(room.hits, { ...hit, deathEffect });
                        }
                    };
                    if (room.version < snapshotArenaVersion) advanceCombat(room.combat, now, onHit);
                    if (member.loaded && withMap && room.version >= bundledArenaVersion && room.mapId !== 0 &&
                        packet.readUInt32LE(environmentDeathOffset) === 1) {
                        reportEnvironmentDeath(fighters[side], packet, now, onHit);
                    }
                    if (room.round) {
                        const [left, right] = room.scores;
                        if (left >= winScore && left > right) room.round.winner = hostRole;
                        if (right >= winScore && right > left) room.round.winner = guestRole;
                    }
                }
            }
            if (peer?.loaded) peerAvatar = combatAvatar(fighters[1 - side], peerAvatar, now);
        }
        if (room.round?.winner) status = phase.finished;
        if (!(withSnapshots && status === phase.playing)) {
            reply(status, room.id, room, remaining, peerAvatar, peer?.loaded ? peer.glow : 0);
        }
        return true;
    }

    function tick(now) {
        if (!room || room.version < snapshotArenaVersion || room.startAt === null || now < room.startAt) return;
        const step = 1000 / 60;
        room.tickNumber ??= 0;
        room.nextTickAt ??= room.startAt;
        let steps = 0;
        while (now >= room.nextTickAt && steps < 4) {
            const at = room.nextTickAt;
            if (!room.round?.winner) {
                const interval = Math.floor((at - room.startAt) / skillRefreshMs);
                const drawAt = room.startAt + interval * skillRefreshMs;
                if (interval > 0 && drawAt !== room.combat.skillDrawAt) {
                    const lastSkill = room.version >= mobilitySkillsVersion ? arenaSkill.invisible :
                        room.version >= expandedSkillArenaVersion ? arenaSkill.heal : arenaSkill.invincibleShield;
                    grantSkills(room.combat, drawAt, () => drawSkill(lastSkill));
                }
                const onHit = hit => {
                    if (hit.lethal && room.scores) ++room.scores[1 - hit.victim];
                    if (room.hits) {
                        const deathEffect = hit.lethal ? room.players[hit.victim].deathEffect : 0;
                        recordHit(room.hits, { ...hit, deathEffect });
                    }
                };
                advanceCombat(room.combat, at, onHit);
                if (room.round && room.scores) {
                    const [left, right] = room.scores;
                    if (left >= winScore && left > right) room.round.winner = hostRole;
                    if (right >= winScore && right > left) room.round.winner = guestRole;
                }
            }
            room.nextTickAt += step;
            ++room.tickNumber;
            ++snapshotSequence;
            ++steps;
        }
        if (now >= room.nextTickAt) {
            room.nextTickAt = now + step;
            ++room.tickNumber;
            ++snapshotSequence;
        }
        for (const [side, member] of room.players.entries()) {
            if (!isPresent(member, now) || !member.snapshotReply) continue;
            const opponent = room.players[1 - side];
            const status = room.round?.winner ? phase.finished : phase.playing;
            const avatar = opponent?.loaded ? combatAvatar(room.combat.fighters[1 - side], opponent.avatar, now) : invisible;
            member.snapshotReply(status, room.id, room, Math.max(0, Math.ceil(room.startAt - now)), avatar,
                opponent?.glow ?? 0, { sequence: snapshotSequence, tick: room.tickNumber,
                    time: Math.floor(now) >>> 0, at: now });
        }
    }

    return { handle, expire, tick };
}
