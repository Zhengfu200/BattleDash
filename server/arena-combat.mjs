const maxHealth = 4;
const swingDurationMs = 450;
const shieldDurationMs = 450;
const shieldCooldownMs = 2500;
const respawnDelayMs = 650;
const bladeStart = 32;
const bladeEnd = 57;
const halfCube = 15;
const bladePadding = 2;
const miniCubeScale = 0.6;
export const arenaSkill = Object.freeze({ none: 0, dualSwords: 1, miniCube: 2, longSword: 3, invincibleShield: 4,
    quadSwords: 5, autoAttack: 6, superSpeed: 7, heal: 8, invisible: 9 });
export const skillRefreshMs = 20_000;
export const equippedSkill = Object.freeze({
    none: 0, fireball: 1, laser: 2, homingSpike: 3, freezeFireball: 4, bomb: 5, bombBlast: 6,
});
export const castCooldownMs = 5000;
const freezeDurationMs = 3000;
const fireballRange = 150;
const freezeFireballRange = 1800;
const fireballSpeed = 0.45;
const homingSpeed = 0.42;
const persistentLaserDurationMs = 3000;
const laserHalfWidth = 6;
const bombSpeed = 0.36;
const bombLift = 0.39;
const bombGravity = 0.0011;
const bombFlightMs = 2000;
const bombBlastMs = 420;
const bombRadius = 8;
const blastRadius = 48;
const castDurations = [0, fireballRange / fireballSpeed, 180, 3000, fireballRange / fireballSpeed, bombFlightMs];
const skillDurationMs = 10_000;
const skillDurations = new Map([
    [arenaSkill.invincibleShield, 5000], [arenaSkill.quadSwords, 5000],
    [arenaSkill.superSpeed, 15000], [arenaSkill.heal, 1500], // Heal's duration is its HUD notice only.
]);
const degreesToRadians = Math.PI / 180;
export const maxPoseAgeMs = 250;
const maxSweepIntervalMs = 100;
const sweepStepMs = 4;
const defaultSpawns = [[150, 225], [510, 225]];
// Cube-center collision bounds around the floor spike drawn in Arena.cpp.
const spike = { left: 304, right: 356, bottom: 210, top: 242 };
const spikeCooldownMs = 850;
// A portal crosses the arena between snapshots. There is no intermediate path to sweep.
const teleportDistance = 150;
export const jetpackDurationMs = 20_000;
export const jetpackShotCooldownMs = 200;
const singleFireCooldownMs = 1000;
const heldFireTimeoutMs = 150;
export const jetpackShotSpeed = 0.9;
const jetpackFlightMs = 2000;
const jetpackImpactMs = 350;
const jetpackShotRadius = 7;

export function createCombat(hasFloorSpike = false, spawns = defaultSpawns, persistentLaser = false,
    rebalancedSkills = false, dashDamage = false, speedDisarms = false, bombTerrain = [], timedCombat = 0,
    jetpackEnabled = false, jetpackTerrain = bombTerrain, rapidFire = false) {
    return {
        hasFloorSpike, persistentLaser, rebalancedSkills, dashDamage, bombTerrain, timedCombat, updatedAt: null, skillDrawAt: null,
        jetpackTerrain, jetpackShots: [], nextJetpackShot: 1,
        fighters: spawns.map(([spawnX, spawnY], side) => ({
            spawnX, spawnY,
            side, hp: maxHealth, life: 0, confirmedLife: false, speedDisarms,
            respawnAt: null, swingAt: null, hitSwingAt: null, hitBladeMask: 0,
            shieldAt: null, shieldUntil: 0, shieldReadyAt: 0, lastShieldRequest: 0,
            skill: null, equipped: equippedSkill.none, cast: null, pendingCast: 0, lastCastRequest: 0, castReadyAt: 0,
            freeze: null,
            lastJump: 0, pose: null, previousPose: null,
            touchingSpike: false, spikeReadyAt: 0, dashContact: false, dashThrough: -Infinity,
            history: timedCombat ? [] : null, poseGeneration: 0,
            jetpack: jetpackEnabled ? { swordDeaths: 0, from: Infinity, until: 0, shotReadyAt: 0,
                shotCooldownMs: rapidFire ? jetpackShotCooldownMs : singleFireCooldownMs,
                transformAck: 0, fireAck: 0, pendingTransform: null, pendingShot: null, heldShot: null } : null,
        })),
    };
}

export function grantSkills(combat, at, drawSkill) {
    combat.skillDrawAt = at;
    for (const fighter of combat.fighters) {
        const kind = drawSkill();
        const duration = skillDurations.get(kind) ?? skillDurationMs;
        fighter.skill = { kind, at, until: at + duration, healPending: kind === arenaSkill.heal };
    }
}

function skillAt(fighter, at) {
    const { skill } = fighter;
    return skill && !jetpackActive(fighter, at) && at >= skill.at && at < skill.until ? skill.kind : arenaSkill.none;
}

function attacksDisabled(fighter, at) {
    return jetpackActive(fighter, at) || fighter.speedDisarms && skillAt(fighter, at) === arenaSkill.superSpeed;
}

export function jetpackActive(fighter, at) {
    const jetpack = fighter.jetpack;
    return !!jetpack && at >= jetpack.from && at < jetpack.until;
}

