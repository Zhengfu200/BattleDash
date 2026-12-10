#include "MatchClient.hpp"
#include "EmbeddedRelay.hpp"

#include <algorithm>
#include <bit>
#include <cmath>

namespace battledash {
namespace {

using namespace std::chrono_literals;
constexpr std::uint32_t Magic = 0x32304442; // BD02, little endian.
constexpr std::uint32_t Ready = 1;
constexpr std::uint32_t Leave = 2;
constexpr std::uint32_t ConnectionLost = 3;
constexpr std::uint32_t MaxRttMs = 5000;
constexpr std::uint32_t RelayDisconnectMs = 6500;
constexpr auto UnstableSilence = 1500ms;
constexpr auto ClientTimeout = 5s;
constexpr auto ShieldInputLifetime = 250ms;
constexpr auto CastInputLifetime = 250ms;
constexpr std::ptrdiff_t LegacyPacketSize = 264;
constexpr std::ptrdiff_t EquippedSkillPacketSize = 344;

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
};

static_assert(std::endian::native == std::endian::little);
static_assert(sizeof(AvatarState) == 28 && sizeof(CombatHit) == 24);
static_assert(sizeof(RoomUpdate) == 352 && sizeof(RoomReply) == 352);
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
    if (version >= SwordSkinArenaVersion) return sizeof(RoomUpdate);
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

} // namespace

float SkillState::secondsLeft() const {
    return std::max(0.f, std::chrono::duration<float>(end - std::chrono::steady_clock::now()).count());
}

float FighterState::swingProgress() const {
    if (skill.kind == ArenaSkill::AutoAttack && health) {
        auto const left = skill.secondsLeft();
        if (left > 0.f) {
            float const elapsed = std::max(0.f, SkillDurationMs - left * 1000.f);
            return std::fmod(elapsed, static_cast<float>(SwingDurationMs)) / SwingDurationMs;
        }
        return 1.f;
    }
    auto const remaining = std::chrono::duration<float, std::milli>(swingEnd - std::chrono::steady_clock::now()).count();
    return std::clamp(1.f - remaining / SwingDurationMs, 0.f, 1.f);
}

float FighterState::shieldSecondsLeft() const {
    if (!health) return 0.f;
    auto const remaining = std::chrono::duration<float>(shieldEnd - std::chrono::steady_clock::now()).count();
    return std::clamp(remaining, 0.f, ShieldDurationMs / 1000.f);
}

MatchClient::~MatchClient() {
    close();
}

bool MatchClient::open(std::string_view ipv4, std::uint16_t port, RoomRole role, std::uint32_t arenaVersion,
    std::uint64_t room, bool ownsRelay, SwordSkin swordSkin) {
    close();
    if (!m_socket.open(ipv4, port)) {
        return false;
    }
    m_role = role;
    m_ownsRelay = ownsRelay;
    m_arenaVersion = arenaVersion;
    m_session = newSession();
    m_room = room;
    m_sent = m_received = 0;
    m_stamps = {};
    m_phase = RoomPhase::Connecting;
    m_closeReason = RoomCloseReason::None;
    m_lobby = {};
    m_lobbyAppearance = {};
    m_requestedLobbySkill = LobbySkill::None;
    m_requestedSwordSkin = arenaVersion >= SwordSkinArenaVersion && swordSkin <= SwordSkin::Void
        ? swordSkin : SwordSkin::Default;
    m_map = arenaVersion >= GrandArenaDefaultVersion ? ArenaMapId::GrandArena : ArenaMapId::Classic;
    m_loadedMap = arenaVersion >= GrandArenaDefaultVersion ? ArenaMapId::None : ArenaMapId::Classic;
    m_requestedMap = ArenaMapId::None;
    m_lobbyReadyRequested = false;
    m_peer = {};
    m_selfFighter = m_peerFighter = {};
    m_score = {};
    m_round = {};
    m_lastHit = 0;
    m_hits.clear();
    m_rematchRequested = false;
    m_shieldSequence = m_pendingShield = 0;
    m_castSequence = m_pendingCast = 0;
    m_shieldRequestExpires = m_shieldReadyAt = m_skillRefreshAt = {};
    m_lastJump = m_lastLife = 0;
    m_lastReply = Clock::now();
    m_nextSend = m_lastReply;
    m_deadline = {};
    m_bestRtt = Clock::duration::max();
    m_rttMs = 0.f;
    m_peerRttMs = 0;
    m_peerSilence = {};
    return true;
}

