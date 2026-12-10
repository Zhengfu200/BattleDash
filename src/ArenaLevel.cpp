#include "ArenaLevel.hpp"

#include <Geode/Geode.hpp>
#include <Geode/binding/PlayLayer.hpp>
#include <Geode/cocos/support/zip_support/ZipUtils.h>

#include <utility>

using namespace geode::prelude;

namespace battledash {

namespace {

constexpr char ArenaSpawnKey[] = "battledash.multiplayer/arena-spawn";
constexpr char ArenaMatchKey[] = "battledash.multiplayer/arena-match";
constexpr int TileSize = 30;
constexpr int SolidBlock = 1;
constexpr int YellowJumpOrb = 36;
constexpr int FloorY = 105;
constexpr int CeilingY = 345;
// PlayLayer adds three tiles of vertical padding when it loads Platformer objects.
constexpr int WorldYOffset = 3 * TileSize;
constexpr int LeftWall = 45;
constexpr int RightWall = 615;
constexpr float LeftSpawnX = 150.f;
constexpr float RightSpawnX = 510.f;
constexpr float SpawnY = FloorY + WorldYOffset + TileSize;
constexpr float CameraCenterX = (LeftWall + RightWall) / 2.f - TileSize / 2.f;
constexpr float CameraCenterY = (FloorY + CeilingY) / 2.f + WorldYOffset;
constexpr int ApproachPlatformY = FloorY + 45;
constexpr int CenterPlatformX = (LeftWall + RightWall) / 2;
constexpr int CenterPlatformY = ApproachPlatformY + 45;
constexpr int SidePlatformY = CenterPlatformY;
constexpr float PortalExitY = SidePlatformY + WorldYOffset + TileSize;
constexpr int SpikeCenterX = CenterPlatformX;
constexpr float SpikeBaseY = FloorY + WorldYOffset + TileSize / 2.f;

constexpr std::array ArenaPortals{
    ArenaPortal{{90.f, SpawnY}, {540.f, PortalExitY}, {194, 140, 255}},
    ArenaPortal{{570.f, SpawnY}, {120.f, PortalExitY}, {155, 255, 106}},
};

ccColor4F tintedAlpha(ccColor4F color, float alpha) {
    return {color.r * alpha, color.g * alpha, color.b * alpha, alpha};
}

class ArenaMatchBinding final : public CCObject {
public:
    ArenaMatchBinding(std::shared_ptr<MatchClient> match, std::shared_ptr<ArenaMap const> map)
        : match(std::move(match)), map(std::move(map)) {}
    std::shared_ptr<MatchClient> match;
    std::shared_ptr<ArenaMap const> map;
};

ArenaMatchBinding* arenaBinding(GJGameLevel* level) {
    auto* object = level ? level->getUserObject(ArenaMatchKey) : nullptr;
    return static_cast<ArenaMatchBinding*>(object);
}

GJGameLevel* makeArena(SpawnSide side, std::shared_ptr<MatchClient> match, std::shared_ptr<ArenaMap const> map) {
    auto* level = map ? makeBundledLevel(*map) : GJGameLevel::create();
    if (!level) {
        return nullptr;
    }
    if (!map) level->m_levelName = "BattleDash Arena";
    level->m_levelType = GJLevelType::Editor;
    level->m_levelLength = GJGameLevel::getLengthKey(0, true);
    level->m_levelVersion = ArenaVersion;
    level->setUserObject(ArenaSpawnKey, CCInteger::create(static_cast<int>(side)));
    auto* binding = new ArenaMatchBinding(std::move(match), std::move(map));
    binding->autorelease();
    level->setUserObject(ArenaMatchKey, binding);
    if (binding->map) return level;

    // Level header: Cube, Platformer, with the first native background and ground.
    std::string data = "kA2,0,kA6,1,kA7,1,kA17,1,kA22,1;";
    int objects = 0;
    auto const addTile = [&](int x, int y) {
        fmt::format_to(std::back_inserter(data), "1,{},2,{},3,{};", SolidBlock, x, y);
        ++objects;
    };
    for (int x = LeftWall; x <= RightWall; x += TileSize) {
        addTile(x, FloorY);
        addTile(x, CeilingY);
    }
    for (int y = FloorY + TileSize; y < CeilingY; y += TileSize) {
        addTile(LeftWall, y);
        addTile(RightWall, y);
    }
    // The two low steps and the upper middle platform are mirrored about x=330.
    for (int x : {225, 255, 405, 435}) {
        addTile(x, ApproachPlatformY);
    }
    for (int x : {CenterPlatformX - TileSize, CenterPlatformX, CenterPlatformX + TileSize}) {
        addTile(x, CenterPlatformY);
    }
    for (int x : {105, 135, 525, 555}) {
        addTile(x, SidePlatformY);
    }
    for (int x : {180, 480}) {
        // Property 99 enables repeated activation, including across BattleDash rematches.
        fmt::format_to(std::back_inserter(data), "1,{},2,{},3,{},99,1;", YellowJumpOrb, x, FloorY + 65);
        ++objects;
    }
    level->setObjectCount(objects);
    level->m_levelString = ZipUtils::compressString(data, false, 0, 0);
    return level;
}

} // namespace

CCPoint spawnPosition(SpawnSide side) {
    return {side == SpawnSide::Left ? LeftSpawnX : RightSpawnX, SpawnY};
}

std::optional<SpawnSide> arenaSpawn(GJGameLevel* level) {
    auto* value = level ? level->getUserObject(ArenaSpawnKey) : nullptr;
    if (!value) {
        return std::nullopt;
    }
    return static_cast<SpawnSide>(static_cast<CCInteger*>(value)->getValue());
}

std::shared_ptr<MatchClient> arenaMatch(GJGameLevel* level) {
    auto* binding = arenaBinding(level);
    return binding ? binding->match : nullptr;
}

ArenaMap const* arenaMap(GJGameLevel* level) {
    auto* binding = arenaBinding(level);
    return binding ? binding->map.get() : nullptr;
}

CCPoint classicCameraCenter() {
    return {CameraCenterX, CameraCenterY};
}

std::array<ArenaPortal, 2> const& classicArenaPortals() {
    return ArenaPortals;
}

CCScene* makeArenaScene(SpawnSide side, std::shared_ptr<MatchClient> match,
    std::shared_ptr<ArenaMap const> map) {
    auto* level = makeArena(side, std::move(match), std::move(map));
    return level ? PlayLayer::scene(level, false) : nullptr;
}

void addArenaElements(CCNode* parent, int z) {
    auto* elements = CCDrawNode::create();
    parent->addChild(elements, z);
    // The spike is a map prop. The relay resolves HP using the corresponding world-space hit area.
    ccColor4F const danger{1.f, 0.31f, 0.27f, 1.f};
    CCPoint spike[]{{SpikeCenterX - 14.f, SpikeBaseY}, {SpikeCenterX + 14.f, SpikeBaseY},
        {SpikeCenterX, SpikeBaseY + 20.f}};
    elements->drawPolygon(spike, 3, {0.34f, 0.06f, 0.085f, 0.94f}, 1.f, danger);
    if (auto* outline = CCSprite::createWithSpriteFrameName("spike_01_001.png")) {
        outline->setColor({255, 146, 109});
        outline->setScaleY(2.f / 3.f);
        outline->setPosition({SpikeCenterX, SpikeBaseY + 10.f});
        parent->addChild(outline, z);
    }

    for (auto const& portal : ArenaPortals) {
        ccColor4F const tint{portal.color.r / 255.f, portal.color.g / 255.f, portal.color.b / 255.f, 1.f};
        auto const landing = portal.exit - CCPoint{0.f, 13.f};
        auto const direction = portal.entrance.x < CenterPlatformX ? 1.f : -1.f;
        elements->drawSegment(landing + CCPoint{-19.f, 0.f}, landing + CCPoint{19.f, 0.f}, 1.2f, tint);
        for (float offset : {-11.f, 0.f, 11.f}) {
            auto const center = landing + CCPoint{offset, 5.f};
            elements->drawSegment(center + CCPoint{-3.f, -2.f}, center + CCPoint{0.f, 1.f}, 0.7f, tint);
            elements->drawSegment(center + CCPoint{0.f, 1.f}, center + CCPoint{3.f, -2.f}, 0.7f, tint);
        }
        auto* front = CCSprite::createWithSpriteFrameName("portal_14_front_001.png");
        auto* back = CCSprite::createWithSpriteFrameName("portal_14_back_001.png");
        auto const center = portal.entrance + CCPoint{0.f, 10.f};
        if (front && back) {
            for (auto* sprite : {back, front}) {
                sprite->setScale(0.6f);
                sprite->setColor(portal.color);
                sprite->setFlipX(direction < 0.f);
                sprite->setPosition(center);
                parent->addChild(sprite, z);
            }
        } else {
            elements->drawCircle(center, 18.f, tintedAlpha(tint, 0.18f), 1.8f, tint, 32);
        }
    }
}

void addSpawnMarker(CCNode* parent, SpawnSide side, ccColor4F color) {
    auto const position = spawnPosition(side);
    auto* marker = CCDrawNode::create();
    marker->setPosition({position.x, FloorY + WorldYOffset + TileSize / 2.f});
    CCPoint pad[]{{-30.f, -4.f}, {30.f, -4.f}, {30.f, 2.f}, {-30.f, 2.f}};
    marker->drawPolygon(pad, 4, color, 0.f, color);
    parent->addChild(marker);
}

} // namespace battledash
