const maxHealth = 4;
const swingDurationMs = 450;
const shieldDurationMs = 450;
const shieldCooldownMs = 2500;
const respawnDelayMs = 650;
const bladeStart = 32;
const bladeEnd = 57;
const halfCubeWithBlade = 17;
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

export function createCombat(hasFloorSpike = false, spawns = defaultSpawns) {
    return {
        hasFloorSpike, updatedAt: null,
        fighters: spawns.map(([spawnX, spawnY], side) => ({
            spawnX, spawnY,
            side, hp: maxHealth, life: 0, confirmedLife: false,
            respawnAt: null, swingAt: null, hitThisSwing: false,
            shieldAt: null, shieldUntil: 0, shieldReadyAt: 0, lastShieldRequest: 0,
            lastJump: 0, pose: null, previousPose: null,
            touchingSpike: false, spikeReadyAt: 0,
        })),
    };
}

export function acceptCombatInput(fighter, packet, loaded, playing, now, isNewer, shieldRequest = 0) {
    const jump = packet.readUInt32LE(64);
    const reportedLife = packet.readUInt32LE(68);
    const newJump = isNewer(jump, fighter.lastJump);
    const newShield = shieldRequest !== 0 && isNewer(shieldRequest, fighter.lastShieldRequest);
    if (newJump) fighter.lastJump = jump;
    if (newShield) fighter.lastShieldRequest = shieldRequest;
    if (!fighter.hp || !loaded || !playing || fighter.life !== reportedLife) return;

    const visible = packet.readUInt32LE(60) !== 0;
    const x = packet.readFloatLE(36);
    const y = packet.readFloatLE(40);
    // Ignore packets still carrying the old position after a server-issued respawn.
    if (!fighter.confirmedLife && fighter.life !== 0 &&
        (!visible || Math.hypot(x - fighter.spawnX, y - fighter.spawnY) > 35)) return;
    fighter.confirmedLife = true;
    const previous = fighter.previousPose;
    const teleported = previous && Math.hypot(x - previous.x, y - previous.y) > teleportDistance;
    fighter.pose = visible ? { x, y, rotation: packet.readFloatLE(44), at: now, teleported } : null;
    if (!visible || teleported) fighter.previousPose = null;
    if (visible && newJump && !swingRemaining(fighter, now)) {
        fighter.swingAt = now;
        fighter.hitThisSwing = false;
    }
    if (visible && newShield && now >= fighter.shieldReadyAt) {
        fighter.shieldAt = now;
        fighter.shieldUntil = now + shieldDurationMs;
        fighter.shieldReadyAt = now + shieldCooldownMs;
    }
}

export function swingRemaining(fighter, now) {
    return fighter.swingAt === null ? 0 : Math.max(0, Math.ceil(fighter.swingAt + swingDurationMs - now));
}

export function shieldRemaining(fighter, now) {
    return Math.max(0, Math.ceil(fighter.shieldUntil - now));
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
    };
}

function bladeContact(attacker, attackerPose, targetPose, at) {
    const progress = (at - attacker.swingAt) / swingDurationMs;
    const theta = attacker.side * Math.PI + (attacker.side === 0 ? 1 : -1) * progress * 2 * Math.PI;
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
    let near = bladeStart;
    let far = bladeEnd;
    for (const [origin, direction] of [[originX, directionX], [originY, directionY]]) {
        if (Math.abs(direction) < 1e-8) {
            if (Math.abs(origin) > halfCubeWithBlade) return null;
            continue;
        }
        const a = (-halfCubeWithBlade - origin) / direction;
        const b = (halfCubeWithBlade - origin) / direction;
        near = Math.max(near, Math.min(a, b));
        far = Math.min(far, Math.max(a, b));
        if (near > far) return null;
    }
    return {
        x: attackerPose.x + Math.cos(theta) * near,
        y: attackerPose.y + Math.sin(theta) * near,
    };
}

function landsHit(attacker, target, from, now) {
    if (attacker.swingAt === null || attacker.hitThisSwing || !attacker.hp || !target.hp ||
        !attacker.pose || !target.pose || now - attacker.pose.at > maxPoseAgeMs ||
        now - target.pose.at > maxPoseAgeMs) return null;

    const first = Math.max(from, attacker.swingAt,
        attacker.pose.teleported ? attacker.pose.at : from,
        target.pose.teleported ? target.pose.at : from);
    const last = Math.min(now, attacker.swingAt + swingDurationMs);
    if (first > last) return null;
    const steps = Math.max(1, Math.ceil((last - first) / sweepStepMs));
    for (let step = 0; step <= steps; step++) {
        const at = first + (last - first) * step / steps;
        const fraction = now === from ? 1 : (at - from) / (now - from);
        const impact = interpolatedPose(target, fraction);
        const contact = bladeContact(attacker, interpolatedPose(attacker, fraction), impact, at);
        if (contact) return { at, impact, contact };
    }
    return null;
}

function applyDamage(target, now) {
    if (target.hp === 1) defeat(target, now);
    else --target.hp;
}

function defeat(target, now) {
    target.hp = 0;
    target.respawnAt = now + respawnDelayMs;
    target.swingAt = null;
    target.pose = null;
    target.previousPose = null;
    target.shieldAt = null;
    target.shieldUntil = 0;
    target.confirmedLife = false;
    target.touchingSpike = false;
}

export function reportEnvironmentDeath(fighter, packet, now, onHit) {
    // The local engine reports a death for its current life until it sees the relay's result.
    if (!fighter.hp || fighter.life !== packet.readUInt32LE(68)) return;
    defeat(fighter, now);
    onHit({ x: packet.readFloatLE(36), y: packet.readFloatLE(40),
        victim: fighter.side, life: fighter.life, lethal: true, blocked: false });
}

function spikeContact(pose, previousPose, now) {
    if (!previousPose || now - previousPose.at > maxSweepIntervalMs) return null;
    let entry = 0;
    let exit = 1;
    for (const [from, to, min, max] of [
        [previousPose.x, pose.x, spike.left, spike.right],
        [previousPose.y, pose.y, spike.bottom, spike.top],
    ]) {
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
    return { x: previousPose.x + (pose.x - previousPose.x) * entry, y: previousPose.y + (pose.y - previousPose.y) * entry };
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
    const hits = [landsHit(left, right, from, now), landsHit(right, left, from, now)];
    for (const [side, attacker] of combat.fighters.entries()) {
        const hit = hits[side];
        if (hit) {
            const target = combat.fighters[1 - side];
            attacker.hitThisSwing = true;
            const blocked = target.shieldAt !== null && hit.at >= target.shieldAt && hit.at < target.shieldUntil;
            if (blocked) {
                target.shieldAt = null;
                target.shieldUntil = 0;
            } else {
                applyDamage(target, now);
            }
            const { x, y } = blocked ? hit.contact : hit.impact;
            onHit?.({ x, y, victim: target.side, life: target.life, lethal: target.hp === 0, blocked });
        }
    }
    for (const fighter of combat.fighters) {
        if (combat.hasFloorSpike) advanceSpike(fighter, now, onHit);
        fighter.previousPose = fighter.pose;
    }
    combat.updatedAt = now;
}

export function combatAvatar(fighter, avatar) {
    const result = Buffer.from(avatar);
    if (!fighter.hp) {
        result.writeUInt32LE(0, 24);
    } else if (fighter.life !== 0 && !fighter.confirmedLife) {
        result.writeFloatLE(fighter.spawnX, 0);
        result.writeFloatLE(fighter.spawnY, 4);
        result.writeFloatLE(0, 8);
        result.writeUInt32LE(1, 24);
    }
    return result;
}
