#pragma once

#include "UdpSocket.hpp"

#include <array>
#include <chrono>
#include <deque>
#include <vector>

namespace battledash {

enum class SpawnSide : std::uint32_t { Left, Right };
enum class RoomRole : std::uint32_t { Host = 1, Guest };
enum class ArenaMapId : std::uint32_t { Classic, GrandArena, Arena67, Arena91, None = 0xffffffffu };
enum class LobbySkill : std::uint32_t { None, Fireball, Laser, HomingSpike, FreezeFireball, Bomb, BombBlast };
enum class SwordSkin : std::uint32_t { Default = 0, Diamond = 1, Ember = 2, Moonsteel = 3, Solar = 4, Void = 5 };
enum class RoomPhase : std::uint32_t {
    Connecting, Waiting, Loading, Countdown, Playing, NoRoom, Full, WrongArena, Closed, Timeout, Finished,
};
enum class RoomCloseReason : std::uint32_t { None, OpponentLeft, OpponentTimedOut, LocalExpired };
enum class LinkStatus { Unknown, Connected, Unstable, Disconnected };

struct NetworkLink {
    std::uint32_t rttMs = 0;
    LinkStatus status = LinkStatus::Unknown;

    bool operator==(NetworkLink const&) const = default;
};

constexpr bool isRoomError(RoomPhase phase) {
    return phase >= RoomPhase::NoRoom && phase <= RoomPhase::Timeout;
}

struct LobbyState {
    std::uint32_t epoch = 0;
    std::uint32_t presentMask = 0;
    std::uint32_t readyMask = 0;
    std::array<LobbySkill, 2> skills{};
    std::array<SwordSkin, 2> swordSkins{};

    bool present(SpawnSide side) const { return (presentMask & (1u << static_cast<unsigned>(side))) != 0; }
    bool ready(SpawnSide side) const { return (readyMask & (1u << static_cast<unsigned>(side))) != 0; }
    LobbySkill skill(SpawnSide side) const { return skills[static_cast<unsigned>(side)]; }
    SwordSkin swordSkin(SpawnSide side) const { return swordSkins[static_cast<unsigned>(side)]; }
};

struct CubeAppearance {
    std::uint32_t icon = 1;
    std::uint32_t primary = 0xffffff;
    std::uint32_t secondary = 0xffffff;
    std::uint32_t glow = 0;

    static constexpr std::uint32_t GlowEnabled = 1u << 24;
    static constexpr std::uint32_t GlowMask = GlowEnabled | 0xffffffu;

    bool operator==(CubeAppearance const&) const = default;
};

struct JetpackAppearance {
    std::uint32_t cubeIcon = 0;
    std::uint32_t vehicleIcon = 0;
    bool facingLeft = false;

    static constexpr std::uint32_t IconMask = 0x3ff;
    static constexpr std::uint32_t FacingLeft = 1u << 20;

    constexpr std::uint32_t packed() const {
        if (!cubeIcon || cubeIcon > 1000 || !vehicleIcon || vehicleIcon > 1000) return 0;
        return cubeIcon | (vehicleIcon << 10) | (facingLeft ? FacingLeft : 0u);
    }

    static constexpr JetpackAppearance unpack(std::uint32_t word) {
        JetpackAppearance const appearance{word & IconMask, (word >> 10) & IconMask, (word & FacingLeft) != 0};
        return appearance.packed() == word ? appearance : JetpackAppearance{};
    }
};

struct AvatarState {
    float x = 0;
    float y = 0;
    float rotation = 0;
    std::uint32_t icon = 1;
    std::uint32_t primary = 0xffffff;
    std::uint32_t secondary = 0xffffff;
    std::uint32_t flags = 0;

