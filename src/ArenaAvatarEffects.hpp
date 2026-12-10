#pragma once

#include "MatchClient.hpp"

#include <Geode/cocos/cocoa/CCGeometry.h>
#include <Geode/cocos/include/ccTypes.h>
#include <Geode/utils/cocos.hpp>

class SimplePlayer;
namespace cocos2d { class CCNode; class CCDrawNode; class CCSprite; class CCSpriteFrame; }

namespace battledash {

cocos2d::CCDrawNode* makeTeamMarker(SpawnSide side);
void poseTeamMarker(cocos2d::CCDrawNode* marker, cocos2d::CCNode* cube, bool inverted);
cocos2d::CCSpriteFrame* makeShieldFrame(bool impactArc);

struct EdgePlayerIndicator {
    cocos2d::CCNode* root = nullptr;
    SimplePlayer* icon = nullptr;
    CubeAppearance appearance;
    bool jetpack = false;

    void update(cocos2d::CCNode* hud, cocos2d::CCNode* cube, cocos2d::CCSize size, SpawnSide side,
        CubeAppearance const& selected, bool flying);
};

struct RainbowTrail {
    struct Mark {
        cocos2d::CCPoint position;
        float at;
    };
    cocos2d::CCDrawNode* node = nullptr;
    SimplePlayer* shine = nullptr;
    std::uint32_t shineIcon = 0;
    std::array<Mark, 24> marks{};
    std::size_t count = 0;
    float time = 0.f;

    void init(cocos2d::CCNode* parent, int z);

    void clear();

    void update(cocos2d::CCNode* avatar, CubeAppearance const& appearance, bool active, float dt);
};

struct ShieldView {
    cocos2d::CCNode* root = nullptr;
    cocos2d::CCSprite* shell = nullptr;
    cocos2d::CCSprite* pulse = nullptr;
    cocos2d::CCNode* impacts = nullptr;
    geode::Ref<cocos2d::CCSpriteFrame> arc;
    cocos2d::ccColor3B team{};

    void init(cocos2d::CCNode* parent, int z, SpawnSide side, cocos2d::CCSpriteFrame* ring, cocos2d::CCSpriteFrame* arcFrame);

    void update(cocos2d::CCNode* avatar, FighterState const& fighter, bool playing, bool invincible);

    void block(CombatHit const& hit);
};

} // namespace battledash
