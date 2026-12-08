#pragma once

#include "UdpSocket.hpp"

#include <array>
#include <chrono>
#include <vector>

namespace battledash {

enum class SpawnSide : std::uint32_t { Left, Right };
enum class RoomRole : std::uint32_t { Host = 1, Guest };
enum class ArenaMapId : std::uint32_t { Classic, GrandArena, Arena67, None = 0xffffffffu };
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

    bool present(SpawnSide side) const { return (presentMask & (1u << static_cast<unsigned>(side))) != 0; }
    bool ready(SpawnSide side) const { return (readyMask & (1u << static_cast<unsigned>(side))) != 0; }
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

inline constexpr std::uint32_t MaxHealth = 4;
inline constexpr std::uint32_t SwingDurationMs = 450;
inline constexpr std::uint32_t ShieldDurationMs = 450;
inline constexpr std::uint32_t ShieldCooldownMs = 2500;
inline constexpr std::uint32_t RandomSkillArenaVersion = 22;
inline constexpr std::uint32_t NativeMiniArenaVersion = 23;
inline constexpr std::uint32_t SkillRefreshMs = 20000;
inline constexpr std::uint32_t SkillDurationMs = 10000;
inline constexpr std::uint32_t InvincibleShieldDurationMs = 5000;
inline constexpr std::uint32_t DefaultDeathEffect = 1;
inline constexpr std::uint32_t LastStockDeathEffect = 20;

enum class ArenaSkill : std::uint32_t { None, DualSwords, MiniCube, LongSword, InvincibleShield,
    QuadSwords, AutoAttack, SuperSpeed, Heal };

struct SkillState {
    ArenaSkill kind = ArenaSkill::None;
    std::chrono::steady_clock::time_point end{};

    float secondsLeft() const;
};

struct FighterState {
    std::uint32_t health = MaxHealth;
    std::uint32_t life = 0;
    std::chrono::steady_clock::time_point swingEnd{};
    std::chrono::steady_clock::time_point shieldEnd{};
    SkillState skill;

    float swingProgress() const;
    float shieldSecondsLeft() const;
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

class MatchClient {
public:
    ~MatchClient();
    bool open(std::string_view ipv4, std::uint16_t port, RoomRole role, std::uint32_t arenaVersion,
        std::uint64_t room = 0, bool ownsRelay = false);
    void tick(std::uint32_t readyRound = 0, AvatarState local = {}, std::uint32_t jump = 0, std::uint32_t life = 0,
        std::uint32_t glow = 0, std::uint32_t deathEffect = 0, bool environmentDeath = false);
    void setLobbyReady(bool ready);
    ArenaMapId selectedMap() const { return m_map; }
    bool hasLoadedMap() const { return m_map == m_loadedMap; }
    bool mapChangePending() const { return m_requestedMap != ArenaMapId::None; }
    void markMapLoaded(ArenaMapId map);
    void requestMap(ArenaMapId map);
    void requestShield();
    float shieldCooldownProgress() const;
    float skillRefreshSeconds() const;
    void requestRematch();
    void close();

    RoomPhase phase() const;
    RoomCloseReason closeReason() const;
    NetworkLink networkFor(SpawnSide side) const;
    SpawnSide side() const;
    LobbyState const& lobby() const;
    bool lobbyReadyRequested() const;
    AvatarState const& peer() const;
    CubeAppearance peerAppearance() const;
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

    void sendDeparture(bool timedOut);
    void closeSocket();

    UdpSocket m_socket;
    std::uint64_t m_session = 0;
    std::uint64_t m_room = 0;
    std::uint32_t m_arenaVersion = 0;
    std::uint32_t m_sent = 0;
    std::uint32_t m_received = 0;
    RoomRole m_role = RoomRole::Host;
    bool m_ownsRelay = false;
    RoomPhase m_phase = RoomPhase::Connecting;
    RoomCloseReason m_closeReason = RoomCloseReason::None;
    SpawnSide m_side = SpawnSide::Left;
    LobbyState m_lobby;
    ArenaMapId m_map = ArenaMapId::Classic;
    ArenaMapId m_loadedMap = ArenaMapId::Classic;
    ArenaMapId m_requestedMap = ArenaMapId::None;
    bool m_lobbyReadyRequested = false;
    AvatarState m_peer;
    std::uint32_t m_peerGlow = 0;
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
    Clock::time_point m_skillRefreshAt{};
    std::uint32_t m_lastJump = 0;
    std::uint32_t m_lastLife = 0;
    std::array<SendStamp, 128> m_stamps{};
    Clock::time_point m_nextSend{};
    Clock::time_point m_lastReply{};
    Clock::time_point m_deadline{};
    Clock::duration m_bestRtt = Clock::duration::max();
    float m_rttMs = 0.f;
    std::uint32_t m_peerRttMs = 0;
    std::chrono::milliseconds m_peerSilence{};
};

} // namespace battledash
