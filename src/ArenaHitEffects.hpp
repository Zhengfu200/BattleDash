#pragma once

#include "MatchClient.hpp"

#include <Geode/cocos/draw_nodes/CCDrawNode.h>

namespace battledash {

class ArenaHitEffects {
public:
    struct FighterView {
        cocos2d::CCNode* cube;
        std::uint32_t life;
        CubeAppearance appearance;
    };

    void init(cocos2d::CCNode* parent, int z);
    void clear();
    void update(std::span<CombatHit const> hits, std::array<FighterView, 2> const& fighters);

private:
    using Clock = std::chrono::steady_clock;

    struct ActiveHit {
        CombatHit hit;
        Clock::time_point start;
        bool showShards;
    };

    cocos2d::CCDrawNode* m_layer = nullptr;
    cocos2d::CCNode* m_deathLayer = nullptr;
    std::vector<ActiveHit> m_active;
};

} // namespace battledash
