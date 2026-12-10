#include "MatchClient.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstddef>

namespace battledash {

namespace {

using namespace std::chrono_literals;
constexpr std::uint32_t Magic = 0x32304442; // BD02, little endian.
constexpr std::uint32_t Ready = 1;
constexpr std::uint32_t Leave = 2;
constexpr std::uint32_t ConnectionLost = 3;
constexpr std::uint32_t MaxRttMs = 5000;
constexpr std::uint32_t RelayDisconnectMs = 6500;
constexpr auto ClientTimeout = 5s;
constexpr auto FastSendInterval = std::chrono::duration_cast<std::chrono::steady_clock::duration>(
    std::chrono::duration<double>(1.0 / 60));
constexpr std::ptrdiff_t LegacyPacketSize = 264;
constexpr std::ptrdiff_t EquippedSkillPacketSize = 344;
constexpr std::ptrdiff_t SnapshotPacketSize = 376;
constexpr std::ptrdiff_t JetpackPacketSize = 544;
constexpr std::uint32_t LegacyJetpackCooldownMs = 1000;

struct RoomUpdate {
    std::uint32_t magic;
    std::uint32_t sequence;
    std::uint64_t session;
    std::uint64_t room;
    std::uint32_t version;
    RoomRole role;
    std::uint32_t flags;
    AvatarState avatar;
    std::uint32_t jump = 0;
    std::uint32_t life = 0;
    std::array<std::uint32_t, 6> reserved{};
    std::uint32_t round = 0;
    std::uint32_t rematch = 0;
    std::uint32_t lobbyEpoch = 0;
    std::uint32_t hitAck = 0;
    LobbySkill lobbySkill = LobbySkill::None;
    std::array<std::uint32_t, 23> padding{};
    std::uint32_t glow = 0;
    std::uint32_t deathEffect = 0;
    std::uint32_t environmentDeath = 0;
    std::uint32_t lobbyReady = 0;
    std::uint32_t rttMs = 0;
    std::array<std::uint32_t, 3> reservedNetwork{};
    std::uint32_t shieldRequest = 0;
    std::array<std::uint32_t, 3> reservedShield{};
    ArenaMapId loadedMap = ArenaMapId::None;
    ArenaMapId requestedMap = ArenaMapId::None;
    std::uint32_t castRequest = 0;
    std::array<std::uint32_t, 19> reservedCast{};
    SwordSkin swordSkin = SwordSkin::Default;
    std::uint32_t reservedSkin = 0;
    std::uint32_t poseGeneration = 0;
    std::array<std::uint32_t, 4> snapshotReserved{};
    std::uint32_t snapshotPadding = 0;
    std::uint32_t transformRequest = 0;
    std::uint32_t fireRequest = 0;
    float fireHeading = 0.f;
    std::uint32_t fireHeld = 0;
    std::uint32_t jetpackAppearance = 0;
    std::array<std::uint32_t, 1 + JetpackShotSlots * 6> jetpackReserved{};
};

struct RoomReply {
    std::uint32_t magic;
    std::uint32_t sequence;
    std::uint64_t session;
    std::uint64_t room;
    RoomPhase phase;
    SpawnSide side;
    std::uint32_t countdownMs;
    AvatarState peer;
    std::uint32_t health;
    std::uint32_t peerHealth;
    std::uint32_t life;
    std::uint32_t swingMs;
    std::uint32_t peerSwingMs;
    std::uint32_t peerLife;
    ArenaScore score;
    RoundState round;
    std::uint32_t lobbyEpoch;
    std::array<CombatHit, 4> hits;
    std::uint32_t glow;
    std::uint32_t selfSkill;
    std::uint32_t lobbyPresentMask;
    std::uint32_t lobbyReadyMask;
    std::uint32_t peerRttMs;
    std::uint32_t peerSilenceMs;
    RoomCloseReason closeReason;
    std::uint32_t peerSkill;
    std::uint32_t shieldMs;
    std::uint32_t peerShieldMs;
    std::uint32_t shieldCooldownMs;
    std::uint32_t shieldAck;
    ArenaMapId map;
    std::uint32_t skillRefreshMs;
    std::uint32_t castAck;
    std::uint32_t castCooldownMs;
    std::uint32_t frozenMs;
    std::uint32_t peerFrozenMs;
    float frozenX;
    float frozenY;
    float frozenRotation;
    std::uint32_t frozenFlags;
    std::array<EquippedCast, 2> casts;
    std::array<SwordSkin, 2> swordSkins;
    std::uint32_t inputAck = 0;
    std::uint32_t serverTick = 0;
    std::uint32_t snapshotSequence = 0;
    std::uint32_t serverTime = 0;
    std::uint32_t peerPoseGeneration = 0;
    std::uint32_t peerJetpackAppearance = 0;
    std::uint32_t transformAck = 0;
    std::uint32_t fireAck = 0;
    std::uint32_t jetpackMs = 0;
    std::uint32_t peerJetpackMs = 0;
    std::uint32_t swordDeaths = 0;
    std::uint32_t fireCooldownMs = 0;
    std::array<JetpackShot, JetpackShotSlots> jetpackShots{};
};

static_assert(std::endian::native == std::endian::little);
static_assert(sizeof(AvatarState) == 28 && sizeof(CombatHit) == 24);
static_assert(sizeof(JetpackShot) == 24);
static_assert(sizeof(RoomUpdate) == 976 && sizeof(RoomReply) == 976);
static_assert(offsetof(RoomUpdate, poseGeneration) == 352);
static_assert(offsetof(RoomUpdate, transformRequest) == SnapshotPacketSize);
static_assert(offsetof(RoomUpdate, fireHeld) == 388);
static_assert(offsetof(RoomUpdate, jetpackAppearance) == 392 && offsetof(RoomReply, peerJetpackAppearance) == 372);
static_assert(offsetof(RoomReply, transformAck) == SnapshotPacketSize && offsetof(RoomReply, jetpackShots) == 400);
static_assert(offsetof(RoomUpdate, swordSkin) == EquippedSkillPacketSize &&
    offsetof(RoomReply, swordSkins) == EquippedSkillPacketSize);
static_assert(sizeof(EquippedCast) == 24);
static_assert(offsetof(RoomUpdate, castRequest) == LegacyPacketSize && offsetof(RoomReply, castAck) == LegacyPacketSize);
static_assert(offsetof(RoomReply, casts) == 296);
static_assert(offsetof(RoomUpdate, avatar) == 36 && offsetof(RoomReply, peer) == 36);
static_assert(offsetof(RoomUpdate, jump) == 64 && offsetof(RoomReply, health) == 64);
static_assert(offsetof(RoomReply, score) == 88);
static_assert(offsetof(RoomUpdate, round) == 96 && offsetof(RoomReply, round) == 96);
static_assert(offsetof(RoomUpdate, hitAck) == 108 && offsetof(RoomReply, hits) == 112);
static_assert(offsetof(RoomUpdate, lobbySkill) == 112);
static_assert(offsetof(RoomUpdate, glow) == 208 && offsetof(RoomReply, glow) == 208);
static_assert(offsetof(RoomUpdate, deathEffect) == 212 && offsetof(CombatHit, deathEffect) == 20);
static_assert(offsetof(RoomReply, selfSkill) == 212 && offsetof(RoomReply, peerSkill) == 236);
static_assert(offsetof(RoomUpdate, lobbyEpoch) == 104 && offsetof(RoomReply, lobbyEpoch) == 108);
static_assert(offsetof(RoomUpdate, environmentDeath) == 216 && offsetof(RoomReply, lobbyPresentMask) == 216);
static_assert(offsetof(RoomUpdate, lobbyReady) == 220 && offsetof(RoomReply, lobbyReadyMask) == 220);
static_assert(offsetof(RoomUpdate, rttMs) == 224 && offsetof(RoomReply, peerRttMs) == 224);
static_assert(offsetof(RoomReply, closeReason) == 232);
static_assert(offsetof(RoomUpdate, shieldRequest) == 240 && offsetof(RoomReply, shieldMs) == 240);
static_assert(offsetof(RoomReply, shieldAck) == 252);
static_assert(offsetof(RoomUpdate, loadedMap) == 256 && offsetof(RoomReply, map) == 256);
static_assert(offsetof(RoomUpdate, requestedMap) == 260 && offsetof(RoomReply, skillRefreshMs) == 260);

constexpr std::size_t roomPacketSize(std::uint32_t version) {
    if (version >= RapidFireArenaVersion) return sizeof(RoomUpdate);
    if (version >= JetpackArenaVersion) return JetpackPacketSize;
    if (version >= SnapshotArenaVersion) return SnapshotPacketSize;
    if (version >= SwordSkinArenaVersion) return EquippedSkillPacketSize + 8;
    return version >= EquippedSkillArenaVersion ? EquippedSkillPacketSize : LegacyPacketSize;
}

// The low four bits are the skill ID. The remaining bits carry the time left in milliseconds.
constexpr ArenaSkill skillKind(std::uint32_t word) {
    return static_cast<ArenaSkill>(word & 15);
}

constexpr std::uint32_t skillMs(std::uint32_t word) {
    return word >> 4;
}

bool reasonableSkill(std::uint32_t word, ArenaSkill maxSkill) {
    auto const kind = skillKind(word);
    if (kind == ArenaSkill::None) return word == 0;
    std::uint32_t duration = SkillDurationMs;
    switch (kind) {
        case ArenaSkill::QuadSwords:
        case ArenaSkill::InvincibleShield: duration = 5000; break;
        case ArenaSkill::SuperSpeed: duration = 15000; break;
        case ArenaSkill::Heal: duration = 1500; break;
        default: break;
    }
    return kind <= maxSkill && skillMs(word) > 0 && skillMs(word) <= duration;
}

bool reasonable(AvatarState const& peer) {
    return std::abs(peer.x) <= 10000 && std::abs(peer.y) <= 10000 && std::isfinite(peer.rotation) &&
        peer.icon >= 1 && peer.icon <= 1000 && (peer.flags == 0 || peer.flags == AvatarState::Visible ||
            peer.flags == (AvatarState::Visible | AvatarState::Inverted));
}

bool reasonable(CombatHit const& hit) {
    return !hit.id || (std::abs(hit.x) <= 10000 && std::abs(hit.y) <= 10000 && hit.flags <= 5);
}

bool reasonable(EquippedCast const& cast, std::uint32_t version) {
    if (!cast.id) return cast.skill == LobbySkill::None;
    auto const lastSkill = version >= BombArenaVersion ? LobbySkill::BombBlast : LobbySkill::FreezeFireball;
    auto const maxAge = cast.skill == LobbySkill::Bomb ? static_cast<std::uint32_t>(1000.f * BombSeconds) :
        cast.skill == LobbySkill::BombBlast ? static_cast<std::uint32_t>(1000.f * BombBlastSeconds) :
        version >= RebalancedSkillsVersion && cast.skill == LobbySkill::FreezeFireball ? FreezeFireballFlightMs : 3000u;
    return cast.skill > LobbySkill::None && cast.skill <= lastSkill &&
        std::abs(cast.x) <= 12000.f && std::abs(cast.y) <= 12000.f &&
        std::abs(cast.heading) <= 3.2f && cast.ageMs <= maxAge;
}

bool reasonableShot(JetpackShot const& shot) {
    if (!shot.id) return shot.remainingMs == 0;
    return std::abs(shot.x) <= 12000.f && std::abs(shot.y) <= 12000.f && std::abs(shot.heading) <= 3.2f &&
        shot.impact <= 1 && shot.remainingMs > 0 &&
        shot.remainingMs <= (shot.impact ? JetpackShotImpactMs : JetpackShotFlightMs);
}

} // namespace

void MatchClient::tick(std::uint32_t readyRound, AvatarState local, std::uint32_t jump, std::uint32_t life,
    std::uint32_t glow, std::uint32_t deathEffect, bool environmentDeath, std::uint32_t poseGeneration,
    JetpackAppearance jetpackAppearance) {
    m_hits.clear();
    if (!m_socket.isOpen()) {
        return;
    }
    auto const now = Clock::now();
    bool const hasEquippedSkills = m_arenaVersion >= EquippedSkillArenaVersion;
    bool const hasHalfHearts = m_arenaVersion >= DashDamageArenaVersion;
    auto const maxSkill = m_arenaVersion >= MobilitySkillsVersion ? ArenaSkill::Invisible : ArenaSkill::Heal;
    auto const maxWireHealth = hasHalfHearts ? MaxHealthHalves : MaxHealth;
    auto const maxFireCooldown = m_arenaVersion >= RapidFireArenaVersion ? JetpackShotCooldownMs : LegacyJetpackCooldownMs;
    auto const packetSize = roomPacketSize(m_arenaVersion);
    if (m_pendingShield && (now >= m_shieldRequestExpires || readyRound != m_round.number ||
        life != m_selfFighter.life || !(local.flags & AvatarState::Visible))) {
        m_pendingShield = 0;
    }
    if (m_pendingCast && (now >= m_castRequestExpires || readyRound != m_round.number ||
        life != m_selfFighter.life || !(local.flags & AvatarState::Visible) || frozen(true))) {
        m_pendingCast = 0;
    }
    bool const canSendJetpackInput = readyRound == m_round.number && life == m_selfFighter.life &&
        (local.flags & AvatarState::Visible) && !environmentDeath && !frozen(true);
    bool const fireHeld = canSendJetpackInput && m_selfFighter.jetpack() && m_fireHeld;
    if (!canSendJetpackInput || now >= m_transformExpires) m_pendingTransform = 0;
    if (!canSendJetpackInput || now >= m_fireExpires) m_pendingFire = 0;
    bool const fastSend = m_arenaVersion >= TimedCombatArenaVersion && canPlay();
    if (fastSend != m_fastSend) {
        m_fastSend = fastSend;
        m_nextSend = now;
    }
    auto const interval = fastSend ? FastSendInterval : std::chrono::duration_cast<Clock::duration>(50ms);
    bool const due = now >= m_nextSend;
    if (due || m_sendImmediately || jump != m_lastJump || life != m_lastLife) {
        auto const sequence = ++m_sent;
        m_stamps[sequence % m_stamps.size()] = {sequence, now};
        bool const ready = readyRound != 0 && readyRound == m_round.number;
        bool const inLobby = m_arenaVersion >= ReadyRoomArenaVersion &&
            (m_phase == RoomPhase::Connecting || m_phase == RoomPhase::Waiting);
        if (inLobby) {
            local = {0.f, 0.f, 0.f, m_lobbyAppearance.icon, m_lobbyAppearance.primary, m_lobbyAppearance.secondary, 0u};
        }
        RoomUpdate const update{
            Magic, sequence, m_session, m_room, m_arenaVersion, m_role, ready ? Ready : 0u, local, jump, life,
            {}, m_round.number, m_rematchRequested ? 1u : 0u, m_lobby.epoch, m_lastHit,
            inLobby ? m_requestedLobbySkill : LobbySkill::None, {},
            inLobby ? m_lobbyAppearance.glow : ready ? glow : 0u,
            ready ? deathEffect : 0u, ready && environmentDeath ? 1u : 0u,
            m_lobbyReadyRequested ? 1u : 0u,
            static_cast<std::uint32_t>(std::lround(m_rttMs)), {}, m_pendingShield, {},
            m_loadedMap, m_requestedMap, m_pendingCast, {}, m_requestedSwordSkin, 0, poseGeneration,
            {}, 0, m_pendingTransform, m_pendingFire, fireHeld ? m_triggerHeading : m_fireHeading,
            fireHeld ? 1u : 0u, ready ? jetpackAppearance.packed() : 0u,
        };
        m_socket.send(std::as_bytes(std::span(&update, 1)).first(packetSize));
        if (due) m_nextSend += ((now - m_nextSend) / interval + 1) * interval;
        m_sendImmediately = false;
        ++m_diagnosticsSent;
        m_lastJump = jump;
        m_lastLife = life;
    }
    for (int i = 0; i < 8; ++i) {
        RoomReply reply{};
        auto const received = m_socket.receive(std::as_writable_bytes(std::span(&reply, 1)));
        if (received < 0) {
            break;
        }
        bool const snapshots = m_arenaVersion >= SnapshotArenaVersion;
        bool const activeSnapshot = snapshots &&
            (reply.phase == RoomPhase::Playing || reply.phase == RoomPhase::Finished);
        bool const freshReply = snapshots
            ? activeSnapshot ? isNewer(reply.snapshotSequence, m_snapshotReceived)
                : isNewer(reply.sequence, m_received)
            : isNewer(reply.sequence, m_received);
        auto const acknowledgedInput = snapshots ? reply.inputAck : reply.sequence;
        auto const& stamp = m_stamps[acknowledgedInput % m_stamps.size()];
        auto const rtt = stamp.sequence == acknowledgedInput ? now - stamp.at : Clock::duration::zero();
        bool const newerUnmatchedAck = snapshots && isNewer(acknowledgedInput, m_lastInputAck) &&
            stamp.sequence != acknowledgedInput;
        bool const roomError = isRoomError(reply.phase);
        bool const finished = reply.phase == RoomPhase::Finished;
        bool const hasSkills = m_arenaVersion >= RandomSkillArenaVersion && reply.phase == RoomPhase::Playing;
        bool const hasLobbySkills = m_arenaVersion >= ReadyRoomArenaVersion && reply.phase == RoomPhase::Waiting;
        auto const maxLobbySkill = m_arenaVersion >= BombArenaVersion ? 5u : hasEquippedSkills ? 4u : 3u;
        bool const badSkillWords = hasSkills
            ? !reply.skillRefreshMs || reply.skillRefreshMs > SkillRefreshMs ||
                !reasonableSkill(reply.selfSkill, maxSkill) || !reasonableSkill(reply.peerSkill, maxSkill)
            : reply.skillRefreshMs || (hasLobbySkills
                ? reply.selfSkill > maxLobbySkill || reply.peerSkill > maxLobbySkill
                : reply.selfSkill || reply.peerSkill);
        AvatarState const frozenPose{reply.frozenX, reply.frozenY, reply.frozenRotation, 1, 0, 0, reply.frozenFlags};
        if (received != static_cast<std::ptrdiff_t>(packetSize) || reply.magic != Magic || reply.session != m_session ||
            reply.phase < RoomPhase::Waiting || (!finished && reply.phase > RoomPhase::Closed) || reply.side > SpawnSide::Right ||
            (m_room && reply.room != m_room) || !freshReply ||
            (activeSnapshot && (reply.sequence != reply.snapshotSequence || !reply.serverTick || !reply.serverTime)) ||
            (!activeSnapshot && snapshots && reply.sequence != acknowledgedInput) ||
            newerUnmatchedAck || (snapshots && isNewer(acknowledgedInput, m_sent)) ||
            (!snapshots && stamp.sequence != acknowledgedInput) ||
            reply.health > maxWireHealth || reply.peerHealth > maxWireHealth ||
            reply.swingMs > SwingDurationMs || reply.peerSwingMs > SwingDurationMs ||
            reply.shieldMs > ShieldDurationMs || reply.peerShieldMs > ShieldDurationMs ||
            reply.shieldCooldownMs > ShieldCooldownMs ||
            reply.jetpackMs > JetpackDurationMs || reply.peerJetpackMs > JetpackDurationMs ||
            reply.swordDeaths > 3 || reply.fireCooldownMs > maxFireCooldown ||
            !std::ranges::all_of(reply.jetpackShots, reasonableShot) ||
            badSkillWords ||
            reply.swordSkins[0] > SwordSkin::Void || reply.swordSkins[1] > SwordSkin::Void ||
            (hasEquippedSkills && (reply.castCooldownMs > CastCooldownMs || reply.frozenMs > FreezeDurationMs ||
                reply.peerFrozenMs > FreezeDurationMs || (reply.frozenMs &&
                    (!reasonable(frozenPose) || !(frozenPose.flags & AvatarState::Visible))) ||
                !std::ranges::all_of(reply.casts, [this](EquippedCast const& cast) {
                    return reasonable(cast, m_arenaVersion);
                }))) ||
            reply.peerRttMs > MaxRttMs || reply.peerSilenceMs > RelayDisconnectMs ||
            reply.map > ArenaMapId::Arena91 ||
            reply.closeReason > RoomCloseReason::LocalExpired ||
            (reply.phase != RoomPhase::Closed && reply.closeReason != RoomCloseReason::None) ||
            !std::ranges::all_of(reply.hits, [](CombatHit const& hit) { return reasonable(hit); }) ||
            (!roomError && (!reply.room || !reasonable(reply.peer) || reply.round.number == 0 ||
                !reply.lobbyEpoch || (reply.lobbyPresentMask != 1 && reply.lobbyPresentMask != 3) ||
                (m_lobby.epoch && reply.lobbyEpoch != m_lobby.epoch && !isNewer(reply.lobbyEpoch, m_lobby.epoch)) ||
                (reply.lobbyReadyMask & ~reply.lobbyPresentMask) ||
                reply.round.winner > RoundWinner::Right || (reply.round.winner != RoundWinner::None) != finished ||
                reply.round.rematchMask > 3 || (!finished && reply.round.rematchMask != 0) ||
                (m_round.number != 0 && reply.round.number != m_round.number && !isNewer(reply.round.number, m_round.number))))) {
            continue;
        }
        if (m_received) {
            auto const currentSequence = activeSnapshot ? reply.snapshotSequence : reply.sequence;
            auto const previousSequence = activeSnapshot ? m_snapshotReceived : m_received;
            if (previousSequence) m_sequenceGaps += currentSequence - previousSequence - 1;
            auto const spacing = std::chrono::duration<float, std::milli>(now - m_lastReply).count();
            if (m_replyIntervalMs > 0.f) {
                m_arrivalJitterMs = std::lerp(m_arrivalJitterMs, std::abs(spacing - m_replyIntervalMs), 0.125f);
                m_replyIntervalMs = std::lerp(m_replyIntervalMs, spacing, 0.125f);
            } else m_replyIntervalMs = spacing;
        }
        ++m_diagnosticsReceived;
        if (activeSnapshot) m_snapshotReceived = reply.snapshotSequence;
        else m_received = reply.sequence;
        m_lastReply = now;
        m_phase = reply.phase;
        m_closeReason = reply.closeReason;
        m_room = reply.room;
        m_side = reply.side;
        if (roomError) {
            m_peer = {};
            m_peerGlow = 0;
            closeSocket();
            return;
        }
        if (reply.lobbyEpoch != m_lobby.epoch || reply.map != m_map) m_lobbyReadyRequested = false;
        m_map = reply.map;
        if (m_requestedMap == m_map) m_requestedMap = ArenaMapId::None;
        m_lobby = {reply.lobbyEpoch, reply.lobbyPresentMask, reply.lobbyReadyMask};
        m_lobby.swordSkins = reply.swordSkins;
        if (hasLobbySkills) {
            m_lobby.skills[static_cast<unsigned>(reply.side)] = static_cast<LobbySkill>(reply.selfSkill);
            auto const peerSide = reply.side == SpawnSide::Left ? SpawnSide::Right : SpawnSide::Left;
            m_lobby.skills[static_cast<unsigned>(peerSide)] = static_cast<LobbySkill>(reply.peerSkill);
        }
        if (reply.round.number != m_round.number) {
            m_deadline = {};
            m_bestRtt = Clock::duration::max();
            m_rematchRequested = false;
            m_pendingShield = 0;
            m_pendingCast = 0;
            m_pendingTransform = m_pendingFire = 0;
            m_nextSend = now;
            m_lastHit = 0;
            m_hits.clear();
            m_peerSnapshots.clear();
            m_snapshotReceived = 0;
            m_lastServerTime = 0;
            m_serverLocalTime = {};
        }
        m_round = reply.round;
        for (auto const& hit : reply.hits) {
            if (hit.id > m_lastHit) {
                m_hits.push_back(hit);
                m_lastHit = hit.id;
            }
        }
        m_peer = reply.peer;
        m_peerGlow = reply.glow <= CubeAppearance::GlowMask ? reply.glow : 0;
        auto const appearance = JetpackAppearance::unpack(reply.peerJetpackAppearance);
        if (appearance.cubeIcon) {
            m_peerJetpackAppearance = appearance;
        } else if (reply.peerJetpackMs) {
            // Older relays carry the vehicle in the avatar slot, so retain the previous Cube.
            m_peerJetpackAppearance.vehicleIcon = reply.peer.icon;
        } else if (reply.peer.flags & AvatarState::Visible) {
            m_peerJetpackAppearance = {reply.peer.icon};
        }
        m_score = reply.score;
        if (isNewer(acknowledgedInput, m_lastInputAck) && stamp.sequence == acknowledgedInput) {
            auto const rttMs = std::clamp(std::chrono::duration<float, std::milli>(rtt).count(), 1.f, float(MaxRttMs));
            m_rttMs = m_rttMs > 0.f ? std::lerp(m_rttMs, rttMs, 0.15f) : rttMs;
            m_lastInputAck = acknowledgedInput;
        }
        if (activeSnapshot) {
            auto const halfRtt = std::chrono::duration_cast<Clock::duration>(
                std::chrono::duration<double, std::milli>(m_rttMs * 0.5));
            auto const sampleAt = m_lastServerTime && reply.serverTime - m_lastServerTime <= 500
                ? m_serverLocalTime + std::chrono::milliseconds(reply.serverTime - m_lastServerTime)
                : now - std::min(halfRtt, std::chrono::duration_cast<Clock::duration>(150ms));
            m_lastServerTime = reply.serverTime;
            m_serverLocalTime = sampleAt;
            if (reply.peerLife != m_peerFighter.life || reply.peerPoseGeneration != m_peerPoseGeneration ||
                (reply.peerJetpackMs != 0) != m_peerFighter.jetpack() ||
                !(reply.peer.flags & AvatarState::Visible)) {
                m_peerSnapshots.clear();
            }
            m_peerPoseGeneration = reply.peerPoseGeneration;
            if (m_peerSnapshots.empty() || sampleAt > m_peerSnapshots.back().at) {
                m_peerSnapshots.push_back({sampleAt, {reply.peer, m_peerJetpackAppearance}});
                while (m_peerSnapshots.size() > 16 ||
                    m_peerSnapshots.size() > 2 && sampleAt - m_peerSnapshots[1].at > 500ms) {
                    m_peerSnapshots.pop_front();
                }
            }
        }
        m_peerRttMs = reply.peerRttMs;
        m_peerSilence = std::chrono::milliseconds(reply.peerSilenceMs);
        auto const half = std::min(rtt / 2, std::chrono::duration_cast<Clock::duration>(150ms));
        auto const endTime = [now, half](std::uint32_t ms) {
            return ms ? now + std::chrono::milliseconds(ms) - half : Clock::time_point{};
        };
        if (reply.shieldAck == m_pendingShield || m_selfFighter.life != reply.life || !reply.health ||
            reply.phase != RoomPhase::Playing) m_pendingShield = 0;
        if (reply.castAck == m_pendingCast || m_selfFighter.life != reply.life || !reply.health ||
            reply.phase != RoomPhase::Playing || reply.frozenMs) m_pendingCast = 0;
        if (reply.transformAck == m_pendingTransform || m_selfFighter.life != reply.life || !reply.health ||
            reply.phase != RoomPhase::Playing) m_pendingTransform = 0;
        if (reply.fireAck == m_pendingFire || !reply.jetpackMs || reply.frozenMs) m_pendingFire = 0;
        m_jetpackSwordDeaths = reply.swordDeaths;
        m_fireReadyAt = endTime(reply.fireCooldownMs);
        m_jetpackShots = reply.jetpackShots;
        m_jetpackSampleAt = now - half;
        m_castReadyAt = reply.castCooldownMs ? now + std::chrono::milliseconds(reply.castCooldownMs) : Clock::time_point{};
        m_frozenUntil = {endTime(reply.frozenMs), endTime(reply.peerFrozenMs)};
        m_frozenPose = frozenPose;
        m_casts = reply.casts;
        m_castSampleAt = now - half;
        // Be conservative about readiness. A click sent during the relay's cooldown is discarded.
        m_shieldReadyAt = reply.shieldCooldownMs ? now + std::chrono::milliseconds(reply.shieldCooldownMs)
                                                : Clock::time_point{};
        m_skillRefreshAt = endTime(reply.skillRefreshMs);
        auto const decodeSkill = [endTime](std::uint32_t word) {
            return SkillState{skillKind(word), endTime(skillMs(word))};
        };
        auto const healthScale = hasHalfHearts ? 1u : 2u;
        m_selfFighter = {reply.health * healthScale, reply.life, endTime(reply.swingMs), endTime(reply.shieldMs),
            hasSkills ? decodeSkill(reply.selfSkill) : SkillState{}, endTime(reply.jetpackMs)};
        m_peerFighter = {reply.peerHealth * healthScale, reply.peerLife, endTime(reply.peerSwingMs), endTime(reply.peerShieldMs),
            hasSkills ? decodeSkill(reply.peerSkill) : SkillState{}, endTime(reply.peerJetpackMs)};
        if (m_phase == RoomPhase::Countdown) {
            if (reply.countdownMs <= 3000 && rtt <= m_bestRtt) {
                m_bestRtt = rtt;
                m_deadline = now + std::chrono::milliseconds(reply.countdownMs) - half;
            }
        }
    }
    if (now - m_lastReply >= ClientTimeout) {
        if (m_room) sendDeparture(true);
        m_phase = RoomPhase::Timeout;
        m_peer = {};
        m_peerGlow = 0;
        closeSocket();
    }
}

void MatchClient::sendDeparture(bool timedOut) {
    RoomUpdate const update{Magic, ++m_sent, m_session, m_room, m_arenaVersion, m_role,
        timedOut ? ConnectionLost : Leave, {}};
    auto const bytes = std::as_bytes(std::span(&update, 1));
    m_socket.send(bytes.first(roomPacketSize(m_arenaVersion)));
}

} // namespace battledash