    static constexpr std::uint32_t Visible = 1;
    static constexpr std::uint32_t Inverted = 2;
};

struct RemoteAvatarPose {
    AvatarState avatar;
    JetpackAppearance jetpackAppearance;
};

inline constexpr std::uint32_t MaxHealth = 4;
inline constexpr std::uint32_t MaxHealthHalves = MaxHealth * 2;
inline constexpr std::uint32_t SwingDurationMs = 450;
inline constexpr std::uint32_t ShieldDurationMs = 450;
inline constexpr std::uint32_t ShieldCooldownMs = 2500;
inline constexpr std::uint32_t RandomSkillArenaVersion = 22;
inline constexpr std::uint32_t ReadyRoomArenaVersion = 24;
inline constexpr std::uint32_t EquippedSkillArenaVersion = 25;
inline constexpr std::uint32_t SwordSkinArenaVersion = 26;
inline constexpr std::uint32_t PersistentLaserArenaVersion = 27;
inline constexpr std::uint32_t GrandArenaDefaultVersion = 29;
inline constexpr std::uint32_t RebalancedSkillsVersion = 30;
inline constexpr std::uint32_t DashDamageArenaVersion = 31;
inline constexpr std::uint32_t MobilitySkillsVersion = 32;
inline constexpr std::uint32_t BombArenaVersion = 33;
inline constexpr std::uint32_t TimedCombatArenaVersion = 34;
inline constexpr std::uint32_t SnapshotArenaVersion = 35;
inline constexpr std::uint32_t JetpackArenaVersion = 36;
inline constexpr std::uint32_t RapidFireArenaVersion = 37;
inline constexpr std::uint32_t JetpackDurationMs = 20000;
inline constexpr std::uint32_t JetpackShotCooldownMs = 200;
inline constexpr std::uint32_t JetpackShotFlightMs = 2000;
inline constexpr std::uint32_t JetpackShotImpactMs = 350;
inline constexpr float JetpackShotSpeed = 900.f;
inline constexpr std::size_t JetpackShotSlots = 24;
static_assert(JetpackShotSlots >= 2 * ((JetpackShotFlightMs + JetpackShotImpactMs + JetpackShotCooldownMs - 1)
    / JetpackShotCooldownMs));
inline constexpr std::uint32_t CastCooldownMs = 5000;
inline constexpr std::uint32_t FreezeDurationMs = 3000;
inline constexpr float FireballSpeed = 450.f;
inline constexpr float FireballRange = 150.f;
inline constexpr float FreezeFireballRange = 1800.f;
inline constexpr auto FreezeFireballFlightMs = static_cast<std::uint32_t>(1000.f * FreezeFireballRange / FireballSpeed);
inline constexpr float LaserSeconds = 3.f;
inline constexpr float HomingSeconds = 3.f;
inline constexpr float BombSeconds = 2.f;
inline constexpr float BombBlastSeconds = 0.42f;
inline constexpr float BombBlastRadius = 48.f;

struct EquippedCast {
    std::uint32_t id = 0;
    LobbySkill skill = LobbySkill::None;
    float x = 0.f;
    float y = 0.f;
    float heading = 0.f;
    std::uint32_t ageMs = 0;
};

struct JetpackShot {
    std::uint32_t id = 0;
    std::uint32_t impact = 0;
    float x = 0.f;
    float y = 0.f;
    float heading = 0.f;
    std::uint32_t remainingMs = 0;
};
inline constexpr std::uint32_t SkillRefreshMs = 20000;
inline constexpr std::uint32_t SkillDurationMs = 10000;
inline constexpr std::uint32_t InvincibleShieldDurationMs = 5000;
inline constexpr std::uint32_t DefaultDeathEffect = 1;
inline constexpr std::uint32_t LastStockDeathEffect = 20;

enum class ArenaSkill : std::uint32_t { None, DualSwords, MiniCube, LongSword, InvincibleShield,
    QuadSwords, AutoAttack, SuperSpeed, Heal, Invisible };

struct SkillState {
    ArenaSkill kind = ArenaSkill::None;
    std::chrono::steady_clock::time_point end{};

    float secondsLeft() const;
};

struct FighterState {
    std::uint32_t health = MaxHealthHalves; // Half-heart units.
    std::uint32_t life = 0;
    std::chrono::steady_clock::time_point swingEnd{};
    std::chrono::steady_clock::time_point shieldEnd{};
    SkillState skill;
    std::chrono::steady_clock::time_point jetpackEnd{};

    float swingProgress() const;
    float shieldSecondsLeft() const;
    bool jetpack() const { return jetpackEnd != std::chrono::steady_clock::time_point{}; }
    int jetpackSecondsLeft() const;
};

struct ArenaScore {
    std::uint32_t left = 0;
    std::uint32_t right = 0;

