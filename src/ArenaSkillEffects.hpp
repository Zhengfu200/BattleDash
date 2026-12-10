#pragma once

#include "MatchClient.hpp"

#include <Geode/cocos/cocoa/CCGeometry.h>

namespace cocos2d { class CCNode; class CCDrawNode; }

namespace battledash {

cocos2d::CCNode* makeEquippedSkillIcon(LobbySkill skill, float size);

struct EquippedCastView {
    cocos2d::CCNode* root = nullptr;
    cocos2d::CCDrawNode* beams = nullptr;
    cocos2d::CCDrawNode* particles = nullptr;
    std::array<cocos2d::CCNode*, 8> projectiles{};
    LobbySkill skill = LobbySkill::None;
    std::uint32_t previousId = 0;
    cocos2d::CCPoint spikePosition{};

    void init(cocos2d::CCNode* parent, int z);

    void drawTrail(cocos2d::CCPoint position, cocos2d::CCPoint direction, float age, int lane);

    void drawBombBlast(cocos2d::CCPoint origin, float age);

    void update(EquippedCast const& cast, float age, float delta);
};

struct JetpackEffects {
    cocos2d::CCDrawNode* particles = nullptr;
    std::array<cocos2d::CCNode*, JetpackShotSlots> projectiles{};
    struct Transformation {
        cocos2d::CCPoint origin{};
        float remaining = 0.f;
    };
    std::array<Transformation, 2> transformations{};

    void init(cocos2d::CCNode* parent, int z);
    void transform(bool local, cocos2d::CCPoint position);
    void update(std::array<JetpackShot, JetpackShotSlots> const& shots, float age, float dt);
};

} // namespace battledash