void MatchClient::tick(std::uint32_t readyRound, AvatarState local, std::uint32_t jump, std::uint32_t life,
    std::uint32_t glow, std::uint32_t deathEffect, bool environmentDeath) {
    m_hits.clear();
    if (!m_socket.isOpen()) {
        return;
    }
    auto const now = Clock::now();
    bool const hasEquippedSkills = m_arenaVersion >= EquippedSkillArenaVersion;
    bool const hasHalfHearts = m_arenaVersion >= DashDamageArenaVersion;
    auto const maxSkill = m_arenaVersion >= MobilitySkillsVersion ? ArenaSkill::Invisible : ArenaSkill::Heal;
    auto const maxWireHealth = hasHalfHearts ? MaxHealthHalves : MaxHealth;
    auto const packetSize = roomPacketSize(m_arenaVersion);
    if (m_pendingShield && (now >= m_shieldRequestExpires || readyRound != m_round.number ||
        life != m_selfFighter.life || !(local.flags & AvatarState::Visible))) {
        m_pendingShield = 0;
    }
    if (m_pendingCast && (now >= m_castRequestExpires || readyRound != m_round.number ||
        life != m_selfFighter.life || !(local.flags & AvatarState::Visible) || frozen(true))) {
        m_pendingCast = 0;
    }
    if (now >= m_nextSend || jump != m_lastJump || life != m_lastLife) {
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
            m_loadedMap, m_requestedMap, m_pendingCast, {}, m_requestedSwordSkin,
        };
        m_socket.send(std::as_bytes(std::span(&update, 1)).first(packetSize));
        m_nextSend = now + 50ms;
        m_lastJump = jump;
        m_lastLife = life;
    }
    for (int i = 0; i < 8; ++i) {
        RoomReply reply{};
        auto const received = m_socket.receive(std::as_writable_bytes(std::span(&reply, 1)));
        if (received < 0) {
            break;
        }
        auto const& stamp = m_stamps[reply.sequence % m_stamps.size()];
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
            (m_room && reply.room != m_room) || !isNewer(reply.sequence, m_received) || stamp.sequence != reply.sequence ||
            reply.health > maxWireHealth || reply.peerHealth > maxWireHealth ||
            reply.swingMs > SwingDurationMs || reply.peerSwingMs > SwingDurationMs ||
            reply.shieldMs > ShieldDurationMs || reply.peerShieldMs > ShieldDurationMs ||
            reply.shieldCooldownMs > ShieldCooldownMs ||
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
        m_received = reply.sequence;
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
            m_nextSend = now;
            m_lastHit = 0;
            m_hits.clear();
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
        m_score = reply.score;
        auto const rtt = now - stamp.at;
        auto const rttMs = std::clamp(std::chrono::duration<float, std::milli>(rtt).count(), 1.f, float(MaxRttMs));
        m_rttMs = m_rttMs > 0.f ? std::lerp(m_rttMs, rttMs, 0.15f) : rttMs;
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
            hasSkills ? decodeSkill(reply.selfSkill) : SkillState{}};
        m_peerFighter = {reply.peerHealth * healthScale, reply.peerLife, endTime(reply.peerSwingMs), endTime(reply.peerShieldMs),
            hasSkills ? decodeSkill(reply.peerSkill) : SkillState{}};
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