export function acceptJetpackInput(fighter, now, life, transform, fire, heading, isNewer, held = false) {
    const state = fighter.jetpack;
    if (!state) return;
    const newTransform = transform !== 0 && isNewer(transform, state.transformAck);
    const newFire = fire !== 0 && isNewer(fire, state.fireAck);
    if (newTransform) state.transformAck = transform;
    if (newFire) state.fireAck = fire;
    state.heldShot = null;
    if (!fighter.hp || !fighter.confirmedLife || !fighter.pose || fighter.life !== life || frozenAt(fighter, now)) return;
    if (newTransform && state.swordDeaths === 3 && !jetpackActive(fighter, now)) state.pendingTransform ??= now;
    if (!jetpackActive(fighter, now) || !(Math.abs(heading) <= Math.PI + 1e-6)) return;
    if (held && state.shotCooldownMs === jetpackShotCooldownMs) state.heldShot = { heading, at: now };
    if (newFire && now >= state.shotReadyAt) {
        state.pendingShot ??= { heading, at: now };
    }
}

export function activeSkill(fighter, now) {
    const kind = skillAt(fighter, now);
    return { kind, remainingMs: kind ? Math.ceil(fighter.skill.until - now) : 0 };
}

export function acceptCombatInput(fighter, packet, loaded, playing, now, isNewer, shieldRequest = 0, castRequest = 0,
    poseGeneration = fighter.poseGeneration) {
    const jump = packet.readUInt32LE(64);
    const reportedLife = packet.readUInt32LE(68);
    const newJump = isNewer(jump, fighter.lastJump);
    const newShield = shieldRequest !== 0 && isNewer(shieldRequest, fighter.lastShieldRequest);
    if (newJump) fighter.lastJump = jump;
    if (newShield) fighter.lastShieldRequest = shieldRequest;
    const newCast = castRequest !== 0 && isNewer(castRequest, fighter.lastCastRequest);
    if (newCast) fighter.lastCastRequest = castRequest;
    if (!fighter.hp || !loaded || !playing || fighter.life !== reportedLife) return;

    if (frozenAt(fighter, now)) {
        fighter.pose = { ...fighter.freeze.pose, at: now };
        rememberPose(fighter, now);
        return;
    }
    const flags = packet.readUInt32LE(60);
    const visible = flags !== 0;
    const x = packet.readFloatLE(36);
    const y = packet.readFloatLE(40);
    // Ignore packets still carrying the old position after a server-issued respawn.
    if (!fighter.confirmedLife && fighter.life !== 0 &&
        (!visible || Math.hypot(x - fighter.spawnX, y - fighter.spawnY) > 35)) return;
    fighter.confirmedLife = true;
    const previous = fighter.history ? fighter.pose : fighter.previousPose;
    const teleported = poseGeneration !== fighter.poseGeneration ||
        !!previous && Math.hypot(x - previous.x, y - previous.y) > teleportDistance;
    fighter.poseGeneration = poseGeneration;
    fighter.pose = visible ? { x, y, rotation: packet.readFloatLE(44), flags, at: now, teleported } : null;
    rememberPose(fighter, now);
    if (!visible || teleported) fighter.previousPose = null;
    if (visible && newJump && !attacksDisabled(fighter, now) && !swingRemaining(fighter, now)) {
        fighter.swingAt = now;
    }
    if (visible && newShield && !jetpackActive(fighter, now) && now >= fighter.shieldReadyAt) {
        fighter.shieldAt = now;
        fighter.shieldUntil = now + shieldDurationMs;
        fighter.shieldReadyAt = now + shieldCooldownMs;
    }
    if (visible && newCast && fighter.equipped && !jetpackActive(fighter, now) &&
        now >= fighter.castReadyAt) fighter.pendingCast = castRequest;
}

function rememberPose(fighter, at) {
    const history = fighter.history;
    if (!history) return;
    // Keep updates from both seats on one clock, including visibility and portal boundaries.
    const sample = { at, pose: fighter.pose };
    if (history.at(-1)?.at === at) history[history.length - 1] = sample;
    else history.push(sample);
    while (history.length > 64 || history.length > 2 && at - history[1].at > 500) history.shift();
}

function interpolateSamples(before, after, at) {
    const fraction = (at - before.at) / (after.at - before.at);
    const rotation = ((after.rotation - before.rotation) % 360 + 540) % 360 - 180;
    return { ...before, x: before.x + (after.x - before.x) * fraction,
        y: before.y + (after.y - before.y) * fraction, rotation: before.rotation + rotation * fraction };
}

function historicalPose(fighter, at) {
    if (frozenAt(fighter, at)) return fighter.freeze.pose;
    const index = fighter.history.findLastIndex(sample => sample.at <= at);
    const before = fighter.history[index]?.pose;
    if (!before || at - before.at > maxPoseAgeMs) return null;
    const after = fighter.history[index + 1]?.pose;
    if (!after || after.teleported || after.at - before.at > maxPoseAgeMs || before.flags !== after.flags) return before;
    return interpolateSamples(before, after, at);
}

function frozenAt(fighter, at) {
    return fighter.freeze && at >= fighter.freeze.at && at < fighter.freeze.until;
}

export function freezeRemaining(fighter, now) {
    return frozenAt(fighter, now) ? Math.ceil(fighter.freeze.until - now) : 0;
}

export function castCooldownRemaining(fighter, now) {
    return Math.max(0, Math.ceil(fighter.castReadyAt - now));
}

export function visibleCast(fighter, now) {
    const cast = fighter.cast;
    if (cast?.blast) {
        return now < cast.blast.at + bombBlastMs ? cast.blast : null;
    }
    if (cast?.persistentLaser) {
        return !cast.contacted && now < cast.at + persistentLaserDurationMs ? cast : null;
    }
    return cast && now < cast.at + cast.duration &&
        !(cast.kind === equippedSkill.homingSpike && cast.contacted) ? cast : null;
}

