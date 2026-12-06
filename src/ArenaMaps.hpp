#pragma once

#include <Geode/Result.hpp>
#include <Geode/cocos/cocoa/CCGeometry.h>

#include <array>
#include <cstdint>
#include <string>

class GJGameLevel;
namespace cocos2d { class CCNode; }

namespace battledash {

enum class ArenaMapId : std::uint32_t;

struct ArenaMap {
    std::string levelData;
    std::string name;
    std::array<cocos2d::CCPoint, 2> spawn;
    int audioTrack = 0;
    int objectCount = 0;
};

char const* arenaMapName(ArenaMapId id);
geode::Result<ArenaMap> loadBundledArena(ArenaMapId id);
GJGameLevel* makeBundledLevel(ArenaMap const& map);
void drawArenaMapMarkers(cocos2d::CCNode* parent, int z, ArenaMap const& map);

} // namespace battledash