void MatchClient::requestShield() {
    auto const now = Clock::now();
    if (m_phase != RoomPhase::Playing || !m_selfFighter.health || m_pendingShield || frozen(true) ||
        now < m_shieldReadyAt || now - m_lastReply >= ShieldInputLifetime) return;
    if (++m_shieldSequence == 0) ++m_shieldSequence;
    m_pendingShield = m_shieldSequence;
    m_shieldRequestExpires = now + ShieldInputLifetime;
    m_nextSend = {};
}

void MatchClient::requestCast() {
    auto const now = Clock::now();
    auto const& skill = m_selfFighter.skill;
    if (m_arenaVersion >= MobilitySkillsVersion && skill.kind == ArenaSkill::SuperSpeed && skill.secondsLeft() > 0.f) return;
    if (m_phase != RoomPhase::Playing || equippedSkill() == LobbySkill::None ||
        !m_selfFighter.health || m_pendingCast || frozen(true) ||
        now < m_castReadyAt || now - m_lastReply >= CastInputLifetime) return;
    if (++m_castSequence == 0) ++m_castSequence;
    m_pendingCast = m_castSequence;
    m_castRequestExpires = now + CastInputLifetime;
    m_nextSend = {};
}

float MatchClient::castCooldownSeconds() const {
    return std::max(0.f, std::chrono::duration<float>(m_castReadyAt - Clock::now()).count());
}

bool MatchClient::frozen(bool local) const {
    return m_phase == RoomPhase::Playing && Clock::now() < m_frozenUntil[local ? 0 : 1];
}

float MatchClient::castAge(bool local) const {
    return cast(local).ageMs * 0.001f + std::chrono::duration<float>(Clock::now() - m_castSampleAt).count();
}

float MatchClient::shieldCooldownProgress() const {
    auto const remaining = std::chrono::duration<float, std::milli>(m_shieldReadyAt - Clock::now()).count();
    return std::clamp(1.f - remaining / ShieldCooldownMs, 0.f, 1.f);
}

float MatchClient::skillRefreshSeconds() const {
    return std::max(0.f, std::chrono::duration<float>(m_skillRefreshAt - Clock::now()).count());
}

void MatchClient::setLobbyReady(bool ready) {
    if (m_phase == RoomPhase::Waiting &&
        (!ready || (hasLoadedMap() && !mapChangePending() && !lobbySkillPending() && !swordSkinPending()))) {
        m_lobbyReadyRequested = ready;
        m_nextSend = {};
    }
}

bool MatchClient::canSelectLobbyLoadout() const {
    return m_phase == RoomPhase::Waiting && !m_lobbyReadyRequested && !m_lobby.ready(m_side) &&
        !mapChangePending() && hasLoadedMap();
}

bool MatchClient::canSelectLobbySkill() const {
    return canSelectLobbyLoadout() && !lobbySkillPending();
}

bool MatchClient::canSelectSwordSkin() const {
    return m_arenaVersion >= SwordSkinArenaVersion && canSelectLobbyLoadout() && !swordSkinPending();
}

void MatchClient::selectSwordSkin(SwordSkin skin) {
    if (canSelectSwordSkin() && skin <= SwordSkin::Void) {
        m_requestedSwordSkin = skin;
        m_nextSend = {};
    }
}

void MatchClient::selectLobbySkill(LobbySkill skill) {
    auto const maxSkill = m_arenaVersion >= BombArenaVersion ? LobbySkill::Bomb : LobbySkill::FreezeFireball;
    if (canSelectLobbySkill() && skill <= maxSkill) {
        m_requestedLobbySkill = skill;
        m_nextSend = {};
    }
}

void MatchClient::markMapLoaded(ArenaMapId map) {
    if (map == m_map) m_loadedMap = map;
}

void MatchClient::requestMap(ArenaMapId map) {
    if (m_arenaVersion >= GrandArenaDefaultVersion && map == ArenaMapId::Classic) return;
    if (m_role != RoomRole::Host || m_phase != RoomPhase::Waiting || map > ArenaMapId::Arena91 || map == m_map) return;
    m_requestedMap = map;
    m_lobbyReadyRequested = false;
    m_nextSend = {};
}