export function swingRemaining(fighter, now) {
    if (!fighter.hp || frozenAt(fighter, now)) return 0;
    const start = swingStartAt(fighter, now);
    return start === null ? 0 : Math.max(0, Math.ceil(start + swingDurationMs - now));
}

function swingStartAt(fighter, at) {
    if (attacksDisabled(fighter, at)) return null;
    if (skillAt(fighter, at) === arenaSkill.autoAttack) {
        return fighter.skill.at + Math.floor((at - fighter.skill.at) / swingDurationMs) * swingDurationMs;
    }
    return fighter.swingAt;
}

export function shieldRemaining(fighter, now) {
    return jetpackActive(fighter, now) ? 0 : Math.max(0, Math.ceil(fighter.shieldUntil - now));
}

export function shieldCooldownRemaining(fighter, now) {
    return Math.max(0, Math.ceil(fighter.shieldReadyAt - now));
}

function updateRespawns(fighters, now) {
    for (const fighter of fighters) {
        if (fighter.respawnAt !== null && now >= fighter.respawnAt) {
            fighter.hp = maxHealth;
            fighter.life = (fighter.life + 1) >>> 0;
            fighter.respawnAt = null;
        }
    }
}

function interpolatedPose(fighter, fraction) {
    const { pose, previousPose } = fighter;
    if (!previousPose) return pose;
    return {
        x: previousPose.x + (pose.x - previousPose.x) * fraction,
        y: previousPose.y + (pose.y - previousPose.y) * fraction,
        rotation: pose.rotation,
        flags: pose.flags,
    };
}

function radialContact(attackerPose, targetPose, theta, start, tip, targetHalfSize) {
    const rotation = targetPose.rotation * degreesToRadians;
    const dx = attackerPose.x - targetPose.x;
    const dy = attackerPose.y - targetPose.y;
    const cos = Math.cos(rotation);
    const sin = Math.sin(rotation);
    const originX = dx * cos - dy * sin;
    const originY = dx * sin + dy * cos;
    const directionX = Math.cos(theta + rotation);
    const directionY = Math.sin(theta + rotation);

    // Clip the radial blade segment against the cube in its own rotated frame.
    let near = start;
    let far = tip;
    for (const [origin, direction] of [[originX, directionX], [originY, directionY]]) {
        if (Math.abs(direction) < 1e-8) {
            if (Math.abs(origin) > targetHalfSize) return null;
            continue;
        }
        const a = (-targetHalfSize - origin) / direction;
        const b = (targetHalfSize - origin) / direction;
        near = Math.max(near, Math.min(a, b));
        far = Math.min(far, Math.max(a, b));
        if (near > far) return null;
    }
    return {
        x: attackerPose.x + Math.cos(theta) * near,
        y: attackerPose.y + Math.sin(theta) * near,
    };
}

function collectBladeHits(attacker, target, from, now, hits, longBladeScale, timedPose) {
    if (!attacker.hp || !target.hp || !attacker.pose || !target.pose ||
        now - attacker.pose.at > maxPoseAgeMs || now - target.pose.at > maxPoseAgeMs) return;
    if (attacker.swingAt === null && attacker.skill?.kind !== arenaSkill.autoAttack) return;

    let first = timedPose ? from : Math.max(from, attacker.pose.teleported ? attacker.pose.at : from,
        target.pose.teleported ? target.pose.at : from);
    let last = now;
    if (attacker.skill?.kind !== arenaSkill.autoAttack) {
        first = Math.max(first, attacker.swingAt);
        last = Math.min(last, attacker.swingAt + swingDurationMs);
    }
    if (first > last) return;
    const steps = Math.max(1, Math.ceil((last - first) / sweepStepMs));
    for (let step = 0; step <= steps; step++) {
        const at = first + (last - first) * step / steps;
        const start = swingStartAt(attacker, at);
        if (start === null || at < start || at > start + swingDurationMs) continue;
        if (start !== attacker.hitSwingAt) {
            attacker.hitSwingAt = start;
            attacker.hitBladeMask = 0;
        }
        const skill = skillAt(attacker, at);
        const quad = skill === arenaSkill.quadSwords;
        if (quad ? attacker.hitBladeMask === 15 : attacker.hitBladeMask !== 0) continue;
        const dual = skill === arenaSkill.dualSwords;
        const bladeCount = quad ? 4 : dual ? 2 : 1;
        const fraction = now === from ? 1 : (at - from) / (now - from);
        const impact = timedPose ? historicalPose(target, at) : interpolatedPose(target, fraction);
        const origin = timedPose ? historicalPose(attacker, at) : interpolatedPose(attacker, fraction);
        if (!impact || !origin) continue;
        const progress = (at - start) / swingDurationMs;
        const theta = attacker.side * Math.PI + (attacker.side === 0 ? 1 : -1) * progress * 2 * Math.PI;
        const tip = skill === arenaSkill.longSword ? bladeStart + longBladeScale * (bladeEnd - bladeStart) : bladeEnd;
        const halfSize = halfCube * (skillAt(target, at) === arenaSkill.miniCube ? miniCubeScale : 1) + bladePadding;
        for (let blade = 0; blade < bladeCount; blade++) {
            const bit = 1 << blade;
            if (attacker.hitBladeMask & bit) continue;
            const angle = theta + blade * 2 * Math.PI / bladeCount;
            const contact = radialContact(origin, impact, angle, bladeStart, tip, halfSize);
            if (!contact) continue;
            attacker.hitBladeMask |= bit;
            hits.push({ at, impact, contact, target, damage: dual ? 2 : 1, sword: true });
            if (!quad) break;
        }
    }
}

