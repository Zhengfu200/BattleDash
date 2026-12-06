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
    std::array<std::uint32_t, 24> padding{};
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
};

static_assert(std::endian::native == std::endian::little);
static_assert(sizeof(AvatarState) == 28 && sizeof(CombatHit) == 24);
static_assert(sizeof(RoomUpdate) == 264 && sizeof(RoomReply) == 264);
static_assert(offsetof(RoomUpdate, avatar) == 36 && offsetof(RoomReply, peer) == 36);
static_assert(offsetof(RoomUpdate, jump) == 64 && offsetof(RoomReply, health) == 64);
static_assert(offsetof(RoomReply, score) == 88);
static_assert(offsetof(RoomUpdate, round) == 96 && offsetof(RoomReply, round) == 96);
static_assert(offsetof(RoomUpdate, hitAck) == 108 && offsetof(RoomReply, hits) == 112);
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

// The low four bits are the skill ID. The remaining bits carry the time left in milliseconds.
constexpr ArenaSkill skillKind(std::uint32_t word) {
    return static_cast<ArenaSkill>(word & 15);
}

constexpr std::uint32_t skillMs(std::uint32_t word) {
    return word >> 4;
}

bool reasonableSkill(std::uint32_t word) {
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
    return kind <= ArenaSkill::Heal && skillMs(word) > 0 && skillMs(word) <= duration;
}

bool reasonable(AvatarState const& peer) {
    return std::abs(peer.x) <= 10000 && std::abs(peer.y) <= 10000 && std::isfinite(peer.rotation) &&
        peer.icon >= 1 && peer.icon <= 1000 && (peer.flags == 0 || peer.flags == AvatarState::Visible ||
            peer.flags == (AvatarState::Visible | AvatarState::Inverted));
}

bool reasonable(CombatHit const& hit) {
    return !hit.id || (std::abs(hit.x) <= 10000 && std::abs(hit.y) <= 10000 && hit.flags <= 5);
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
    std::uint64_t room, bool ownsRelay) {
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
    m_map = m_loadedMap = ArenaMapId::Classic;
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
    if (m_pendingShield && (now >= m_shieldRequestExpires || readyRound != m_round.number ||
        life != m_selfFighter.life || !(local.flags & AvatarState::Visible))) {
        m_pendingShield = 0;
    }
    if (now >= m_nextSend || jump != m_lastJump || life != m_lastLife) {
        auto const sequence = ++m_sent;
        m_stamps[sequence % m_stamps.size()] = {sequence, now};
        bool const ready = readyRound != 0 && readyRound == m_round.number;
        RoomUpdate const update{
            Magic, sequence, m_session, m_room, m_arenaVersion, m_role, ready ? Ready : 0u, local, jump, life,
            {}, m_round.number, m_rematchRequested ? 1u : 0u, m_lobby.epoch, m_lastHit, {},
            ready ? glow : 0u, ready ? deathEffect : 0u, ready && environmentDeath ? 1u : 0u,
            m_lobbyReadyRequested ? 1u : 0u,
            static_cast<std::uint32_t>(std::lround(m_rttMs)), {}, m_pendingShield, {},
            m_loadedMap, m_requestedMap,
        };
        m_socket.send(std::as_bytes(std::span(&update, 1)));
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
        if (received != sizeof(reply) || reply.magic != Magic || reply.session != m_session ||
            reply.phase < RoomPhase::Waiting || (!finished && reply.phase > RoomPhase::Closed) || reply.side > SpawnSide::Right ||
            (m_room && reply.room != m_room) || !isNewer(reply.sequence, m_received) || stamp.sequence != reply.sequence ||
            reply.health > MaxHealth || reply.peerHealth > MaxHealth ||
            reply.swingMs > SwingDurationMs || reply.peerSwingMs > SwingDurationMs ||
            reply.shieldMs > ShieldDurationMs || reply.peerShieldMs > ShieldDurationMs ||
            reply.shieldCooldownMs > ShieldCooldownMs ||
            (hasSkills ? !reply.skillRefreshMs || reply.skillRefreshMs > SkillRefreshMs ||
                !reasonableSkill(reply.selfSkill) || !reasonableSkill(reply.peerSkill)
                : reply.skillRefreshMs || reply.selfSkill || reply.peerSkill) ||
            reply.peerRttMs > MaxRttMs || reply.peerSilenceMs > RelayDisconnectMs ||
            reply.map > ArenaMapId::Arena67 ||
            reply.closeReason > RoomCloseReason::LocalExpired ||
            (reply.phase != RoomPhase::Closed && reply.closeReason != RoomCloseReason::None) ||
            !std::ranges::all_of(reply.hits, [](CombatHit const& hit) { return reasonable(hit); }) ||
            (!roomError && (!reply.room || !reasonable(reply.peer) || reply.round.number == 0 ||
                !reply.lobbyEpoch || (reply.lobbyPresentMask != 1 && reply.lobbyPresentMask != 3) ||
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
        if (reply.round.number != m_round.number) {
            m_deadline = {};
            m_bestRtt = Clock::duration::max();
            m_rematchRequested = false;
            m_pendingShield = 0;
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
        // Be conservative about readiness. A click sent during the relay's cooldown is discarded.
        m_shieldReadyAt = reply.shieldCooldownMs ? now + std::chrono::milliseconds(reply.shieldCooldownMs)
                                                : Clock::time_point{};
        m_skillRefreshAt = endTime(reply.skillRefreshMs);
        auto const decodeSkill = [endTime](std::uint32_t word) {
            return SkillState{skillKind(word), endTime(skillMs(word))};
        };
        m_selfFighter = {reply.health, reply.life, endTime(reply.swingMs), endTime(reply.shieldMs), decodeSkill(reply.selfSkill)};
        m_peerFighter = {reply.peerHealth, reply.peerLife, endTime(reply.peerSwingMs), endTime(reply.peerShieldMs), decodeSkill(reply.peerSkill)};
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
    if (m_phase != RoomPhase::Playing || !m_selfFighter.health || m_pendingShield ||
        now < m_shieldReadyAt || now - m_lastReply >= ShieldInputLifetime) return;
    if (++m_shieldSequence == 0) ++m_shieldSequence;
    m_pendingShield = m_shieldSequence;
    m_shieldRequestExpires = now + ShieldInputLifetime;
    m_nextSend = {};
}

float MatchClient::shieldCooldownProgress() const {
    auto const remaining = std::chrono::duration<float, std::milli>(m_shieldReadyAt - Clock::now()).count();
    return std::clamp(1.f - remaining / ShieldCooldownMs, 0.f, 1.f);
}

float MatchClient::skillRefreshSeconds() const {
    return std::max(0.f, std::chrono::duration<float>(m_skillRefreshAt - Clock::now()).count());
}

void MatchClient::setLobbyReady(bool ready) {
    if (m_phase == RoomPhase::Waiting && (!ready || (hasLoadedMap() && !mapChangePending()))) {
        m_lobbyReadyRequested = ready;
        m_nextSend = {};
    }
}

void MatchClient::markMapLoaded(ArenaMapId map) {
    if (map == m_map) m_loadedMap = map;
}

void MatchClient::requestMap(ArenaMapId map) {
    if (m_role != RoomRole::Host || m_phase != RoomPhase::Waiting || map > ArenaMapId::Arena67 || map == m_map) return;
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
    m_socket.send(std::as_bytes(std::span(&update, 1)));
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
