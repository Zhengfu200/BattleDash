#pragma once

#include "ArenaMaps.hpp"
#include "MatchClient.hpp"
#include <Geode/cocos/include/ccTypes.h>

#include <memory>
#include <optional>

namespace cocos2d { class CCScene; }

namespace battledash {

struct ArenaPortal {
    cocos2d::CCPoint entrance;
    cocos2d::CCPoint exit;
    cocos2d::ccColor3B color;
};

inline constexpr int ArenaVersion = RapidFireArenaVersion;

cocos2d::CCPoint spawnPosition(SpawnSide side);
cocos2d::CCPoint classicCameraCenter();
std::array<ArenaPortal, 2> const& classicArenaPortals();

std::optional<SpawnSide> arenaSpawn(GJGameLevel* level);
std::shared_ptr<MatchClient> arenaMatch(GJGameLevel* level);
ArenaMap const* arenaMap(GJGameLevel* level);
cocos2d::CCScene* makeArenaScene(SpawnSide side, std::shared_ptr<MatchClient> match,
    std::shared_ptr<ArenaMap const> map);
void addArenaElements(cocos2d::CCNode* parent, int z);
void addSpawnMarker(cocos2d::CCNode* parent, SpawnSide side, cocos2d::ccColor4F color);

} // namespace battledash