function poseAt(fighter, at, from, now) {
    if (frozenAt(fighter, at)) return fighter.freeze.pose;
    if (!fighter.pose || fighter.pose.at > at && fighter.pose.teleported ||
        at - fighter.pose.at > maxPoseAgeMs) return null;
    if (!fighter.previousPose || fighter.pose.at === fighter.previousPose.at) return fighter.pose;
    const fraction = now === from ? 1 : Math.max(0, Math.min(1, (at - from) / (now - from)));
    return interpolatedPose(fighter, fraction);
}

function abilityContact(cast, target, impact, at, distance) {
    const laser = cast.kind === equippedSkill.laser;
    const homing = cast.kind === equippedSkill.homingSpike;
    const count = homing ? 1 : cast.kind === equippedSkill.fireball ? 8 : 4;
    const halfSize = halfCube * (skillAt(target, at) === arenaSkill.miniCube ? miniCubeScale : 1) + (homing ? 7 : 6);
    for (let ray = 0; ray < count; ray++) {
        const angle = ray * 2 * Math.PI / count;
        const contact = radialContact(cast, impact, angle, distance, laser ? Infinity : distance, halfSize);
        if (contact) return { at, contact, impact, target, damage: homing ? 2 : 1,
            freezes: cast.kind === equippedSkill.freezeFireball, cast };
    }
    return null;
}

function beamEntry(start, end, radius) {
    if (Math.abs(start) <= radius) return 0;
    const edge = Math.sign(start) * radius;
    if (Math.sign(start) * (end - edge) > 0) return Infinity;
    return (start - edge) / (start - end);
}

function persistentLaserContact(cast, target, now) {
    const expiresAt = cast.at + persistentLaserDurationMs;
    if (!target.hp || !target.confirmedLife || now >= expiresAt + maxSweepIntervalMs) return null;
    const current = poseAt(target, now, now, now);
    if (!current) return null;

    const { pose, previousPose } = target;
    // Sweep only fresh movement samples. A teleport starts at the destination.
    const sweep = now > cast.at && !frozenAt(target, now) && pose.at === now && !pose.teleported &&
        previousPose && previousPose.at < now && now - previousPose.at <= maxSweepIntervalMs &&
        (pose.x !== previousPose.x || pose.y !== previousPose.y);
    const first = sweep ? Math.max(cast.at, previousPose.at) : now;
    if (first >= expiresAt) return null;
    const last = Math.min(now, expiresAt);
    const impactAt = at => sweep ? interpolatedPose(target, (at - previousPose.at) / (now - previousPose.at)) : current;
    const rotation = current.rotation * degreesToRadians;
    const axisProjection = Math.abs(Math.cos(rotation)) + Math.abs(Math.sin(rotation));
    const boundaries = [first];
    if (target.skill?.kind === arenaSkill.miniCube) {
        for (const at of [target.skill.at, target.skill.until]) {
            if (first < at && at <= last) boundaries.push(at);
        }
    }
    boundaries.push(last);

    for (let i = 1; i < boundaries.length; i++) {
        const start = boundaries[i - 1];
        const end = boundaries[i];
        const from = impactAt(start);
        const to = impactAt(end);
        const size = skillAt(target, start) === arenaSkill.miniCube ? halfCube * miniCubeScale : halfCube;
        const radius = size * axisProjection + laserHalfWidth;
        const horizontal = beamEntry(from.y - cast.y, to.y - cast.y, radius);
        const vertical = beamEntry(from.x - cast.x, to.x - cast.x, radius);
        const entry = Math.min(horizontal, vertical);
        if (!Number.isFinite(entry)) continue;
        const at = start + (end - start) * entry;
        if (at >= expiresAt || (i < boundaries.length - 1 && at === end)) continue;
        const impact = impactAt(at);
        const contact = horizontal <= vertical ? { x: impact.x, y: cast.y } : { x: cast.x, y: impact.y };
        return { at, contact, impact, target, damage: 1, cast };
    }
    return null;
}

function bombPosition(cast, at) {
    const age = at - cast.at;
    return {
        x: cast.x + Math.sign(Math.cos(cast.heading)) * bombSpeed * age,
        y: cast.y + Math.sign(Math.sin(cast.heading)) * (bombLift * age - bombGravity * age * age / 2),
    };
}

function terrainEntry(terrain, start, end, radius) {
    let earliest = Infinity;
    for (const tile of terrain) {
        const local = ({ x, y }) => {
            const dx = x - tile.x;
            const dy = y - tile.y;
            return [dx * tile.cos + dy * tile.sin, -dx * tile.sin + dy * tile.cos];
        };
        const [x0, y0] = local(start);
        const [x1, y1] = local(end);
        const width = tile.halfWidth + radius;
        const height = tile.halfHeight + radius;
        const entry = tile.round
            ? ellipseEntry(x0 / width, y0 / height, x1 / width, y1 / height)
            : boxEntry([[x0, x1, -width, width], [y0, y1, -height, height]]);
        if (entry !== null) earliest = Math.min(earliest, entry);
    }
    return earliest;
}