    bool operator==(ArenaScore const&) const = default;
};

enum class RoundWinner : std::uint32_t { None, Left, Right };

struct RoundState {
    std::uint32_t number = 0;
    RoundWinner winner = RoundWinner::None;
    std::uint32_t rematchMask = 0;
};

struct CombatHit {
    std::uint32_t id = 0;
    float x = 0;
    float y = 0;
    std::uint32_t flags = 0;
    std::uint32_t life = 0;
    std::uint32_t deathEffect = 0;

    SpawnSide victim() const { return static_cast<SpawnSide>(flags & 1u); }
    bool lethal() const { return (flags & 2u) != 0; }
    bool blocked() const { return (flags & 4u) != 0; }
};

struct NetworkDiagnostics {
    float sendHz = 0.f;
    float replyHz = 0.f;
    float roundTripMs = 0.f;
    float arrivalJitterMs = 0.f;
    float replyAgeMs = 0.f;
    std::uint32_t sequenceGaps = 0;
};

class MatchClient {
public:
    ~MatchClient();
    bool open(std::string_view ipv4, std::uint16_t port, RoomRole role, std::uint32_t arenaVersion,
        std::uint64_t room = 0, bool ownsRelay = false, SwordSkin swordSkin = SwordSkin::Default);
    void tick(std::uint32_t readyRound = 0, AvatarState local = {}, std::uint32_t jump = 0, std::uint32_t life = 0,
        std::uint32_t glow = 0, std::uint32_t deathEffect = 0, bool environmentDeath = false,
        std::uint32_t poseGeneration = 0, JetpackAppearance jetpackAppearance = {});
    void setLobbyReady(bool ready);
    void setLobbyAppearance(CubeAppearance appearance) { m_lobbyAppearance = appearance; }
    void selectLobbySkill(LobbySkill skill);
    bool lobbySkillPending() const { return m_requestedLobbySkill != m_lobby.skill(m_side); }
    bool canSelectLobbySkill() const;
    void selectSwordSkin(SwordSkin skin);
    bool swordSkinPending() const { return m_requestedSwordSkin != m_lobby.swordSkin(m_side); }
    bool canSelectSwordSkin() const;
    ArenaMapId selectedMap() const { return m_map; }
    bool hasLoadedMap() const { return m_map == m_loadedMap; }
    bool mapChangePending() const { return m_requestedMap != ArenaMapId::None; }
    void markMapLoaded(ArenaMapId map);
    void requestMap(ArenaMapId map);
    void requestShield();
    void requestCast();
    void requestJetpack();
    void requestJetpackShot(float heading);
    void setJetpackTrigger(bool held, float heading = 0.f);
    bool jetpackReady() const { return m_jetpackSwordDeaths == 3; }
    auto const& jetpackShots() const { return m_jetpackShots; }
    float jetpackSnapshotAge() const;
    void cancelPendingCast() { m_pendingCast = 0; }
    LobbySkill equippedSkill() const { return m_requestedLobbySkill; }
    float castCooldownSeconds() const;
    bool frozen(bool local) const;
    AvatarState const& frozenPose() const { return m_frozenPose; }
    EquippedCast const& cast(bool local) const { return m_casts[local ? 0 : 1]; }
    float castAge(bool local) const;
    float shieldCooldownProgress() const;
    float skillRefreshSeconds() const;
    void requestRematch();
    void close();

    RoomPhase phase() const;
    RoomCloseReason closeReason() const;
    NetworkLink networkFor(SpawnSide side) const;
    NetworkDiagnostics sampleDiagnostics();
    SpawnSide side() const;
    LobbyState const& lobby() const;
    bool lobbyReadyRequested() const;
    AvatarState const& peer() const;
    RemoteAvatarPose renderedPeer() const;
    CubeAppearance peerAppearance() const;
    JetpackAppearance const& peerJetpackAppearance() const { return m_peerJetpackAppearance; }
    FighterState const& selfFighter() const;
    FighterState const& peerFighter() const;
    ArenaScore score() const;
    RoundState const& round() const;
    std::span<CombatHit const> hits() const;
    bool rematchRequested() const;
    double countdownSeconds() const;
    bool canPlay() const;

private:
    using Clock = std::chrono::steady_clock;
    struct SendStamp {
        std::uint32_t sequence = 0;
        Clock::time_point at{};
    };
    struct RemoteSnapshot {
        Clock::time_point at;
        RemoteAvatarPose pose;
    };

