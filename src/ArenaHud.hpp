#pragma once

#include "MatchClient.hpp"

#include <Geode/cocos/cocoa/CCGeometry.h>
#include <Geode/cocos/include/ccTypes.h>

#include <optional>

class SimplePlayer;
namespace cocos2d { class CCNode; class CCDrawNode; class CCSprite; class CCLabelBMFont; }

namespace battledash {

struct ScoreHud {
    static constexpr float TopMargin = 21.f;
    cocos2d::CCNode* board = nullptr;
    cocos2d::CCLabelBMFont* left = nullptr;
    cocos2d::CCLabelBMFont* right = nullptr;
    ArenaScore displayed;

    void init(cocos2d::CCNode* parent, int z, cocos2d::CCSize size);

    cocos2d::CCLabelBMFont* addLabel(char const* text, float x, cocos2d::ccColor3B color);

    void update(ArenaScore score, bool visible, cocos2d::CCSize size);
};

struct SkillHud {
    cocos2d::CCNode* board = nullptr;
    cocos2d::CCLabelBMFont* countdown = nullptr;
    std::array<cocos2d::CCLabelBMFont*, 2> skills{};
    int displayedCountdown = -1;
    std::array<ArenaSkill, 2> displayedSkills{};
    std::array<int, 2> displayedSeconds{};

    void init(cocos2d::CCNode* parent, int z);

    void update(cocos2d::CCSize size, bool playing, float refresh, std::array<SkillState, 2> const& states);
};

struct FighterHud {
    cocos2d::CCNode* root = nullptr;
    SimplePlayer* icon = nullptr;
    cocos2d::CCLabelBMFont* network = nullptr;
    cocos2d::CCDrawNode* shield = nullptr;
    int shieldSteps = -1;
    std::array<cocos2d::CCSprite*, MaxHealth> hearts{};
    std::array<cocos2d::CCSprite*, MaxHealth> halfHearts{};
    cocos2d::CCSprite* goldHeart = nullptr;
    cocos2d::CCLabelBMFont* jetpackTimer = nullptr;
    int displayedJetpackSeconds = 0;
    cocos2d::CCNode* fragments = nullptr;
    std::optional<std::uint32_t> displayedHealth;
    std::uint32_t displayedLife = 0;
    bool displayedJetpack = false;
    CubeAppearance appearance;
    NetworkLink displayedNetwork;

    void init(cocos2d::CCNode* parent, SpawnSide side, CubeAppearance const& avatar);

    void update(cocos2d::CCNode* parent, SpawnSide side, cocos2d::CCSize size, CubeAppearance const& avatar, FighterState const& fighter);

    void updateShield(SpawnSide side, float progress, bool visible);

    void updateNetwork(NetworkLink link);
};

struct EquippedSkillHud {
    cocos2d::CCNode* root = nullptr;
    cocos2d::CCLabelBMFont* label = nullptr;

    void init(cocos2d::CCNode* parent, LobbySkill skill);

    void update(cocos2d::CCSize size, SpawnSide side, bool playing, bool frozen, bool disarmed, float seconds);
};

} // namespace battledash