function ellipseEntry(x0, y0, x1, y1) {
    const c = x0 * x0 + y0 * y0 - 1;
    if (c <= 0) return 0;
    const dx = x1 - x0, dy = y1 - y0;
    const a = dx * dx + dy * dy;
    const b = x0 * dx + y0 * dy;
    const discriminant = b * b - a * c;
    if (a === 0 || discriminant < 0) return null;
    const entry = (-b - Math.sqrt(discriminant)) / a;
    return entry >= 0 && entry <= 1 ? entry : null;
}

function jetpackShotPoint(shot, at) {
    const age = at - shot.at;
    return { x: shot.x + shot.vx * age, y: shot.y + shot.vy * age };
}

export function visibleJetpackShots(combat, now) {
    return combat.jetpackShots.flatMap(shot => {
        if (shot.impact) {
            const remaining = Math.ceil(shot.impact.at + jetpackImpactMs - now);
            return remaining > 0 ? [{ ...shot.impact, id: shot.id, heading: shot.heading, remaining, burst: true }] : [];
        }
        const remaining = Math.ceil(shot.expires - now);
        return remaining > 0 ? [{ ...jetpackShotPoint(shot, now), id: shot.id, heading: shot.heading, remaining }] : [];
    });
}

function advanceJetpackShots(combat, now, hits) {
    for (const shot of combat.jetpackShots) {
        if (shot.impact) continue;
        const target = combat.fighters[1 - shot.side];
        const last = Math.min(now, shot.expires, shot.terrainAt);
        while (target.hp && target.confirmedLife && shot.updatedAt < last) {
            const at = shot.updatedAt;
            const mode = target.jetpack;
            const boundary = [mode.from, mode.until].filter(time => time > at);
            const next = Math.min(last, at + sweepStepMs, ...boundary);
            shot.updatedAt = next;
            if (jetpackActive(target, at)) continue;
            const p0 = historicalPose(target, at);
            if (!p0) continue;
            let p1 = historicalPose(target, next) ?? p0;
            if (p1.teleported && p1.at > at) p1 = p0;
            const start = jetpackShotPoint(shot, at);
            const end = jetpackShotPoint(shot, next);
            const angle = p0.rotation * degreesToRadians;
            const cos = Math.cos(angle);
            const sin = Math.sin(angle);
            const x0 = start.x - p0.x, y0 = start.y - p0.y;
            const x1 = end.x - p1.x, y1 = end.y - p1.y;
            const r = jetpackShotRadius + halfCube * (skillAt(target, at) === arenaSkill.miniCube ? miniCubeScale : 1);
            const entry = boxEntry([
                [x0 * cos + y0 * sin, x1 * cos + y1 * sin, -r, r],
                [y0 * cos - x0 * sin, y1 * cos - x1 * sin, -r, r],
            ]);
            if (entry === null) continue;
            const hitAt = at + (next - at) * entry;
            if (hitAt >= shot.terrainAt || jetpackActive(target, hitAt)) continue;
            const contact = jetpackShotPoint(shot, hitAt);
            shot.impact = { ...contact, at: hitAt };
            hits.push({ at: hitAt, impact: historicalPose(target, hitAt) ?? p0,
                contact, target, damage: 1, jetpackShot: true });
            break;
        }
        shot.updatedAt = last;
        if (!shot.impact && shot.terrainAt <= now) {
            shot.impact = { ...jetpackShotPoint(shot, shot.terrainAt), at: shot.terrainAt };
        }
    }
    combat.jetpackShots = combat.jetpackShots.filter(shot =>
        now < (shot.impact ? shot.impact.at + jetpackImpactMs : shot.expires));
}

function applyJetpackInput(combat, fighter, now) {
    const state = fighter.jetpack;
    if (!state) return;
    const transform = state.pendingTransform !== null && state.pendingTransform <= now;
    const queuedShot = state.pendingShot?.at <= now ? state.pendingShot : null;
    const heldShot = state.heldShot && state.heldShot.at <= now && now - state.heldShot.at < heldFireTimeoutMs
        ? state.heldShot : null;
    if (transform) state.pendingTransform = null;
    if (queuedShot) state.pendingShot = null;
    if (!fighter.hp || !fighter.confirmedLife || !fighter.pose || frozenAt(fighter, now) ||
        now - fighter.pose.at > maxPoseAgeMs) return;
    if (transform && state.swordDeaths === 3 && !jetpackActive(fighter, now)) {
        state.swordDeaths = 0;
        state.from = now;
        state.until = now + jetpackDurationMs;
        state.shotReadyAt = now;
        fighter.swingAt = null;
        fighter.pendingCast = 0;
    }
    const aim = heldShot ?? queuedShot;
    // Avoid an extra tick when floating-point tick times differ by less than a nanosecond.
    if (!aim || !jetpackActive(fighter, now) || now + 1e-6 < state.shotReadyAt) return;
    state.shotReadyAt = now + state.shotCooldownMs;
    const { x, y } = fighter.pose;
    const { heading } = aim;
    const shot = { id: combat.nextJetpackShot++, side: fighter.side, x, y, heading,
        vx: Math.cos(heading) * jetpackShotSpeed, vy: Math.sin(heading) * jetpackShotSpeed,
        at: now, updatedAt: now, expires: now + jetpackFlightMs };
    const entry = terrainEntry(combat.jetpackTerrain, shot, jetpackShotPoint(shot, shot.expires), jetpackShotRadius);
    shot.terrainAt = now + entry * jetpackFlightMs;
    combat.jetpackShots.push(shot);
}

