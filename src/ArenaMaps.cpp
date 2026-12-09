#include "ArenaMaps.hpp"
#include "MatchClient.hpp"

#include <Geode/Geode.hpp>
#include <Geode/cocos/support/zip_support/ZipUtils.h>
#include <Geode/utils/base64.hpp>
#include <Geode/utils/file.hpp>

#include <cmath>

using namespace geode::prelude;

namespace battledash {
namespace {

constexpr char GrandArenaFile[] = "BD-Grand-Arena-v1.transfer.json";
constexpr char Arena67File[] = "BD-Arena-67.transfer.json";
constexpr char Arena91File[] = "BD-Arena-91.transfer.json";
constexpr ccColor4F Cyan{0.18f, 0.9f, 1.f, 1.f};
constexpr ccColor4F Orange{1.f, 0.58f, 0.21f, 1.f};

std::string_view takeField(std::string_view& input, char separator) {
    auto const end = input.find(separator);
    auto const field = input.substr(0, end);
    input.remove_prefix(end == std::string_view::npos ? input.size() : end + 1);
    return field;
}

std::string_view property(std::string_view record, std::string_view key) {
    while (!record.empty()) {
        auto const name = takeField(record, ',');
        auto const value = takeField(record, ',');
        if (key == name) return value;
    }
    return {};
}

Result<CCPoint> readSpawn(matjson::Value const& value) {
    auto coords = value.asArray();
    if (!coords || coords.unwrap().size() != 2) return Err("Invalid arena spawn.");
    auto const& xy = coords.unwrap();
    auto x = xy[0].asDouble();
    auto y = xy[1].asDouble();
    if (!x || !y || !std::isfinite(x.unwrap()) || !std::isfinite(y.unwrap()) ||
        std::abs(x.unwrap()) > 10000.0 || std::abs(y.unwrap()) > 10000.0) return Err("Invalid arena spawn.");
    return Ok(CCPoint{static_cast<float>(x.unwrap()), static_cast<float>(y.unwrap())});
}

} // namespace

char const* arenaMapName(ArenaMapId id) {
    switch (id) {
        case ArenaMapId::GrandArena: return "BD Grand Arena";
        case ArenaMapId::Arena67: return "BD Arena 67";
        case ArenaMapId::Arena91: return "BD Arena 91";
        default: return "BattleDash Arena";
    }
}

Result<ArenaMap> loadBundledArena(ArenaMapId id) {
    auto const* resource = id == ArenaMapId::GrandArena ? GrandArenaFile :
        id == ArenaMapId::Arena67 ? Arena67File : id == ArenaMapId::Arena91 ? Arena91File : nullptr;
    if (!resource) return Err("Unknown bundled arena.");
    auto file = utils::file::readString(Mod::get()->getResourcesDir() / resource);
    if (!file) return Err("Bundled arena resource is missing or unreadable.");
    auto parsed = matjson::parse(file.unwrap());
    if (!parsed) return Err("Invalid bundled arena resource.");
    auto const& data = parsed.unwrap();
    auto spawns = data["spawns"].asArray();
    if (!spawns || spawns.unwrap().size() != 2) return Err("Arena requires two spawns.");
    auto left = readSpawn(spawns.unwrap()[0]);
    auto right = readSpawn(spawns.unwrap()[1]);
    if (!left || !right || left.unwrap() == right.unwrap()) return Err("Arena requires two distinct spawns.");

    auto level = data["source"].asString();
    if (!level || level.unwrap().empty()) return Err("Bundled arena is empty.");
    std::string_view remaining = level.unwrap();
    auto const header = takeField(remaining, ';');
    if (property(header, "kA22") != "1") return Err("Bundled arena must be a Platformer.");

    ArenaMap map;
    map.name = arenaMapName(id);
    map.audioTrack = static_cast<int>(data["audio"].asInt().unwrapOrDefault());
    map.spawn = {left.unwrap(), right.unwrap()};
    map.levelData.reserve(level.unwrap().size());
    map.levelData.append(header).push_back(';');
    while (!remaining.empty()) {
        auto const object = takeField(remaining, ';');
        if (object.empty()) continue;
        if (property(object, "1") == "914") {
            auto const text = utils::base64::decodeString(property(object, "31")).unwrapOrDefault();
            if (text == "BattleDash: Cyan Spawn" || text == "BattleDash: Orange Spawn") continue;
        }
        map.levelData.append(object).push_back(';');
        ++map.objectCount;
    }
    if (!map.objectCount) return Err("Bundled arena contains no objects.");
    return Ok(std::move(map));
}

GJGameLevel* makeBundledLevel(ArenaMap const& map) {
    auto* level = GJGameLevel::create();
    if (!level) return nullptr;
    level->m_levelName = map.name;
    level->m_audioTrack = map.audioTrack;
    level->setObjectCount(map.objectCount);
    level->m_levelString = ZipUtils::compressString(map.levelData, false, 0, 0);
    return level;
}

void drawArenaMapMarkers(CCNode* parent, int z, ArenaMap const& map) {
    auto* overlay = CCDrawNode::create();
    for (std::size_t i = 0; i < map.spawn.size(); ++i) {
        auto const feet = map.spawn[i] - CCPoint{0.f, 15.f};
        overlay->drawSegment(feet - CCPoint{13.f, 0.f}, feet + CCPoint{13.f, 0.f}, 1.4f, i == 0 ? Cyan : Orange);
    }
    parent->addChild(overlay, z);
}

} // namespace battledash
