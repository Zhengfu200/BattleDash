#pragma once

#include "MatchClient.hpp"

#include <Geode/cocos/cocoa/CCGeometry.h>
#include <Geode/cocos/include/ccTypes.h>

namespace cocos2d { class CCNode; class CCDrawNode; class CCSprite; }

namespace battledash {

inline constexpr float SwordPommelCenter = 22.f;
inline constexpr float SwordPommelRadius = 2.f;
inline constexpr float SwordHiltEdge = SwordPommelCenter - SwordPommelRadius;

struct SwordEffectStyle;

struct SwordVisual {
    cocos2d::CCNode* root = nullptr;
    cocos2d::CCDrawNode* defaultArt = nullptr;
    cocos2d::CCSprite* hilt = nullptr;
    cocos2d::CCSprite* blade = nullptr;
    cocos2d::CCDrawNode* motes = nullptr;
    SwordSkin skin = SwordSkin::Default;
    bool extended = false;
    float bladeScale = 1.f;
    float moteTime = 0.f;

    void init(cocos2d::CCNode* parent, int z);

    void update(SwordSkin selected, SpawnSide side, bool longSword = false);

    float tip() const;

    void clearMotes();

    void updateMotes(SpawnSide side, int bladeIndex, int bladeCount, float dt);

    void loadSprites(SpawnSide side);
};

struct SwordTrail {
    struct Pose {
        cocos2d::CCPoint center;
        float rotation;
        double time;

        cocos2d::CCPoint point(float radius, float offset = 0.f) const;
    };

    std::array<Pose, 16> poses{};
    std::size_t size = 0;
    float previousProgress = 1.f;
    bool wasAutomatic = false;

    void clear();

    void addPose(Pose pose);

    void drawBand(cocos2d::CCDrawNode& node, Pose const& from, Pose const& to, float radius, float offset,
        float fromWidth, float toWidth, cocos2d::ccColor4F color) const;

    void drawSweep(cocos2d::CCDrawNode& node, SwordEffectStyle const& style, Pose const& from, Pose const& to,
        double now, float tip, float hand, float opacity) const;

    void update(cocos2d::CCDrawNode& node, SwordEffectStyle const& style, Pose const& current, float progress,
        bool automatic, float tip, float hand, int bladeCount);
};

struct SwordView {
    std::array<SwordVisual, 4> blades{};
    std::array<SwordTrail, 4> trails{};
    cocos2d::CCDrawNode* trailLayer = nullptr;
    double effectTime = 0.0;
    int previousBladeCount = 0;

    void init(cocos2d::CCNode* parent, int z);

    void clearEffects();

    void update(cocos2d::CCNode* avatar, SpawnSide side, float swing, ArenaSkill skill, SwordSkin skin,
        float dt, bool showEffects, bool showSweep);
};

} // namespace battledash