function advanceBomb(cast, target, terrain, from, now, hits) {
    if (cast.blast) return;
    const end = Math.min(now, cast.at + bombFlightMs);
    let at = cast.updatedAt;
    let start = bombPosition(cast, at);
    while (at < end) {
        const next = Math.min(end, at + sweepStepMs);
        const position = bombPosition(cast, next);
        const entry = terrainEntry(terrain, start, position, bombRadius);
        if (Number.isFinite(entry)) {
            const contactAt = at + (next - at) * entry;
            const contact = bombPosition(cast, contactAt);
            cast.blast = { ...contact, id: cast.id, kind: equippedSkill.bombBlast, heading: 0, at: contactAt };
            const impact = !target.hp || !target.confirmedLife ? null
                : target.history ? historicalPose(target, contactAt)
                : contactAt >= from ? poseAt(target, contactAt, from, now) : null;
            if (impact) {
                const size = halfCube * (skillAt(target, contactAt) === arenaSkill.miniCube ? miniCubeScale : 1);
                const angle = impact.rotation * degreesToRadians;
                const dx = contact.x - impact.x;
                const dy = contact.y - impact.y;
                const x = Math.max(0, Math.abs(dx * Math.cos(angle) - dy * Math.sin(angle)) - size);
                const y = Math.max(0, Math.abs(dx * Math.sin(angle) + dy * Math.cos(angle)) - size);
                if (Math.hypot(x, y) <= blastRadius) hits.push({ at: contactAt, contact, impact, target, damage: 1, cast });
            }
            return;
        }
        at = cast.updatedAt = next;
        start = position;
    }
}

function advanceCast(cast, target, from, now, hits, terrain, timedPose) {
    if (!cast || cast.contacted) return;
    if (cast.kind === equippedSkill.bomb) {
        advanceBomb(cast, target, terrain, from, now, hits);
        return;
    }
    if (cast.kind === equippedSkill.laser) {
        if (cast.persistentLaser) {
            const hit = persistentLaserContact(cast, target, now);
            if (hit) hits.push(hit);
        }
        return;
    }
    const homing = cast.kind === equippedSkill.homingSpike;
    if (!target.hp || cast.targetLife !== target.life) {
        if (homing) cast.contacted = true;
        return;
    }
    const last = Math.min(now, cast.at + cast.duration);
    // Continue a spike through skipped ticks. Contacts still require a recent target pose.
    let at = cast.updatedAt;
    while (at < last) {
        const next = Math.min(last, at + sweepStepMs);
        const impact = timedPose ? historicalPose(target, next) : poseAt(target, next, from, now);
        if (homing) {
            if (impact) cast.heading = Math.atan2(impact.y - cast.y, impact.x - cast.x);
            const distance = cast.homingSpeed * (next - at);
            cast.x += Math.cos(cast.heading) * distance;
            cast.y += Math.sin(cast.heading) * distance;
        }
        at = next;
        cast.updatedAt = at;
        if (!impact) continue;
        const hit = abilityContact(cast, target, impact, at, homing ? 0 : (at - cast.at) * fireballSpeed);
        if (hit) {
            hits.push(hit);
            break;
        }
    }
}

function launchCast(fighter, target, now, hits, combat) {
    const id = fighter.pendingCast;
    fighter.pendingCast = 0;
    if (!id || !fighter.hp || !fighter.pose || frozenAt(fighter, now) || attacksDisabled(fighter, now)) return;
    fighter.castReadyAt = now + castCooldownMs;
    const { x, y } = fighter.pose;
    const impact = target.hp ? poseAt(target, now, now, now) : null;
    const cast = fighter.cast = {
        id, kind: fighter.equipped, x, y, at: now, updatedAt: now, targetLife: target.life, contacted: false,
        persistentLaser: combat.persistentLaser && fighter.equipped === equippedSkill.laser,
        duration: combat.rebalancedSkills && fighter.equipped === equippedSkill.freezeFireball
            ? freezeFireballRange / fireballSpeed : castDurations[fighter.equipped],
        homingSpeed: combat.rebalancedSkills ? homingSpeed / 2 : homingSpeed,
        heading: impact ? Math.atan2(impact.y - y, impact.x - x) : fighter.side * Math.PI,
    };
    if (cast.kind === equippedSkill.bomb) {
        const horizontal = impact && impact.x !== x ? Math.sign(impact.x - x) : fighter.side === 0 ? 1 : -1;
        const vertical = fighter.pose.flags & 2 ? -1 : 1;
        cast.heading = Math.atan2(vertical * bombLift, horizontal * bombSpeed);
        return;
    }
    const hit = cast.persistentLaser ? persistentLaserContact(cast, target, now) :
        impact && abilityContact(cast, target, impact, now, 0);
    if (hit) hits.push(hit);
}

function applyDamage(target, now, damage = 1) {
    if (target.hp <= damage) defeat(target, now);
    else target.hp -= damage;
}

function defeat(target, now) {
    target.hp = 0;
    target.respawnAt = now + respawnDelayMs;
    target.swingAt = null;
    target.pose = null;
    target.previousPose = null;
    if (target.history) target.history.length = 0;
    target.shieldAt = null;
    target.shieldUntil = 0;
    target.confirmedLife = false;
    target.touchingSpike = false;
    target.dashContact = false;
    target.dashThrough = -Infinity;
    target.freeze = null;
    if (target.jetpack) {
        target.jetpack.until = Math.min(target.jetpack.until, now);
        target.jetpack.pendingTransform = null;
        target.jetpack.pendingShot = null;
        target.jetpack.heldShot = null;
    }
}

