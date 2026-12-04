import { maxPoseAgeMs } from './arena-combat.mjs';

// World-space edges of the marked region above the center platform in Arena.cpp.
const bounds = { left: 285, right: 375, bottom: 300, top: 392 };
const pointIntervalMs = 5000;

export function createControlPoint() {
    return { scores: [0, 0], owner: null, nextPointAt: 0, lastUpdateAt: null };
}

function isInside(fighter, now) {
    if (!fighter.hp) return false;
    const { pose } = fighter;
    if (!pose || now - pose.at > maxPoseAgeMs) return null;
    return pose.x >= bounds.left && pose.x <= bounds.right &&
        pose.y >= bounds.bottom && pose.y <= bounds.top;
}

export function advanceControlPoint(point, fighters, now) {
    const [left, right] = fighters.map(fighter => isInside(fighter, now));
    const owner = left === true && right === false ? 0 : right === true && left === false ? 1 : null;
    const interrupted = point.lastUpdateAt !== null && now - point.lastUpdateAt > maxPoseAgeMs;
    point.lastUpdateAt = now;

    if (owner !== point.owner || interrupted) {
        point.owner = owner;
        point.nextPointAt = now + pointIntervalMs;
    } else if (owner !== null && now >= point.nextPointAt) {
        ++point.scores[owner];
        point.nextPointAt += pointIntervalMs;
    }
}