    void sendDeparture(bool timedOut);
    void closeSocket();
    bool canSelectLobbyLoadout() const;

    UdpSocket m_socket;
    std::uint64_t m_session = 0;
    std::uint64_t m_room = 0;
    std::uint32_t m_arenaVersion = 0;
    std::uint32_t m_sent = 0;
    std::uint32_t m_received = 0;
    std::uint32_t m_snapshotReceived = 0;
    std::uint32_t m_lastInputAck = 0;
    std::uint32_t m_peerPoseGeneration = 0;
    std::uint32_t m_lastServerTime = 0;
    Clock::time_point m_serverLocalTime{};
    std::deque<RemoteSnapshot> m_peerSnapshots;
    RoomRole m_role = RoomRole::Host;
    bool m_ownsRelay = false;
    RoomPhase m_phase = RoomPhase::Connecting;
    RoomCloseReason m_closeReason = RoomCloseReason::None;
    SpawnSide m_side = SpawnSide::Left;
    LobbyState m_lobby;
    CubeAppearance m_lobbyAppearance;
    LobbySkill m_requestedLobbySkill = LobbySkill::None;
    SwordSkin m_requestedSwordSkin = SwordSkin::Default;
    ArenaMapId m_map = ArenaMapId::Classic;
    ArenaMapId m_loadedMap = ArenaMapId::Classic;
    ArenaMapId m_requestedMap = ArenaMapId::None;
    bool m_lobbyReadyRequested = false;
    AvatarState m_peer;
    std::uint32_t m_peerGlow = 0;
    JetpackAppearance m_peerJetpackAppearance;
    FighterState m_selfFighter;
    FighterState m_peerFighter;
    ArenaScore m_score;
    RoundState m_round;
    std::uint32_t m_lastHit = 0;
    std::vector<CombatHit> m_hits;
    bool m_rematchRequested = false;
    std::uint32_t m_shieldSequence = 0;
    std::uint32_t m_pendingShield = 0;
    Clock::time_point m_shieldRequestExpires{};
    Clock::time_point m_shieldReadyAt{};
    std::uint32_t m_castSequence = 0;
    std::uint32_t m_pendingCast = 0;
    Clock::time_point m_castRequestExpires{};
    Clock::time_point m_castReadyAt{};
    Clock::time_point m_castSampleAt{};
    std::array<Clock::time_point, 2> m_frozenUntil{};
    std::array<EquippedCast, 2> m_casts{};
    AvatarState m_frozenPose;
    Clock::time_point m_skillRefreshAt{};
    std::uint32_t m_jetpackSwordDeaths = 0;
    std::uint32_t m_transformSequence = 0;
    std::uint32_t m_pendingTransform = 0;
    std::uint32_t m_fireSequence = 0;
    std::uint32_t m_pendingFire = 0;
    float m_fireHeading = 0.f;
    float m_triggerHeading = 0.f;
    bool m_fireHeld = false;
    Clock::time_point m_transformExpires{};
    Clock::time_point m_fireExpires{};
    Clock::time_point m_fireReadyAt{};
    Clock::time_point m_jetpackSampleAt{};
    std::array<JetpackShot, JetpackShotSlots> m_jetpackShots{};
    std::uint32_t m_lastJump = 0;
    std::uint32_t m_lastLife = 0;
    std::array<SendStamp, 128> m_stamps{};
    Clock::time_point m_nextSend{};
    bool m_sendImmediately = false;
    bool m_fastSend = false;
    Clock::time_point m_lastReply{};
    Clock::time_point m_diagnosticsSince{};
    std::uint32_t m_diagnosticsSent = 0;
    std::uint32_t m_diagnosticsReceived = 0;
    std::uint32_t m_sequenceGaps = 0;
    float m_replyIntervalMs = 0.f;
    float m_arrivalJitterMs = 0.f;
    Clock::time_point m_deadline{};
    Clock::duration m_bestRtt = Clock::duration::max();
    float m_rttMs = 0.f;
    std::uint32_t m_peerRttMs = 0;
    std::chrono::milliseconds m_peerSilence{};
};

} // namespace battledash