export function reportEnvironmentDeath(fighter, packet, now, onHit) {
    // The local engine reports a death for its current life until it sees the relay's result.
    if (!fighter.hp || fighter.life !== packet.readUInt32LE(68)) return;
    defeat(fighter, now);
    onHit({ x: packet.readFloatLE(36), y: packet.readFloatLE(40),
        victim: fighter.side, life: fighter.life, lethal: true, blocked: false });
}

function boxEntry(axes) {
    let entry = 0;
    let exit = 1;
    for (const [from, to, min, max] of axes) {
        const delta = to - from;
        if (delta === 0) {
            if (from < min || from > max) return null;
            continue;
        }
        const a = (min - from) / delta;
        const b = (max - from) / delta;
        entry = Math.max(entry, Math.min(a, b));
        exit = Math.min(exit, Math.max(a, b));
        if (entry > exit) return null;
    }
    return entry;
}

function spikeContact(pose, previousPose, now) {
    if (!previousPose || now - previousPose.at > maxSweepIntervalMs) return null;
    const entry = boxEntry([
        [previousPose.x, pose.x, spike.left, spike.right],
        [previousPose.y, pose.y, spike.bottom, spike.top],
    ]);
    return entry === null ? null : {
        x: previousPose.x + (pose.x - previousPose.x) * entry,
        y: previousPose.y + (pose.y - previousPose.y) * entry,
    };
}

function collectDashHit(attacker, target, now, hits) {
    const { pose, previousPose } = attacker;
    const impact = target.pose;
    if (!attacker.hp || !target.hp || !pose || !impact || frozenAt(attacker, now) ||
        skillAt(attacker, now) !== arenaSkill.superSpeed ||
        now - pose.at > maxPoseAgeMs || now - impact.at > maxPoseAgeMs) {
        attacker.dashContact = false;
        return;
    }
    const radius = halfCube * (skillAt(target, now) === arenaSkill.miniCube ? 1 + miniCubeScale : 2);
    const dx = pose.x - impact.x;
    const dy = pose.y - impact.y;
    const touching = Math.abs(dx) <= radius && Math.abs(dy) <= radius;
    if (attacker.dashContact) {
        attacker.dashContact = touching;
        return;
    }
    if (!previousPose || pose.at !== now || pose.at <= previousPose.at ||
        now - previousPose.at > maxSweepIntervalMs || previousPose.at < attacker.skill.at ||
        pose.teleported || impact.teleported) return;

    const startX = previousPose.x - impact.x;
    const moveX = pose.x - previousPose.x;
    if (moveX === 0 || moveX * startX > 0) return;
    const entry = boxEntry([
        [startX, dx, -radius, radius],
        [previousPose.y - impact.y, dy, -radius, radius],
    ]);
    if (entry === null) return;
    attacker.dashContact = touching;
    const at = previousPose.at + (now - previousPose.at) * entry;
    hits.push({ at, impact, contact: impact, target, damage: 0.5 });
}

function collectTimedDashHits(attacker, target, now, hits) {
    if (!attacker.hp || !target.hp || skillAt(attacker, now) !== arenaSkill.superSpeed || frozenAt(attacker, now)) {
        attacker.dashContact = false;
        attacker.dashThrough = now;
        return;
    }
    const a = attacker.history;
    const b = target.history;
    const earliest = now - maxSweepIntervalMs;
    const latest = Math.min(a.at(-1)?.at ?? -Infinity, b.at(-1)?.at ?? -Infinity);
    if (latest <= attacker.dashThrough || latest <= earliest) return;
    const startAt = Math.max(earliest, attacker.dashThrough, attacker.skill.at);
    let i = Math.max(1, a.findIndex(sample => sample.at > startAt));
    let j = Math.max(1, b.findIndex(sample => sample.at > startAt));
    while (i < a.length && j < b.length) {
        const from = Math.max(startAt, a[i - 1].at, b[j - 1].at);
        const to = Math.min(a[i].at, b[j].at);
        if (to > from) {
            const start = [a[i - 1].pose, b[j - 1].pose];
            const end = [a[i].pose, b[j].pose];
            const continuous = end.every((pose, side) => start[side] && pose && !pose.teleported &&
                pose.at - start[side].at <= maxSweepIntervalMs);
            if (continuous) {
                const [a0, b0] = start.map((sample, side) => interpolateSamples(sample, end[side], from));
                const [a1, b1] = start.map((sample, side) => interpolateSamples(sample, end[side], to));
                const radius = halfCube * (skillAt(target, from) === arenaSkill.miniCube ? 1 + miniCubeScale : 2);
                const x = a0.x - b0.x;
                const y = a0.y - b0.y;
                const dx = a1.x - b1.x;
                const dy = a1.y - b1.y;
                const moveX = a1.x - a0.x;
                const stillTouching = Math.abs(dx) <= radius && Math.abs(dy) <= radius;
                const entry = !attacker.dashContact && moveX !== 0 && moveX * x <= 0
                    ? boxEntry([[x, dx, -radius, radius], [y, dy, -radius, radius]]) : null;
                if (entry !== null) {
                    const at = from + (to - from) * entry;
                    if (!frozenAt(attacker, at)) {
                        const impact = interpolateSamples(start[1], end[1], at);
                        hits.push({ at, impact, contact: impact, target, damage: 0.5 });
                        attacker.dashContact = true;
                    }
                }
                attacker.dashContact &&= stillTouching;
            } else attacker.dashContact = false;
        }
        if (a[i].at <= to) ++i;
        if (b[j].at <= to) ++j;
    }
    attacker.dashThrough = latest;
}