void MatchClient::requestRematch() {
    if (m_phase == RoomPhase::Finished && !m_rematchRequested) {
        m_rematchRequested = true;
        m_nextSend = {};
    }
}

void MatchClient::sendDeparture(bool timedOut) {
    RoomUpdate const update{Magic, ++m_sent, m_session, m_room, m_arenaVersion, m_role,
        timedOut ? ConnectionLost : Leave, {}};
    auto const bytes = std::as_bytes(std::span(&update, 1));
    m_socket.send(bytes.first(roomPacketSize(m_arenaVersion)));
}

void MatchClient::close() {
    if (m_socket.isOpen()) sendDeparture(false);
    closeSocket();
    m_phase = RoomPhase::Closed;
    m_peer = {};
    m_peerGlow = 0;
}

void MatchClient::closeSocket() {
    m_socket.close();
    m_skillRefreshAt = {};
    m_selfFighter.skill = m_peerFighter.skill = {};
    m_casts = {};
    m_frozenUntil = {};
    m_castReadyAt = {};
    if (m_ownsRelay) {
        stopEmbeddedRelay();
        m_ownsRelay = false;
    }
}

RoomPhase MatchClient::phase() const { return m_phase; }
RoomCloseReason MatchClient::closeReason() const { return m_closeReason; }

NetworkLink MatchClient::networkFor(SpawnSide side) const {
    bool const local = side == m_side;
    bool const localLost = m_phase == RoomPhase::Timeout || m_closeReason == RoomCloseReason::LocalExpired;
    if (localLost) return {0, local ? LinkStatus::Disconnected : LinkStatus::Unknown};
    auto const elapsed = Clock::now() - m_lastReply;
    if (!local) {
        if (m_closeReason == RoomCloseReason::OpponentLeft || m_closeReason == RoomCloseReason::OpponentTimedOut) {
            return {0, LinkStatus::Disconnected};
        }
        if (elapsed >= UnstableSilence || isRoomError(m_phase)) return {};
    }
    auto const rtt = local ? static_cast<std::uint32_t>(std::lround(m_rttMs)) : m_peerRttMs;
    // The relay's room-closure reply was received successfully. Keep that final local status.
    if (local && m_phase == RoomPhase::Closed) return {rtt, LinkStatus::Connected};
    auto const silence = local ? elapsed : elapsed + m_peerSilence;
    return {rtt, silence >= UnstableSilence ? LinkStatus::Unstable : LinkStatus::Connected};
}
SpawnSide MatchClient::side() const { return m_side; }
LobbyState const& MatchClient::lobby() const { return m_lobby; }
bool MatchClient::lobbyReadyRequested() const { return m_lobbyReadyRequested; }
AvatarState const& MatchClient::peer() const { return m_peer; }
CubeAppearance MatchClient::peerAppearance() const {
    return {m_peer.icon, m_peer.primary, m_peer.secondary, m_peerGlow};
}
FighterState const& MatchClient::selfFighter() const { return m_selfFighter; }
FighterState const& MatchClient::peerFighter() const { return m_peerFighter; }
ArenaScore MatchClient::score() const { return m_score; }
RoundState const& MatchClient::round() const { return m_round; }
std::span<CombatHit const> MatchClient::hits() const { return m_hits; }
bool MatchClient::rematchRequested() const { return m_rematchRequested; }

double MatchClient::countdownSeconds() const {
    if (m_deadline == Clock::time_point{}) {
        return 3.0;
    }
    return std::max(0.0, std::chrono::duration<double>(m_deadline - Clock::now()).count());
}

bool MatchClient::canPlay() const {
    return m_phase == RoomPhase::Playing || (m_phase == RoomPhase::Countdown && countdownSeconds() <= 0.0);
}

} // namespace battledash
