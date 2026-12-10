#include "MatchClient.hpp"
#include "EmbeddedRelay.hpp"

#include <algorithm>
#include <cmath>

namespace battledash {

namespace {

using namespace std::chrono_literals;
constexpr auto UnstableSilence = 1500ms;
constexpr auto ShieldInputLifetime = 250ms;
constexpr auto CastInputLifetime = 250ms;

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

int FighterState::jetpackSecondsLeft() const {
    if (!jetpack()) return 0;
    return std::clamp(static_cast<int>(std::ceil(
        std::chrono::duration<float>(jetpackEnd - std::chrono::steady_clock::now()).count())), 1, 20);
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
    m_sent = m_received = m_snapshotReceived = m_lastInputAck = 0;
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
    m_peerJetpackAppearance = {};
    m_peerSnapshots.clear();
    m_peerPoseGeneration = 0;
    m_lastServerTime = 0;
    m_serverLocalTime = {};
    m_selfFighter = m_peerFighter = {};
    m_score = {};
    m_round = {};
    m_lastHit = 0;
    m_hits.clear();
    m_rematchRequested = false;
    m_shieldSequence = m_pendingShield = 0;
    m_castSequence = m_pendingCast = 0;
    m_jetpackSwordDeaths = m_transformSequence = m_pendingTransform = m_fireSequence = m_pendingFire = 0;
    m_fireHeld = false;
    m_transformExpires = m_fireExpires = m_fireReadyAt = m_jetpackSampleAt = {};
    m_jetpackShots = {};
    m_shieldRequestExpires = m_shieldReadyAt = m_skillRefreshAt = {};
    m_lastJump = m_lastLife = 0;
    m_lastReply = Clock::now();
    m_nextSend = m_lastReply;
    m_fastSend = m_sendImmediately = false;
    m_diagnosticsSince = m_lastReply;
    m_diagnosticsSent = m_diagnosticsReceived = m_sequenceGaps = 0;
    m_replyIntervalMs = m_arrivalJitterMs = 0.f;
    m_deadline = {};
    m_bestRtt = Clock::duration::max();
    m_rttMs = 0.f;
    m_peerRttMs = 0;
    m_peerSilence = {};
    return true;
}

void MatchClient::requestShield() {
    auto const now = Clock::now();
    if (m_phase != RoomPhase::Playing || !m_selfFighter.health || m_selfFighter.jetpack() || m_pendingShield || frozen(true) ||
        now < m_shieldReadyAt || now - m_lastReply >= ShieldInputLifetime) return;
    if (++m_shieldSequence == 0) ++m_shieldSequence;
    m_pendingShield = m_shieldSequence;
    m_shieldRequestExpires = now + ShieldInputLifetime;
    m_sendImmediately = true;
}

void MatchClient::requestCast() {
    auto const now = Clock::now();
    auto const& skill = m_selfFighter.skill;
    if (m_arenaVersion >= MobilitySkillsVersion && skill.kind == ArenaSkill::SuperSpeed && skill.secondsLeft() > 0.f) return;
    if (m_phase != RoomPhase::Playing || equippedSkill() == LobbySkill::None ||
        !m_selfFighter.health || m_selfFighter.jetpack() || m_pendingCast || frozen(true) ||
        now < m_castReadyAt || now - m_lastReply >= CastInputLifetime) return;
    if (++m_castSequence == 0) ++m_castSequence;
    m_pendingCast = m_castSequence;
    m_castRequestExpires = now + CastInputLifetime;
    m_sendImmediately = true;
}

void MatchClient::requestJetpack() {
    auto const now = Clock::now();
    if (m_phase != RoomPhase::Playing || !m_selfFighter.health || m_selfFighter.jetpack() ||
        !jetpackReady() || m_pendingTransform || frozen(true) || now - m_lastReply >= CastInputLifetime) return;
    if (++m_transformSequence == 0) ++m_transformSequence;
    m_pendingTransform = m_transformSequence;
    m_transformExpires = now + CastInputLifetime;
    m_sendImmediately = true;
}

void MatchClient::requestJetpackShot(float heading) {
    auto const now = Clock::now();
    if (m_phase != RoomPhase::Playing || !m_selfFighter.health || !m_selfFighter.jetpack() ||
        m_pendingFire || frozen(true) || now < m_fireReadyAt || now - m_lastReply >= CastInputLifetime) return;
    if (++m_fireSequence == 0) ++m_fireSequence;
    m_fireHeading = heading;
    m_pendingFire = m_fireSequence;
    m_fireExpires = now + CastInputLifetime;
    m_sendImmediately = true;
}

void MatchClient::setJetpackTrigger(bool held, float heading) {
    if (m_arenaVersion < RapidFireArenaVersion) return;
    if (m_fireHeld != held) m_sendImmediately = true;
    m_fireHeld = held;
    if (held) m_triggerHeading = heading;
}

float MatchClient::jetpackSnapshotAge() const {
    return std::clamp(std::chrono::duration<float>(Clock::now() - m_jetpackSampleAt).count(), 0.f, 0.1f);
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
        m_sendImmediately = true;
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
        m_sendImmediately = true;
    }
}

void MatchClient::selectLobbySkill(LobbySkill skill) {
    auto const maxSkill = m_arenaVersion >= BombArenaVersion ? LobbySkill::Bomb : LobbySkill::FreezeFireball;
    if (canSelectLobbySkill() && skill <= maxSkill) {
        m_requestedLobbySkill = skill;
        m_sendImmediately = true;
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
    m_sendImmediately = true;
}

void MatchClient::requestRematch() {
    if (m_phase == RoomPhase::Finished && !m_rematchRequested) {
        m_rematchRequested = true;
        m_sendImmediately = true;
    }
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
NetworkDiagnostics MatchClient::sampleDiagnostics() {
    auto const now = Clock::now();
    auto const seconds = std::max(0.001f, std::chrono::duration<float>(now - m_diagnosticsSince).count());
    auto const age = std::chrono::duration<float, std::milli>(now - m_lastReply).count();
    NetworkDiagnostics result{m_diagnosticsSent / seconds, m_diagnosticsReceived / seconds,
        m_rttMs, m_arrivalJitterMs, age, m_sequenceGaps};
    m_diagnosticsSince = now;
    m_diagnosticsSent = m_diagnosticsReceived = m_sequenceGaps = 0;
    return result;
}
LobbyState const& MatchClient::lobby() const { return m_lobby; }
bool MatchClient::lobbyReadyRequested() const { return m_lobbyReadyRequested; }
AvatarState const& MatchClient::peer() const { return m_peer; }
RemoteAvatarPose MatchClient::renderedPeer() const {
    if (m_arenaVersion < SnapshotArenaVersion || m_peerSnapshots.empty()) return {m_peer, m_peerJetpackAppearance};
    auto const target = Clock::now() - 33ms;
    auto upper = std::ranges::find_if(m_peerSnapshots, [target](RemoteSnapshot const& sample) {
        return sample.at > target;
    });
    if (upper == m_peerSnapshots.begin()) return upper->pose;
    if (upper != m_peerSnapshots.end()) {
        auto const& after = *upper;
        auto const& before = *std::prev(upper);
        float const fraction = std::chrono::duration<float>(target - before.at).count() /
            std::chrono::duration<float>(after.at - before.at).count();
        auto result = before.pose;
        auto const& nextAvatar = after.pose.avatar;
        result.avatar.x = std::lerp(result.avatar.x, nextAvatar.x, fraction);
        result.avatar.y = std::lerp(result.avatar.y, nextAvatar.y, fraction);
        bool const sameJetpackOrientation = result.jetpackAppearance.facingLeft == after.pose.jetpackAppearance.facingLeft &&
            ((result.avatar.flags ^ nextAvatar.flags) & AvatarState::Inverted) == 0;
        if (!m_peerFighter.jetpack() || sameJetpackOrientation) {
            result.avatar.rotation += std::remainder(nextAvatar.rotation - result.avatar.rotation, 360.f) * fraction;
        }
        return result;
    }
    auto result = m_peerSnapshots.back().pose;
    if (m_peerSnapshots.size() < 2) return result;
    auto const& previous = m_peerSnapshots[m_peerSnapshots.size() - 2];
    auto const& latest = m_peerSnapshots.back();
    auto const elapsed = std::clamp(std::chrono::duration<float>(target - latest.at).count(), 0.f, 0.03f);
    auto const interval = std::chrono::duration<float>(latest.at - previous.at).count();
    if (interval > 0.f) {
        result.avatar.x += (latest.pose.avatar.x - previous.pose.avatar.x) * elapsed / interval;
        result.avatar.y += (latest.pose.avatar.y - previous.pose.avatar.y) * elapsed / interval;
    }
    return result;
}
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