function advanceSpike(fighter, now, onHit) {
    const { pose, previousPose } = fighter;
    if (!fighter.hp || !pose || now - pose.at > maxPoseAgeMs) return;

    const wasTouching = fighter.touchingSpike;
    fighter.touchingSpike = pose.x >= spike.left && pose.x <= spike.right && pose.y >= spike.bottom && pose.y <= spike.top;
    if (wasTouching || now < fighter.spikeReadyAt) return;

    const impact = fighter.touchingSpike ? pose : spikeContact(pose, previousPose, now);
    if (!impact) return;
    fighter.spikeReadyAt = now + spikeCooldownMs;
    applyDamage(fighter, now);
    onHit?.({ x: impact.x, y: impact.y, victim: fighter.side, life: fighter.life, lethal: fighter.hp === 0, blocked: false });
}

export function advanceCombat(combat, now, onHit) {
    const [left, right] = combat.fighters;
    const from = Math.max(combat.updatedAt ?? now, now - maxSweepIntervalMs);
    updateRespawns(combat.fighters, now);
    const hits = [];
    const longBladeScale = combat.rebalancedSkills ? 2.5 : 2;
    const timedPose = combat.timedCombat >= 2;
    collectBladeHits(left, right, from, now, hits, longBladeScale, timedPose);
    collectBladeHits(right, left, from, now, hits, longBladeScale, timedPose);
    if (combat.dashDamage) {
        const dash = combat.timedCombat ? collectTimedDashHits : collectDashHit;
        dash(left, right, now, hits);
        dash(right, left, now, hits);
    }
    advanceCast(left.cast, right, from, now, hits, combat.bombTerrain, timedPose);
    advanceCast(right.cast, left, from, now, hits, combat.bombTerrain, timedPose);
    if (combat.jetpackShots.length) advanceJetpackShots(combat, now, hits);
    // Resolve the draw between contacts on either side of the refresh boundary.
    const healAt = combat.skillDrawAt;
    const applyHeals = () => {
        for (const fighter of combat.fighters) {
            if (!fighter.skill?.healPending) continue;
            fighter.skill.healPending = false;
            if (fighter.hp > 0 && !jetpackActive(fighter, healAt)) fighter.hp = maxHealth;
        }
    };
    let healPending = combat.fighters.some(fighter => fighter.skill?.healPending);
    const defeatedAt = [Infinity, Infinity];
    const resolveHit = hit => {
        if (healPending && hit.at >= healAt) {
            applyHeals();
            healPending = false;
        }
        const target = hit.target;
        const attacker = combat.fighters[1 - target.side];
        if (!target.hp || (!hit.cast && !hit.jetpackShot &&
            (defeatedAt[attacker.side] < hit.at || frozenAt(attacker, hit.at)))) return;
        const flying = jetpackActive(target, hit.at);
        if (hit.jetpackShot && flying) return;
        if (hit.cast) hit.cast.contacted = true;
        const invincible = skillAt(target, hit.at) === arenaSkill.invincibleShield;
        const manualBlock = !flying && !invincible && target.shieldAt !== null &&
            hit.at >= target.shieldAt && hit.at < target.shieldUntil;
        const blocked = invincible || manualBlock;
        if (manualBlock) {
            target.shieldAt = null;
            target.shieldUntil = 0;
        }
        if (!blocked && hit.freezes) {
            const pose = { ...hit.impact, at: now };
            target.freeze = { pose, at: hit.at, until: hit.at + freezeDurationMs };
            target.pose = target.previousPose = pose;
            rememberPose(target, now);
            target.swingAt = null;
            return;
        }
        if (!blocked) {
            applyDamage(target, now, flying ? target.hp : hit.damage);
            if (!target.hp) {
                defeatedAt[target.side] = hit.at;
                if (hit.sword && !flying && target.jetpack) {
                    target.jetpack.swordDeaths = Math.min(3, target.jetpack.swordDeaths + 1);
                }
            }
        }
        const { x, y } = blocked ? hit.contact : hit.impact;
        onHit?.({ x, y, victim: target.side, life: target.life, lethal: target.hp === 0, blocked });
    };
    hits.sort((a, b) => a.at - b.at).forEach(resolveHit);
    hits.length = 0;
    if (healPending && healAt <= now) {
        applyHeals();
        healPending = false;
    }
    applyJetpackInput(combat, left, now);
    applyJetpackInput(combat, right, now);
    launchCast(left, right, now, hits, combat);
    launchCast(right, left, now, hits, combat);
    hits.forEach(resolveHit);
    if (healPending) applyHeals();
    for (const fighter of combat.fighters) {
        if (combat.hasFloorSpike) advanceSpike(fighter, now, onHit);
        fighter.previousPose = fighter.pose;
    }
    combat.updatedAt = now;
}

export function combatAvatar(fighter, avatar, now) {
    const result = Buffer.from(avatar);
    if (!fighter.hp) {
        result.writeUInt32LE(0, 24);
    } else if (frozenAt(fighter, now)) {
        const { x, y, rotation, flags } = fighter.freeze.pose;
        result.writeFloatLE(x, 0);
        result.writeFloatLE(y, 4);
        result.writeFloatLE(rotation, 8);
        result.writeUInt32LE(flags, 24);
    } else if (fighter.life !== 0 && !fighter.confirmedLife) {
        result.writeFloatLE(fighter.spawnX, 0);
        result.writeFloatLE(fighter.spawnY, 4);
        result.writeFloatLE(0, 8);
        result.writeUInt32LE(1, 24);
    }
    return result;
}
