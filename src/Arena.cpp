#include <Geode/Geode.hpp>
#include <Geode/cocos/support/zip_support/ZipUtils.h>
#include <Geode/cocos/robtop/mouse_dispatcher/CCMouseDispatcher.h>
#include <Geode/binding/PauseLayer.hpp>
#include <Geode/binding/PlatformToolbox.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/CCKeyboardDispatcher.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/modify/PlayerObject.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/ui/Button.hpp>
#include <Geode/ui/NineSlice.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/Scrollbar.hpp>
#include <Geode/ui/ScrollLayer.hpp>
#include <Geode/ui/TextInput.hpp>

#include "ArenaAppearance.hpp"
#include "ArenaHitEffects.hpp"
#include "ArenaMaps.hpp"
#include "EmbeddedRelay.hpp"
#include "RoomBrowser.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <iterator>
#include <memory>
#include <numbers>
#include <optional>
#include <utility>

using namespace geode::prelude;

namespace battledash {
namespace {

constexpr char ArenaSpawnKey[] = "battledash.multiplayer/arena-spawn";
constexpr char ArenaMatchKey[] = "battledash.multiplayer/arena-match";
constexpr int ArenaVersion = BombArenaVersion;
constexpr float MiniCubeScale = 0.6f;
bool openRoomBrowserOnReturn = false;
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
constexpr float PortalSnapDistance = 150.f;
constexpr int SpikeCenterX = CenterPlatformX;
constexpr float SpikeBaseY = FloorY + WorldYOffset + TileSize / 2.f;

struct ArenaPortal {
    CCPoint entrance;
    CCPoint exit;
    ccColor3B color;
};

constexpr std::array ArenaPortals{
    ArenaPortal{{90.f, SpawnY}, {540.f, PortalExitY}, {194, 140, 255}},
    ArenaPortal{{570.f, SpawnY}, {120.f, PortalExitY}, {155, 255, 106}},
};
constexpr ccColor4F LeftColor{0.18f, 0.9f, 1.f, 1.f};
constexpr ccColor4F RightColor{1.f, 0.58f, 0.21f, 1.f};
constexpr ccColor4F Transparent{0.f, 0.f, 0.f, 0.f};

ccColor4F tintedAlpha(ccColor4F color, float alpha) {
    return {color.r * alpha, color.g * alpha, color.b * alpha, alpha};
}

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

std::shared_ptr<MatchClient> arenaMatch(GJGameLevel* level) {
    auto* binding = arenaBinding(level);
    return binding ? binding->match : nullptr;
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

struct ScoreHud {
    static constexpr float TopMargin = 21.f;
    CCNode* board = nullptr;
    CCLabelBMFont* left = nullptr;
    CCLabelBMFont* right = nullptr;
    ArenaScore displayed;

    void init(CCNode* parent, int z, CCSize size) {
        board = CCNode::create();
        board->setPosition({size.width * 0.5f, size.height - TopMargin});
        parent->addChild(board, z);
        auto* panel = CCDrawNode::create();
        CCPoint box[]{{-42.f, -10.f}, {42.f, -10.f}, {42.f, 10.f}, {-42.f, 10.f}};
        panel->drawPolygon(box, 4, {0.035f, 0.075f, 0.15f, 0.95f}, 0.7f, {0.48f, 0.60f, 0.72f, 0.9f});
        board->addChild(panel);

        left = addLabel("0", -23.f, {46, 230, 255});
        addLabel("-", 0.f, {255, 250, 231});
        right = addLabel("0", 23.f, {255, 148, 54});
    }

    CCLabelBMFont* addLabel(char const* text, float x, ccColor3B color) {
        auto* label = CCLabelBMFont::create(text, "bigFont.fnt");
        label->setPosition({x, 0.f});
        label->setScale(0.46f);
        label->setColor(color);
        board->addChild(label);
        return label;
    }

    void update(ArenaScore score, bool visible, CCSize size) {
        board->setPosition({size.width * 0.5f, size.height - TopMargin});
        board->setVisible(visible);
        if (score == displayed) return;
        left->setString(fmt::format("{}", score.left).c_str());
        right->setString(fmt::format("{}", score.right).c_str());
        displayed = score;
    }
};

char const* skillName(ArenaSkill skill) {
    switch (skill) {
        case ArenaSkill::DualSwords: return "Dual Swords";
        case ArenaSkill::MiniCube: return "Mini Cube";
        case ArenaSkill::LongSword: return "Long Sword";
        case ArenaSkill::InvincibleShield: return "Invincible Shield";
        case ArenaSkill::QuadSwords: return "Quad Swords";
        case ArenaSkill::AutoAttack: return "Auto Attack";
        case ArenaSkill::SuperSpeed: return "Super Speed";
        case ArenaSkill::Heal: return "Heal";
        case ArenaSkill::Invisible: return "Invisible";
        default: return "";
    }
}

struct SkillHud {
    CCNode* board = nullptr;
    CCLabelBMFont* countdown = nullptr;
    std::array<CCLabelBMFont*, 2> skills{};
    int displayedCountdown = -1;
    std::array<ArenaSkill, 2> displayedSkills{};
    std::array<int, 2> displayedSeconds{};

    void init(CCNode* parent, int z) {
        board = CCNode::create();
        parent->addChild(board, z);
        auto addLabel = [this](CCPoint position, float scale, ccColor3B color) {
            auto* label = CCLabelBMFont::create("", "bigFont.fnt");
            label->setPosition(position);
            label->setScale(scale);
            label->setColor(color);
            board->addChild(label);
            return label;
        };
        countdown = addLabel({0.f, 0.f}, 0.34f, {255, 250, 231});
        skills[0] = addLabel({-62.f, -15.f}, 0.31f, {46, 230, 255});
        skills[1] = addLabel({62.f, -15.f}, 0.31f, {255, 148, 54});
        board->setVisible(false);
    }

    void update(CCSize size, bool playing, float refresh, std::array<SkillState, 2> const& states) {
        board->setVisible(playing);
        if (!playing) return;
        board->setPosition({size.width * 0.5f, size.height - 39.f});
        auto const seconds = static_cast<int>(std::ceil(refresh));
        if (seconds != displayedCountdown) {
            countdown->setString(fmt::format("Next Skill {}s", seconds).c_str());
            displayedCountdown = seconds;
        }
        for (std::size_t i = 0; i < skills.size(); ++i) {
            auto const remaining = static_cast<int>(std::ceil(states[i].secondsLeft()));
            skills[i]->setVisible(remaining > 0);
            if (remaining > 0 && (remaining != displayedSeconds[i] || states[i].kind != displayedSkills[i])) {
                if (states[i].kind == ArenaSkill::Heal) skills[i]->setString(skillName(states[i].kind));
                else skills[i]->setString(fmt::format("{} {}s", skillName(states[i].kind), remaining).c_str());
                displayedSkills[i] = states[i].kind;
                displayedSeconds[i] = remaining;
            }
        }
    }
};

char const* roomError(RoomPhase phase) {
    switch (phase) {
        case RoomPhase::NoRoom: return "No room. Ask the host to create one.";
        case RoomPhase::Full: return "There is already a two-player room.";
        case RoomPhase::WrongArena: return "Both players need the same arena version.";
        case RoomPhase::Closed: return "Room closed. Press Esc to exit.";
        default: return "Relay unavailable. Check address and UDP port.";
    }
}

char const* matchEndMessage(MatchClient const& match) {
    switch (match.closeReason()) {
        case RoomCloseReason::OpponentLeft: return "The opponent left the match.";
        case RoomCloseReason::OpponentTimedOut: return "The opponent disconnected.";
        case RoomCloseReason::LocalExpired: return "Your connection to the relay expired.";
        default: return match.phase() == RoomPhase::Timeout ? "Lost connection to the relay." : "The room was closed.";
    }
}

CCDrawNode* makeTeamMarker(SpawnSide side) {
    auto* marker = CCDrawNode::create();
    auto const tint = side == SpawnSide::Left ? LeftColor : RightColor;
    marker->drawSegment({-9.f, 0.f}, {9.f, 0.f}, 2.5f, {0.035f, 0.075f, 0.15f, 1.f});
    marker->drawSegment({-9.f, 0.f}, {9.f, 0.f}, 1.4f, tint);
    marker->setVisible(false);
    return marker;
}

void poseTeamMarker(CCDrawNode* marker, CCNode* cube, bool inverted) {
    if (!marker) return;
    bool const visible = cube && cube->isVisible();
    marker->setVisible(visible);
    if (visible) {
        // Put the marker in front of the arena floor even when the Cube is grounded.
        auto const offset = 22.f * std::abs(cube->getScaleY()) * (inverted ? 1.f : -1.f);
        auto const world = cube->getParent()->convertToWorldSpace(cube->getPosition() + CCPoint{0.f, offset});
        marker->setPosition(marker->getParent()->convertToNodeSpace(world));
    }
}

struct EdgePlayerIndicator {
    CCNode* root = nullptr;
    SimplePlayer* icon = nullptr;
    CubeAppearance appearance;

    void update(CCNode* hud, CCNode* cube, CCSize size, SpawnSide side, CubeAppearance const& selected) {
        if (root) root->setVisible(false);
        if (!cube || !cube->isVisible() || !cube->getParent()) return;
        auto const screen = hud->convertToNodeSpace(cube->getParent()->convertToWorldSpace(cube->getPosition()));
        if (screen.x >= 0.f && screen.x <= size.width && screen.y >= 0.f && screen.y <= size.height) return;
        if (!root) {
            root = CCNode::create();
            auto* backing = CCDrawNode::create();
            backing->drawDot({}, 13.f, side == SpawnSide::Left ? LeftColor : RightColor);
            backing->drawDot({}, 11.5f, {0.035f, 0.075f, 0.15f, 0.92f});
            root->addChild(backing);
            icon = SimplePlayer::create(stockCubeIcon(selected.icon));
            icon->setScale(0.58f);
            root->addChild(icon);
            paintAvatar(icon, selected);
            appearance = selected;
            hud->addChild(root, 98);
        }
        if (appearance != selected) {
            paintAvatar(icon, selected);
            appearance = selected;
        }
        CCPoint const center{size.width / 2.f, size.height / 2.f};
        auto const direction = screen - center;
        constexpr float margin = 16.f;
        auto const boundary = [](float span, float delta) {
            return delta == 0.f ? 1.f : span / std::abs(delta);
        };
        float const horizontal = boundary(center.x - margin, direction.x);
        float const vertical = boundary(center.y - (direction.y > 0.f ? 55.f : 25.f), direction.y);
        root->setPosition(center + direction * std::min(horizontal, vertical));
        root->setVisible(true);
    }
};

struct RainbowTrail {
    struct Mark {
        CCPoint position;
        float at;
    };
    CCDrawNode* node = nullptr;
    SimplePlayer* shine = nullptr;
    std::uint32_t shineIcon = 0;
    std::array<Mark, 24> marks{};
    std::size_t count = 0;
    float time = 0.f;

    void init(CCNode* parent, int z) {
        node = CCDrawNode::create();
        parent->addChild(node, z);
    }

    void clear() {
        count = 0;
        time = 0.f;
        if (node) node->clear();
        if (shine) shine->setVisible(false);
    }

    void update(CCNode* avatar, CubeAppearance const& appearance, bool active, float dt) {
        if (!node) return;
        if (!active || !avatar || !avatar->isVisible()) {
            clear();
            return;
        }
        constexpr float lifetime = 0.26f;
        static constexpr std::array<ccColor4F, 6> colors{{
            {1.f, 0.22f, 0.33f, 1.f}, {1.f, 0.54f, 0.10f, 1.f}, {1.f, 0.89f, 0.22f, 1.f},
            {0.27f, 0.93f, 0.51f, 1.f}, {0.24f, 0.72f, 1.f, 1.f}, {0.73f, 0.35f, 1.f, 1.f},
        }};
        time += std::max(dt, 0.f);
        auto const current = avatar->getPosition();
        if (count && (current - marks[count - 1].position).getLength() > PortalSnapDistance) clear();
        if (!shine) {
            shine = SimplePlayer::create(stockCubeIcon(appearance.icon));
            if (shine) node->getParent()->addChild(shine, avatar->getZOrder() + 1);
        }
        if (shine) {
            if (shineIcon != appearance.icon) {
                shine->updatePlayerFrame(stockCubeIcon(appearance.icon), IconType::Cube);
                shine->setGlowOutline({255, 255, 255});
                shineIcon = appearance.icon;
            }
            float const hue = std::fmod(time * 9.f, static_cast<float>(colors.size()));
            auto const index = static_cast<std::size_t>(hue);
            float const mix = hue - index;
            auto const tint = [&](std::size_t offset) {
                auto const& from = colors[(index + offset) % colors.size()];
                auto const& to = colors[(index + offset + 1) % colors.size()];
                auto const channel = [mix](float a, float b) { return static_cast<GLubyte>(std::lerp(a, b, mix) * 255.f); };
                return ccColor3B{channel(from.r, to.r), channel(from.g, to.g), channel(from.b, to.b)};
            };
            shine->setPosition(current);
            shine->setRotation(avatar->getRotation());
            shine->setScaleX(avatar->getScaleX());
            shine->setScaleY(avatar->getScaleY());
            shine->setColors(tint(0), tint(2));
            shine->setOpacity(static_cast<GLubyte>(172.f + 50.f * std::sin(time * 22.f)));
            shine->setVisible(true);
        }
        if (!count || (current - marks[count - 1].position).getLengthSq() >= 4.f) {
            if (count == marks.size()) {
                std::move(marks.begin() + 1, marks.end(), marks.begin());
                --count;
            }
            marks[count++] = {current, time};
        }
        node->clear();
        for (std::size_t i = 1; i < count; ++i) {
            auto const& start = marks[i - 1];
            auto const& end = marks[i];
            float const opacity = 1.f - (time - start.at) / lifetime;
            if (opacity <= 0.f) continue;
            auto const delta = end.position - start.position;
            CCPoint const normal = CCPoint{-delta.y, delta.x} * (1.f / delta.getLength());
            for (std::size_t lane = 0; lane < colors.size(); ++lane) {
                auto color = colors[lane];
                color.a = opacity * 0.75f;
                auto const offset = normal * ((static_cast<float>(lane) - 2.5f) * 2.f);
                node->drawSegment(start.position + offset, end.position + offset, 1.05f, color);
            }
        }
    }
};

constexpr float SwordPommelCenter = 22.f;
constexpr float SwordPommelRadius = 2.f;
constexpr float SwordHiltEdge = SwordPommelCenter - SwordPommelRadius;
constexpr float SwordBladeBase = 32.f;
constexpr float SwordBladeTip = 57.f;
constexpr float LongSwordBladeScale = 2.5f;
constexpr float SwordTrailLifetime = 0.12f;
constexpr std::array SwordSkinNames{"Default", "Diamond", "Ember", "Moonsteel", "Solar", "Void"};
constexpr std::string_view SwordSkinSaveKey = "sword-skin";

SwordSkin savedSwordSkin() {
    auto const value = Mod::get()->getSavedValue<double>(SwordSkinSaveKey);
    if (value >= 0. && value <= static_cast<unsigned>(SwordSkin::Void) && value == std::trunc(value)) {
        return static_cast<SwordSkin>(static_cast<unsigned>(value));
    }
    return SwordSkin::Default;
}

void drawSword(CCDrawNode* sword, bool extended) {
    auto const bladeX = [extended](float x) { return SwordBladeBase + (x - SwordBladeBase) * (extended ? LongSwordBladeScale : 1.f); };
    ccColor4F const outline{0.13f, 0.21f, 0.32f, 1.f};
    ccColor4F const gold{1.f, 0.73f, 0.30f, 1.f};
    CCPoint blade[]{{SwordBladeBase, -3.f}, {bladeX(50.f), -3.f}, {bladeX(SwordBladeTip), 0.f},
        {bladeX(50.f), 3.f}, {SwordBladeBase, 3.f}};
    sword->clear();
    sword->drawPolygon(blade, 5, {0.69f, 0.88f, 1.f, 1.f}, 0.8f, outline);
    sword->drawSegment({bladeX(34.f), 1.f}, {bladeX(50.f), 1.f}, 0.6f, {0.96f, 0.99f, 1.f, 1.f});
    sword->drawSegment({SwordPommelCenter, 0.f}, {32.f, 0.f}, 1.8f, outline);
    sword->drawSegment({31.f, -5.f}, {31.f, 5.f}, 1.6f, gold);
    sword->drawDot({SwordPommelCenter, 0.f}, SwordPommelRadius, gold);
}

struct SwordEffectStyle {
    SwordSkin skin;
    ccColor4F edge;
    ccColor4F core;
};

SwordEffectStyle const* swordEffectStyle(SwordSkin skin) {
    static constexpr SwordEffectStyle diamond{SwordSkin::Diamond, {0.12f, 0.50f, 1.f, 1.f}, {0.57f, 0.86f, 1.f, 1.f}};
    static constexpr SwordEffectStyle ember{SwordSkin::Ember, {1.f, 0.34f, 0.09f, 1.f}, {1.f, 0.79f, 0.37f, 1.f}};
    static constexpr SwordEffectStyle moonsteel{SwordSkin::Moonsteel, {0.37f, 0.57f, 0.93f, 1.f}, {0.86f, 0.93f, 1.f, 1.f}};
    static constexpr SwordEffectStyle solar{SwordSkin::Solar, {1.f, 0.65f, 0.14f, 1.f}, {1.f, 0.96f, 0.71f, 1.f}};
    static constexpr SwordEffectStyle voidStyle{SwordSkin::Void, {0.54f, 0.29f, 0.92f, 1.f}, {0.82f, 0.65f, 1.f, 1.f}};
    switch (skin) {
        case SwordSkin::Diamond: return &diamond;
        case SwordSkin::Ember: return &ember;
        case SwordSkin::Moonsteel: return &moonsteel;
        case SwordSkin::Solar: return &solar;
        case SwordSkin::Void: return &voidStyle;
        default: return nullptr;
    }
}

void drawSwordMote(CCDrawNode& node, SwordSkin skin, CCPoint p, float size, ccColor4F color, bool bright) {
    if (skin == SwordSkin::Ember) {
        node.drawSegment(p - CCPoint{size, size * 0.4f}, p + CCPoint{size, size * 0.4f}, size * 0.36f, color);
    } else if (skin == SwordSkin::Moonsteel) {
        CCPoint const low = p + CCPoint{size * 0.45f, -size};
        CCPoint const high = p + CCPoint{size * 0.45f, size};
        CCPoint const base = p + CCPoint{-size * 0.55f, 0.f};
        float const width = size * 0.24f;
        node.drawSegment(low, base, width, color);
        node.drawSegment(base, high, width, color);
    } else if (skin == SwordSkin::Solar && !bright) {
        node.drawDot(p, size * 0.60f, color);
    } else {
        float const skew = skin == SwordSkin::Void ? size * 0.65f : 0.f;
        float const height = size * (skin == SwordSkin::Diamond ? 1.32f : 0.72f);
        CCPoint points[]{{p.x - size, p.y}, {p.x + skew, p.y - height},
            {p.x + size, p.y}, {p.x - skew, p.y + height}};
        node.drawPolygon(points, 4, color, 0.f, color);
    }
}

struct SwordVisual {
    CCNode* root = nullptr;
    CCDrawNode* defaultArt = nullptr;
    CCSprite* hilt = nullptr;
    CCSprite* blade = nullptr;
    CCDrawNode* motes = nullptr;
    SwordSkin skin = SwordSkin::Default;
    bool extended = false;
    float bladeScale = 1.f;
    float moteTime = 0.f;

    void init(CCNode* parent, int z) {
        root = CCNode::create();
        defaultArt = CCDrawNode::create();
        drawSword(defaultArt, false);
        root->addChild(defaultArt);
        parent->addChild(root, z);
    }

    void update(SwordSkin selected, SpawnSide side, bool longSword = false) {
        if (skin == selected && extended == longSword) return;
        if (skin != selected) {
            clearMotes();
            if (hilt) hilt->removeFromParent();
            if (blade) blade->removeFromParent();
            hilt = blade = nullptr;
            skin = selected;
            if (skin != SwordSkin::Default) loadSprites(side);
            defaultArt->setVisible(!blade);
        }
        extended = longSword;
        if (blade) blade->setScaleX(bladeScale * (extended ? LongSwordBladeScale : 1.f));
        else drawSword(defaultArt, extended);
    }

    float tip() const {
        return extended ? SwordBladeBase + LongSwordBladeScale * (SwordBladeTip - SwordBladeBase) : SwordBladeTip;
    }

    void clearMotes() {
        moteTime = 0.f;
        if (motes) motes->clear();
    }

    void updateMotes(SpawnSide side, int bladeIndex, int bladeCount, float dt) {
        auto const* style = blade ? swordEffectStyle(skin) : nullptr;
        if (!style) return;
        if (!motes) {
            motes = CCDrawNode::create();
            if (!motes) return;
            root->addChild(motes, 1);
        }
        motes->clear();
        moteTime = std::fmod(moteTime + std::clamp(dt, 0.f, 0.1f), 9.f);
        int const count = bladeCount == 1 ? 7 : bladeCount == 2 ? 4 : 3;
        float const hand = side == SpawnSide::Left ? 1.f : -1.f;
        float const span = tip() - SwordBladeBase;
        for (int i = 0; i < count; ++i) {
            float const phase = moteTime / 0.75f + i * 0.382f + bladeIndex * 0.217f + (hand < 0.f ? 0.18f : 0.f);
            int const cycle = static_cast<int>(phase);
            float const age = phase - cycle;
            float const seed = ((i * 7 + cycle * 5 + bladeIndex * 3) % 12) / 11.f;
            float const flank = i % 2 == 0 ? hand : -hand;
            bool const bright = i % 3 == 0;
            float along;
            float across;
            switch (skin) {
                case SwordSkin::Diamond:
                    along = 0.19f + 0.70f * seed + age * 0.12f;
                    across = flank * (3.3f + age * (3.8f + seed * 4.f));
                    break;
                case SwordSkin::Ember:
                    along = 0.22f + 0.72f * seed + age * 0.17f;
                    across = flank * (3.8f + age * (4.8f + seed * 3.f));
                    break;
                case SwordSkin::Moonsteel:
                    along = 0.14f + 0.26f * seed + age * 0.58f;
                    across = flank * (4.1f + (4.f + seed * 2.f) * std::sin(age * std::numbers::pi_v<float>));
                    break;
                case SwordSkin::Solar:
                    along = 0.15f + 0.33f * seed + age * 0.55f;
                    across = flank * (4.5f + 2.4f * std::sin(age * std::numbers::pi_v<float>));
                    break;
                case SwordSkin::Void:
                    along = 0.50f + 0.28f * seed + age * 0.25f;
                    across = flank * (10.f - age * 5.8f);
                    break;
                default: return;
            }
            auto color = bright ? style->core : style->edge;
            color.a = (bright ? 0.84f : 0.63f) * std::min(age * 6.f, 1.f) * (1.f - age);
            auto const size = (0.82f + seed * 0.75f) * (bright ? 1.2f : 1.f);
            drawSwordMote(*motes, skin, {SwordBladeBase + span * along, across}, size, color, bright);
        }
    }

    void loadSprites(SpawnSide side) {
        std::array const textures{"battledash-sword-diamond.png"_spr, "battledash-sword-ember.png"_spr,
            "battledash-sword-moonsteel.png"_spr, "battledash-sword-solar.png"_spr, "battledash-sword-void.png"_spr};
        auto const* file = textures[static_cast<unsigned>(skin) - 1];
        hilt = CCSprite::create(file);
        if (!hilt) {
            log::warn("BattleDash could not load sword texture {}", file);
            return;
        }
        auto const size = hilt->getContentSize();
        // This boundary matches the PNG split even when Cocos changes the texture's point scale.
        auto const hiltWidth = size.width * (48.f / 148.f);
        auto const bladeWidth = size.width - hiltWidth;
        auto* texture = hilt->getTexture();
        texture->setAliasTexParameters();
        blade = CCSprite::createWithTexture(texture, {hiltWidth, 0.f, bladeWidth, size.height});
        if (!blade) {
            hilt = nullptr;
            return;
        }
        hilt->setTextureRect({0.f, 0.f, hiltWidth, size.height});
        hilt->setAnchorPoint({0.f, 0.5f});
        blade->setAnchorPoint({0.f, 0.5f});
        hilt->setPositionX(SwordHiltEdge);
        blade->setPositionX(SwordBladeBase);
        hilt->setScaleX((SwordBladeBase - SwordHiltEdge) / hiltWidth);
        bladeScale = (SwordBladeTip - SwordBladeBase) / bladeWidth;
        // The right seat already rotates the sword 180 degrees. Reflect the art
        // across its local blade axis so the resting sword is mirrored horizontally.
        auto const heightScale = (side == SpawnSide::Right ? -16.f : 16.f) / size.height;
        hilt->setScaleY(heightScale);
        blade->setScaleY(heightScale);
        root->addChild(hilt);
        root->addChild(blade);
    }
};

struct SwordTrail {
    struct Pose {
        CCPoint center;
        float rotation;
        double time;

        CCPoint point(float radius, float offset = 0.f) const {
            float const radians = -rotation * std::numbers::pi_v<float> / 180.f;
            float const x = std::cos(radians);
            float const y = std::sin(radians);
            return center + CCPoint{x * radius - y * offset, y * radius + x * offset};
        }
    };

    std::array<Pose, 16> poses{};
    std::size_t size = 0;
    float previousProgress = 1.f;
    bool wasAutomatic = false;

    void clear() {
        size = 0;
        previousProgress = 1.f;
        wasAutomatic = false;
    }

    void addPose(Pose pose) {
        if (size == poses.size()) {
            std::move(poses.begin() + 1, poses.end(), poses.begin());
            --size;
        }
        poses[size++] = pose;
    }

    void drawBand(CCDrawNode& node, Pose const& from, Pose const& to, float radius, float offset,
        float fromWidth, float toWidth, ccColor4F color) const {
        CCPoint points[]{from.point(radius - fromWidth, offset), from.point(radius + fromWidth, offset),
            to.point(radius + toWidth, offset), to.point(radius - toWidth, offset)};
        if ((points[1] - points[0]).cross(points[2] - points[0]) < 0.f) std::reverse(std::begin(points), std::end(points));
        node.drawPolygon(points, 4, color, 0.f, color);
    }

    void drawSweep(CCDrawNode& node, SwordEffectStyle const& style, Pose const& from, Pose const& to,
        double now, float tip, float hand, float opacity) const {
        auto const age = [now](Pose const& pose) {
            return std::clamp(static_cast<float>(now - pose.time) / SwordTrailLifetime, 0.f, 1.f);
        };
        float const fromFade = 1.f - age(from);
        float const toFade = 1.f - age(to);
        auto edge = style.edge;
        auto core = style.core;
        edge.a = (fromFade + toFade) * 0.25f * opacity;
        core.a = edge.a * 1.18f;
        float const span = tip - SwordBladeBase;
        float const outer = tip - span * 0.07f;
        auto const band = [&](float radius, float offset, float width, ccColor4F color) {
            drawBand(node, from, to, radius, offset, width * fromFade, width * toFade, color);
        };
        switch (style.skin) {
            case SwordSkin::Diamond:
                band(outer - 1.6f, 0.f, 2.9f, edge);
                band(outer, 0.f, 0.8f, core);
                band(outer - span * 0.28f, 0.f, 0.65f, edge);
                break;
            case SwordSkin::Ember:
                band(outer - 2.f, 0.f, 3.8f, edge);
                band(outer - 0.7f, 0.f, 1.05f, core);
                break;
            case SwordSkin::Moonsteel:
                band(outer - 3.f, 0.f, 5.2f, edge);
                band(outer + 0.7f, 0.f, 1.15f, core);
                break;
            case SwordSkin::Solar:
                band(outer - 2.5f, 0.f, 4.6f, edge);
                band(outer, 0.f, 1.4f, core);
                break;
            case SwordSkin::Void:
                band(outer, hand * 4.2f, 1.9f, edge);
                band(outer - span * 0.18f, -hand * 4.2f, 1.3f, core);
                break;
            default: break;
        }
    }

    void update(CCDrawNode& node, SwordEffectStyle const& style, Pose const& current, float progress,
        bool automatic, float tip, float hand, int bladeCount) {
        bool const swinging = progress < 1.f;
        bool const ending = !swinging && !wasAutomatic && previousProgress > 0.7f && previousProgress < 1.f;
        if (swinging && !automatic && (wasAutomatic || progress + 0.5f < previousProgress)) size = 0;
        previousProgress = progress;
        wasAutomatic = automatic;

        auto oldest = poses.begin();
        auto end = oldest + size;
        while (oldest != end && current.time - oldest->time >= SwordTrailLifetime) ++oldest;
        if (oldest != poses.begin()) {
            size = static_cast<std::size_t>(std::move(oldest, end, poses.begin()) - poses.begin());
        }

        bool extend = false;
        if (swinging || ending) {
            if (size) {
                auto const turn = std::remainder(current.rotation - poses[size - 1].rotation, 360.f);
                extend = -hand * turn > 0.4f;
                if (std::abs(turn) > 100.f) size = 0;
            }
            if (!size || (extend && current.time - poses[size - 1].time >= 1.0 / 100.0)) {
                addPose(current);
                extend = false;
            }
        }

        float const opacity = bladeCount == 1 ? 1.f : bladeCount == 2 ? 0.8f : 0.62f;
        for (std::size_t i = 1; i < size; ++i) {
            drawSweep(node, style, poses[i - 1], poses[i], current.time, tip, hand, opacity);
        }
        if (extend && size) drawSweep(node, style, poses[size - 1], current, current.time, tip, hand, opacity);

        for (std::size_t i = 0; i < size; ++i) {
            auto const& pose = poses[i];
            int const step = static_cast<int>(std::floor(pose.rotation / 11.f));
            if (step % (bladeCount == 1 ? 2 : 3) != 0) continue;
            float const age = static_cast<float>(current.time - pose.time) / SwordTrailLifetime;
            float const flank = step % 4 == 0 ? hand : -hand;
            auto color = style.core;
            color.a = 0.77f * (1.f - age) * opacity;
            auto const p = pose.point(tip - 4.f + age * 5.f, flank * (3.f + age * 6.f));
            float const radius = 1.6f - age * 0.65f;
            if (style.skin == SwordSkin::Solar) {
                node.drawSegment(p - CCPoint{radius, 0.f}, p + CCPoint{radius, 0.f}, 0.33f, color);
                node.drawSegment(p - CCPoint{0.f, radius * 1.25f}, p + CCPoint{0.f, radius * 1.25f}, 0.33f, color);
            } else drawSwordMote(node, style.skin, p, radius, color, true);
        }
    }
};

struct SwordView {
    std::array<SwordVisual, 4> blades{};
    std::array<SwordTrail, 4> trails{};
    CCDrawNode* trailLayer = nullptr;
    double effectTime = 0.0;
    int previousBladeCount = 0;

    void init(CCNode* parent, int z) {
        trailLayer = CCDrawNode::create();
        if (trailLayer) parent->addChild(trailLayer, z);
        for (auto& blade : blades) {
            blade.init(parent, z);
            blade.root->setVisible(false);
        }
    }

    void clearEffects() {
        if (trailLayer) trailLayer->clear();
        for (auto& trail : trails) trail.clear();
        for (auto& blade : blades) blade.clearMotes();
    }

    void update(CCNode* avatar, SpawnSide side, float swing, ArenaSkill skill, SwordSkin skin,
        float dt, bool showEffects, bool showSweep) {
        if (!blades.front().root) return;
        int const count = skill == ArenaSkill::QuadSwords ? 4 : skill == ArenaSkill::DualSwords ? 2 : 1;
        bool const visible = avatar && avatar->isVisible();
        auto const hand = side == SpawnSide::Left ? 1.f : -1.f;
        auto const rotation = hand > 0.f ? -360.f * swing : 180.f + 360.f * swing;
        auto const* style = showEffects ? swordEffectStyle(skin) : nullptr;
        effectTime += std::max(dt, 0.f);
        if (trailLayer) trailLayer->clear();
        if (count != previousBladeCount) {
            for (auto& trail : trails) trail.clear();
            previousBladeCount = count;
        }
        for (int i = 0; i < 4; ++i) {
            auto& blade = blades[i];
            auto& trail = trails[i];
            bool const wasVisible = blade.root->isVisible();
            blade.root->setVisible(visible && i < count);
            if (!blade.root->isVisible()) {
                if (wasVisible) blade.clearMotes();
                trail.clear();
                continue;
            }
            bool const extended = skill == ArenaSkill::LongSword;
            if (blade.skin != skin || blade.extended != extended) trail.clear();
            blade.update(skin, side, extended);
            auto const center = avatar->getPosition();
            auto const angle = rotation - i * 360.f / count;
            blade.root->setPosition(center);
            blade.root->setRotation(angle);
            if (style && blade.blade) blade.updateMotes(side, i, count, dt);
            else blade.clearMotes();
            if (style && blade.blade && showSweep && trailLayer) {
                trail.update(*trailLayer, *style, {center, angle, effectTime}, swing,
                    skill == ArenaSkill::AutoAttack, blade.tip(), hand, count);
            } else trail.clear();
        }
    }
};

struct MiniCubeForm {
    void update(PlayerObject* player, bool mini) {
        // Native scale controls movement, jump physics and map collision as well as visuals.
        if (player && (player->m_vehicleSize < 1.f) != mini) {
            player->togglePlayerScale(mini, true);
        }
    }
};

// Rasterize the stock ring particle on a square grid once for both fighters.
CCSpriteFrame* makeShieldFrame(bool impactArc) {
    auto* pixel = CCSprite::create("square.png");
    auto* canvas = CCRenderTexture::create(64, 64);
    if (!pixel || !canvas) return nullptr;
    constexpr float step = 2.5f;
    pixel->setScale(step / pixel->getContentSize().width);
    canvas->beginWithClear(0.f, 0.f, 0.f, 0.f);
    for (int y = -10; y <= 10; ++y) {
        for (int x = -10; x <= 10; ++x) {
            float const distance = std::hypot(float(x), float(y));
            if (distance < 8.5f || distance > 10.f || (impactArc && x < std::abs(y))) continue;
            pixel->setPosition({32.f + step * x, 32.f + step * y});
            pixel->setOpacity(distance < 9.1f ? 140 : 255);
            pixel->visit();
        }
    }
    canvas->end();
    auto* image = canvas->getSprite();
    image->getTexture()->setAliasTexParameters();
    return CCSpriteFrame::createWithTexture(image->getTexture(), image->getTextureRect());
}

struct ShieldView {
    CCNode* root = nullptr;
    CCSprite* shell = nullptr;
    CCSprite* pulse = nullptr;
    CCNode* impacts = nullptr;
    Ref<CCSpriteFrame> arc;
    ccColor3B team{};

    void init(CCNode* parent, int z, SpawnSide side, CCSpriteFrame* ring, CCSpriteFrame* arcFrame) {
        if (!ring || !arcFrame) return;
        arc = arcFrame;
        root = CCNode::create();
        parent->addChild(root, z);
        team = side == SpawnSide::Left ? ccColor3B{55, 231, 255} : ccColor3B{255, 152, 58};
        shell = CCSprite::createWithSpriteFrame(ring);
        shell->setColor(team);
        root->addChild(shell);
        pulse = CCSprite::createWithSpriteFrame(ring);
        root->addChild(pulse);
        impacts = CCNode::create();
        root->addChild(impacts);
        root->setVisible(false);
    }

    void update(CCNode* avatar, FighterState const& fighter, bool playing, bool invincible) {
        if (!root) return;
        bool const visible = playing && fighter.health && avatar && avatar->isVisible();
        root->setVisible(visible);
        if (!visible) {
            if (impacts->getChildrenCount()) impacts->removeAllChildrenWithCleanup(true);
            return;
        }
        root->setPosition(avatar->getPosition());
        float const left = invincible ? fighter.skill.secondsLeft() : fighter.shieldSecondsLeft();
        shell->setVisible(left > 0.f);
        pulse->setVisible(left > 0.f);
        if (left <= 0.f) return;
        float const duration = (invincible ? InvincibleShieldDurationMs : ShieldDurationMs) / 1000.f;
        float const age = std::max(0.f, duration - left);
        float const opening = std::min(1.f, age / 0.14f);
        float const fade = std::min(1.f, left / 0.12f);
        shell->setScale(std::lerp(0.54f, 1.f, opening));
        shell->setOpacity(static_cast<GLubyte>(225.f * fade));
        float const phase = std::fmod(age, 0.62f) / 0.62f;
        pulse->setColor(invincible ? ccColor3B{255, 219, 94} : team);
        pulse->setScale(shell->getScale() * (1.05f + phase * 0.24f));
        pulse->setOpacity(static_cast<GLubyte>((invincible ? 245.f : 138.f) * (1.f - phase) * fade));
    }

    void block(CombatHit const& hit) {
        if (!root || !root->isVisible()) return;
        auto const offset = CCPoint{hit.x, hit.y} - root->getPosition();
        auto* flash = CCSprite::createWithSpriteFrame(arc);
        flash->setColor({255, 248, 200});
        flash->setRotation(-std::atan2(offset.y, offset.x) * 180.f / std::numbers::pi_v<float>);
        impacts->addChild(flash, 1);
        flash->runAction(CCSequence::create(CCFadeOut::create(0.20f), CCRemoveSelf::create(), nullptr));
        auto* wave = CCSprite::createWithSpriteFrame(shell->displayFrame());
        wave->setColor(team);
        impacts->addChild(wave);
        auto* spread = CCSpawn::createWithTwoActions(CCScaleTo::create(0.32f, 1.68f), CCFadeOut::create(0.32f));
        wave->runAction(CCSequence::create(spread, CCRemoveSelf::create(), nullptr));
    }
};

CCSprite* heartHalf(CCSprite* heart, int side) {
    auto rect = heart->getTextureRect();
    bool const rotated = heart->isTextureRectRotated();
    rect.size.width *= 0.5f;
    if (rotated) rect.origin.y += side * rect.size.width;
    else rect.origin.x += side * rect.size.width;
    auto* half = CCSprite::createWithTexture(heart->getTexture());
    half->setTextureRect(rect, rotated, rect.size);
    half->setScale(heart->getScale());
    half->setColor(heart->getColor());
    float const sign = side == 0 ? -1.f : 1.f;
    half->setPosition(heart->getPosition() + CCPoint{sign * rect.size.width * half->getScale() * 0.5f, 0.f});
    return half;
}

void breakHeart(CCSprite* heart, CCNode* fragments, int remaining, int previous) {
    for (int i = remaining; i < previous; ++i) {
        auto* shard = heartHalf(heart, i);
        float const sign = i == 0 ? -1.f : 1.f;
        fragments->addChild(shard);
        auto* flight = CCSpawn::create(CCJumpBy::create(0.32f, {sign * 6.f, -7.f}, 5.f, 1),
            CCRotateBy::create(0.32f, sign * 42.f), CCFadeOut::create(0.32f), nullptr);
        shard->runAction(CCSequence::create(flight, CCRemoveSelf::create(), nullptr));
    }
}

struct FighterHud {
    CCNode* root = nullptr;
    SimplePlayer* icon = nullptr;
    CCLabelBMFont* network = nullptr;
    CCDrawNode* shield = nullptr;
    int shieldSteps = -1;
    std::array<CCSprite*, MaxHealth> hearts{};
    std::array<CCSprite*, MaxHealth> halfHearts{};
    CCNode* fragments = nullptr;
    std::optional<std::uint32_t> displayedHealth;
    std::uint32_t displayedLife = 0;
    CubeAppearance appearance;
    NetworkLink displayedNetwork;

    void init(CCNode* parent, SpawnSide side, CubeAppearance const& avatar) {
        bool const left = side == SpawnSide::Left;
        float const sign = left ? 1.f : -1.f;
        ccColor4F const color = left ? LeftColor : RightColor;
        ccColor4F const background{0.035f, 0.075f, 0.15f, 0.92f};
        root = CCNode::create();
        parent->addChild(root, 99);
        auto* backing = CCDrawNode::create();
        float const start = left ? -13.f : -111.f;
        float const end = left ? 111.f : 13.f;
        CCPoint panel[]{{start, -14.f}, {end, -14.f}, {end, 14.f}, {start, 14.f}};
        backing->drawPolygon(panel, 4, background, 0.7f, color);
        root->addChild(backing);
        CCPoint networkPanel[]{{start, -16.f}, {end, -16.f}, {end, -31.f}, {start, -31.f}};
        backing->drawPolygon(networkPanel, 4, background, 0.5f, color);
        network = CCLabelBMFont::create("-- ms  Unknown", "bigFont.fnt");
        network->setPosition({(start + end) * 0.5f, -23.5f});
        network->setScale(0.29f);
        network->setColor({200, 209, 221});
        root->addChild(network);
        icon = SimplePlayer::create(stockCubeIcon(avatar.icon));
        icon->setScale(0.64f);
        root->addChild(icon);
        appearance = avatar;
        paintAvatar(icon, avatar);
        fragments = CCNode::create();
        root->addChild(fragments, 1);
        for (std::size_t i = 0; i < hearts.size(); ++i) {
            auto* heart = CCSprite::createWithSpriteFrameName("d_heart01_001.png");
            heart->setScale(18.f / heart->getContentSize().width);
            heart->setColor({255, 78, 100});
            heart->setPosition({sign * (28.f + 23.f * i), 0.f});
            root->addChild(heart);
            hearts[i] = heart;
            halfHearts[i] = heartHalf(heart, 0);
            root->addChild(halfHearts[i]);
            halfHearts[i]->setVisible(false);
        }
    }

    void update(CCNode* parent, SpawnSide side, CCSize size, CubeAppearance const& avatar, FighterState const& fighter) {
        if (!root) init(parent, side, avatar);
        root->setPosition({side == SpawnSide::Left ? 25.f : size.width - 25.f, size.height - 23.f});
        if (appearance != avatar) {
            paintAvatar(icon, avatar);
            appearance = avatar;
        }
        if (displayedHealth == fighter.health && displayedLife == fighter.life) return;
        bool const sameLife = displayedHealth.has_value() && displayedLife == fighter.life;
        if (!sameLife || fighter.health > *displayedHealth) fragments->removeAllChildrenWithCleanup(true);
        for (std::size_t i = 0; i < hearts.size(); ++i) {
            auto const halves = [i](std::uint32_t health) {
                return std::clamp(static_cast<int>(health) - static_cast<int>(2 * i), 0, 2);
            };
            int const remaining = halves(fighter.health);
            if (sameLife) breakHeart(hearts[i], fragments, remaining, halves(*displayedHealth));
            hearts[i]->setVisible(remaining == 2);
            halfHearts[i]->setVisible(remaining == 1);
        }
        displayedHealth = fighter.health;
        displayedLife = fighter.life;
    }

    void updateShield(SpawnSide side, float progress, bool visible) {
        if (!root) return;
        if (!visible) {
            if (shield) shield->setVisible(false);
            return;
        }
        if (!shield) {
            shield = CCDrawNode::create();
            shield->setPosition({side == SpawnSide::Left ? 125.f : -125.f, 0.f});
            root->addChild(shield);
        }
        shield->setVisible(true);
        constexpr int steps = 32;
        int const filled = progress >= 1.f ? steps : static_cast<int>(progress * steps);
        if (filled == shieldSteps) return;
        shieldSteps = filled;
        auto const team = side == SpawnSide::Left ? LeftColor : RightColor;
        ccColor4F const background{0.035f, 0.075f, 0.15f, 0.95f};
        ccColor4F const track{0.28f, 0.35f, 0.45f, 1.f};
        CCPoint shape[]{{-4.6f, 3.9f}, {-4.f, -1.8f}, {0.f, -5.6f}, {4.f, -1.8f}, {4.6f, 3.9f}};

        shield->clear();
        shield->drawCircle({0.f, 0.f}, 10.2f, background, 0.65f, track, steps);
        bool const ready = filled == steps;
        shield->drawPolygon(shape, 5, ready ? team : ccColor4F{0.17f, 0.22f, 0.3f, 1.f},
            0.55f, ready ? ccColor4F{0.92f, 1.f, 0.99f, 1.f} : track);
        if (ready) {
            shield->drawCircle({0.f, 0.f}, 10.2f, Transparent, 0.95f, team, steps);
            return;
        }

        CCPoint last{0.f, 10.2f};
        for (int i = 1; i <= filled; ++i) {
            float const angle = 2.f * std::numbers::pi_v<float> * i / steps;
            CCPoint const next{10.2f * std::sin(angle), 10.2f * std::cos(angle)};
            shield->drawSegment(last, next, 0.75f, team);
            last = next;
        }
    }

    void updateNetwork(NetworkLink link) {
        if (!network || displayedNetwork == link) return;
        displayedNetwork = link;
        char const* status = "Unknown";
        ccColor3B color{200, 209, 221};
        switch (link.status) {
            case LinkStatus::Connected:
                status = "Connected";
                color = {157, 255, 144};
                break;
            case LinkStatus::Unstable:
                status = "Unstable";
                color = {255, 214, 110};
                break;
            case LinkStatus::Disconnected:
                status = "Disconnected";
                color = {255, 132, 115};
                break;
            case LinkStatus::Unknown:
                break;
        }
        auto const text = link.rttMs ? fmt::format("{} ms  {}", link.rttMs, status) : fmt::format("-- ms  {}", status);
        network->setString(text.c_str());
        network->setColor(color);
    }
};

CCNode* makeEquippedSkillIcon(LobbySkill skill, float size) {
    if (skill == LobbySkill::Bomb) {
        auto* bomb = CCDrawNode::create();
        bomb->drawDot({}, size * 0.41f, {0.82f, 0.85f, 0.98f, 1.f});
        bomb->drawDot({}, size * 0.34f, {0.13f, 0.16f, 0.25f, 1.f});
        bomb->drawDot({-size * 0.11f, size * 0.13f}, size * 0.07f, {0.60f, 0.69f, 0.90f, 1.f});
        bomb->drawSegment({size * 0.18f, size * 0.29f}, {size * 0.35f, size * 0.45f}, size * 0.06f,
            {1.f, 0.67f, 0.20f, 1.f});
        bomb->drawDot({size * 0.38f, size * 0.48f}, size * 0.10f, {1.f, 0.91f, 0.43f, 1.f});
        return bomb;
    }
    if (skill == LobbySkill::Laser) {
        auto* laser = CCDrawNode::create();
        laser->drawSegment({-size / 2.f, 0.f}, {size / 2.f, 0.f}, size * 0.16f, {0.1f, 0.76f, 1.f, 0.75f});
        laser->drawSegment({-size / 2.f, 0.f}, {size / 2.f, 0.f}, size * 0.06f, {0.86f, 1.f, 1.f, 1.f});
        laser->setRotation(-33.f);
        return laser;
    }
    auto* root = CCNode::create();
    bool const spike = skill == LobbySkill::HomingSpike;
    auto const* frame = spike ? "spike_01_001.png" : "fireball_01_001.png";
    auto* cache = CCSpriteFrameCache::sharedSpriteFrameCache();
    if (!cache->spriteFrameByName(frame)) cache->addSpriteFramesWithFile("GJ_GameSheet.plist");
    if (auto* sprite = CCSprite::createWithSpriteFrameName(frame)) {
        auto const dimensions = sprite->getContentSize();
        sprite->setScale(size / std::max(dimensions.width, dimensions.height));
        root->addChild(sprite);
        if (!spike) {
            sprite->setColor(skill == LobbySkill::FreezeFireball ? ccColor3B{76, 173, 255} : ccColor3B{255, 117, 48});
            if (auto* core = CCSprite::createWithSpriteFrameName("fireball_01_color_001.png")) {
                core->setPosition({dimensions.width / 2.f, dimensions.height / 2.f});
                core->setColor(skill == LobbySkill::FreezeFireball ? ccColor3B{151, 222, 255} : ccColor3B{255, 220, 106});
                sprite->addChild(core);
            }
        }
    }
    return root;
}

struct EquippedCastView {
    CCNode* root = nullptr;
    CCDrawNode* beams = nullptr;
    CCDrawNode* particles = nullptr;
    std::array<CCNode*, 8> projectiles{};
    LobbySkill skill = LobbySkill::None;
    std::uint32_t previousId = 0;
    CCPoint spikePosition{};

    void init(CCNode* parent, int z) {
        root = CCNode::create();
        beams = CCDrawNode::create();
        root->addChild(beams);
        particles = CCDrawNode::create();
        root->addChild(particles);
        parent->addChild(root, z);
    }

    void drawTrail(CCPoint position, CCPoint direction, float age, int lane) {
        CCPoint const across{-direction.y, direction.x};
        for (int index = 0; index < 8; ++index) {
            float const phase = std::fmod(age * 5.f + index / 8.f, 1.f);
            float const fade = 1.f - phase;
            float const drift = std::sin(index * 2.4f + lane) * (4.f + phase * 10.f);
            auto const point = position - direction * (9.f + phase * 48.f) + across * drift;
            if (skill == LobbySkill::Fireball) {
                particles->drawDot(point, 0.8f + 2.f * fade, {1.f, 0.25f + 0.55f * fade, 0.08f, fade});
            } else if (skill == LobbySkill::HomingSpike) {
                CCPoint shard[]{point + direction * (6.f * fade), point + across * (3.f * fade),
                    point - direction * (3.f * fade)};
                particles->drawPolygon(shard, 3, {0.88f, 0.28f, 1.f, fade}, 0.f, {});
            } else {
                ccColor4F const ice{0.64f, 0.93f, 1.f, fade};
                float const radius = 3.5f * fade;
                particles->drawSegment(point - across * radius, point + across * radius, 0.6f, ice);
                particles->drawSegment(point - direction * radius, point + direction * radius, 0.6f, ice);
            }
        }
    }

    void drawBombBlast(CCPoint origin, float age) {
        float const progress = std::clamp(age / BombBlastSeconds, 0.f, 1.f);
        float const fade = 1.f - progress;
        float const radius = BombBlastRadius * (1.f - 0.74f * fade * fade);
        particles->drawDot(origin, radius * 0.84f, {1.f, 0.29f, 0.06f, fade * 0.30f});
        particles->drawDot(origin, radius * 0.50f, {1.f, 0.77f, 0.32f, fade * fade * 0.85f});
        constexpr int rays = 18;
        for (int i = 0; i < rays; ++i) {
            auto const angle = 2.f * std::numbers::pi_v<float> * i / rays;
            auto const next = angle + 2.f * std::numbers::pi_v<float> / rays;
            CCPoint const direction{std::cos(angle), std::sin(angle)};
            particles->drawSegment(origin + direction * radius,
                origin + CCPoint{std::cos(next), std::sin(next)} * radius,
                0.7f + fade, {1.f, 0.79f, 0.38f, fade * 0.82f});
            auto const spark = origin + direction * (radius * (0.73f + (i % 4) * 0.09f));
            particles->drawSegment(spark, spark + direction * (3.f + 8.f * fade), 0.9f,
                {1.f, 0.38f + (i % 3) * 0.20f, 0.09f, fade});
        }
    }

    void update(EquippedCast const& cast, float age, float delta) {
        if (!root) return;
        particles->clear();
        if (!cast.id) {
            root->setVisible(false);
            previousId = 0;
            return;
        }
        bool const laser = cast.skill == LobbySkill::Laser;
        bool const bomb = cast.skill == LobbySkill::Bomb;
        bool const blast = cast.skill == LobbySkill::BombBlast;
        bool const newCast = cast.id != previousId || cast.skill != skill;
        if (newCast || !laser) root->setVisible(true);
        bool const homing = cast.skill == LobbySkill::HomingSpike;
        int const count = homing || bomb ? 1 : cast.skill == LobbySkill::Fireball ? 8 : 4;
        CCPoint const origin{cast.x, cast.y};
        if (cast.skill != skill) {
            for (auto*& node : projectiles) {
                if (node) node->removeFromParent();
                node = nullptr;
            }
            if (!laser && !blast) {
                for (int index = 0; index < count; ++index) {
                    projectiles[index] = makeEquippedSkillIcon(cast.skill, homing ? 23.f : 20.f);
                    root->addChild(projectiles[index]);
                }
            }
            skill = cast.skill;
        }
        if (blast) {
            if (age < BombBlastSeconds) drawBombBlast(origin, age);
        } else if (bomb) {
            float const horizontal = std::copysign(360.f, std::cos(cast.heading));
            float const vertical = std::copysign(1.f, std::sin(cast.heading));
            auto const positionAt = [&](float time) {
                return origin + CCPoint{horizontal * time, vertical * (390.f * time - 550.f * time * time)};
            };
            projectiles[0]->setVisible(age < BombSeconds);
            projectiles[0]->setPosition(positionAt(age));
            projectiles[0]->setRotation(std::copysign(age * 230.f, horizontal));
            for (int i = 1; age < BombSeconds && i <= 5; ++i) {
                float const delay = i * 0.026f;
                if (age < delay) break;
                particles->drawDot(positionAt(age - delay), 3.f - i * 0.35f, {1.f, 0.54f, 0.15f, 0.70f - i * 0.11f});
            }
        } else if (laser) {
            if (age >= LaserSeconds) root->setVisible(false);
            if (newCast) {
                beams->clear();
                for (auto const direction : {CCPoint{1.f, 0.f}, CCPoint{-1.f, 0.f}, CCPoint{0.f, 1.f}, CCPoint{0.f, -1.f}}) {
                    auto const end = origin + direction * 24000.f;
                    beams->drawSegment(origin, end, 6.f, {0.14f, 0.71f, 1.f, 0.65f});
                    beams->drawSegment(origin, end, 2.f, {0.83f, 1.f, 1.f, 1.f});
                }
            }
            if (age < LaserSeconds) {
                for (auto const direction : {CCPoint{1.f, 0.f}, CCPoint{-1.f, 0.f}, CCPoint{0.f, 1.f}, CCPoint{0.f, -1.f}}) {
                    CCPoint const across{-direction.y, direction.x};
                    for (int index = 0; index < 16; ++index) {
                        float const phase = std::fmod(age * 2.f + index / 16.f, 1.f);
                        auto const spark = origin + direction * (phase * 900.f) +
                            across * ((index % 2 ? -1.f : 1.f) * (7.f + 7.f * phase));
                        particles->drawSegment(spark, spark + direction * 13.f, 1.f,
                            {0.55f, 0.99f, 1.f, 1.f - phase});
                    }
                }
            }
        } else if (homing) {
            spikePosition = previousId != cast.id ? origin :
                spikePosition + (origin - spikePosition) * std::clamp(delta * 24.f, 0.f, 1.f);
            projectiles[0]->setVisible(age < HomingSeconds);
            projectiles[0]->setPosition(spikePosition);
            projectiles[0]->setRotation(90.f - cast.heading * 180.f / std::numbers::pi_v<float>);
            if (age < HomingSeconds) drawTrail(spikePosition, {std::cos(cast.heading), std::sin(cast.heading)}, age, 0);
        } else {
            float const distance = age * FireballSpeed;
            float const range = cast.skill == LobbySkill::FreezeFireball ? FreezeFireballRange : FireballRange;
            for (int index = 0; index < count; ++index) {
                float const angle = std::numbers::pi_v<float> * 2.f * index / count;
                auto* projectile = projectiles[index];
                projectile->setVisible(distance <= range);
                CCPoint const direction{std::cos(angle), std::sin(angle)};
                auto const position = origin + direction * distance;
                projectile->setPosition(position);
                projectile->setRotation(90.f - angle * 180.f / std::numbers::pi_v<float>);
                if (distance <= range) drawTrail(position, direction, age, index);
            }
        }
        beams->setVisible(laser);
        previousId = cast.id;
    }
};

struct EquippedSkillHud {
    CCNode* root = nullptr;
    CCLabelBMFont* label = nullptr;

    void init(CCNode* parent, LobbySkill skill) {
        if (skill == LobbySkill::None) return;
        root = CCNode::create();
        auto* icon = makeEquippedSkillIcon(skill, 21.f);
        root->addChild(icon);
        label = CCLabelBMFont::create("E", "bigFont.fnt");
        label->setScale(0.38f);
        label->setAnchorPoint({0.f, 0.5f});
        label->setPosition({17.f, 0.f});
        root->addChild(label);
        parent->addChild(root, 99);
    }

    void update(CCSize size, SpawnSide side, bool playing, bool frozen, bool disarmed, float seconds) {
        if (!root) return;
        root->setVisible(playing);
        root->setPosition({side == SpawnSide::Left ? 26.f : size.width - 86.f, 24.f});
        auto const text = disarmed ? std::string("Locked") :
            seconds > 0.f ? fmt::format("E  {:.1f}s", seconds) : std::string("E");
        label->setString(text.c_str());
        label->setColor(frozen ? ccColor3B{150, 226, 255} : disarmed ? ccColor3B{176, 176, 176} : ccColor3B{255, 255, 255});
    }
};

// The global scheduler keeps the heartbeat alive when the PlayLayer is paused.
class ArenaTicker final : public CCNode, public CCMouseDelegate {
public:
    ArenaTicker(std::function<void(float)> callback, std::function<void()> shield)
        : m_callback(std::move(callback)), m_shield(std::move(shield)) {}
    void update(float dt) override { m_callback(dt); }
    bool rightClick(float, float) override {
        m_shield();
        return false;
    }

private:
    std::function<void(float)> m_callback;
    std::function<void()> m_shield;
};

void showRoomBrowser(char const* message = nullptr);

CCScene* makeArenaScene(SpawnSide side, std::shared_ptr<MatchClient> match,
    std::shared_ptr<ArenaMap const> map) {
    auto* level = makeArena(side, std::move(match), std::move(map));
    return level ? PlayLayer::scene(level, false) : nullptr;
}

class ArenaMapPicker final : public Popup {
public:
    static ArenaMapPicker* create(std::function<void(ArenaMapId)> choose) {
        auto* popup = new ArenaMapPicker();
        if (!popup->init(std::move(choose))) {
            delete popup;
            return nullptr;
        }
        popup->autorelease();
        return popup;
    }

private:
    bool init(std::function<void(ArenaMapId)> choose) {
        if (!Popup::init(278.f, 224.f)) return false;
        m_choose = std::move(choose);
        setTitle("Choose Arena");
        float y = 150.f;
        for (auto const id : {ArenaMapId::GrandArena, ArenaMapId::Arena67, ArenaMapId::Arena91}) {
            auto* button = CCMenuItemSpriteExtra::create(ButtonSprite::create(arenaMapName(id), 0.50f),
                this, menu_selector(ArenaMapPicker::onChoose));
            button->setTag(static_cast<int>(id));
            button->setPosition({139.f, y});
            m_buttonMenu->addChild(button);
            y -= 38.f;
        }
        return true;
    }

    void onChoose(CCObject* sender) {
        auto const id = static_cast<ArenaMapId>(sender->getTag());
        auto choose = std::move(m_choose);
        onClose(nullptr);
        choose(id);
    }

    std::function<void(ArenaMapId)> m_choose;
};

constexpr std::array LobbySkillNames{"None", "Fireball", "Laser", "Homing Spike", "Freeze Fireball", "Bomb"};

char const* lobbySkillName(LobbySkill skill) {
    return LobbySkillNames[static_cast<unsigned>(skill)];
}

class ArenaLobbyPopup final : public Popup {
public:
    static ArenaLobbyPopup* create(std::shared_ptr<MatchClient> match) {
        auto* popup = new ArenaLobbyPopup();
        if (popup->init(std::move(match))) {
            popup->autorelease();
            return popup;
        }
        delete popup;
        return nullptr;
    }

private:
    struct ChoiceRow {
        CCLabelBMFont* value = nullptr;
        std::array<Button*, 2> arrows{};
        std::array<CCDrawNode*, 2> arrowArt{};
    };

    struct SeatView {
        CCNode* occupied = nullptr;
        SimplePlayer* cube = nullptr;
        std::optional<CubeAppearance> appearance;
        SwordVisual sword;
        ChoiceRow skill;
        ChoiceRow skin;
        CCSprite* checkOn = nullptr;
        CCSprite* checkOff = nullptr;
        CCLabelBMFont* readyText = nullptr;
    };

    bool init(std::shared_ptr<MatchClient> match) {
        if (!Popup::init(350.f, 252.f)) return false;
        m_match = std::move(match);
        setTitle("BattleDash Ready Room");

        bool const host = m_match->side() == SpawnSide::Left;
        auto* cache = CCSpriteFrameCache::sharedSpriteFrameCache();
        if (!cache->spriteFrameByName("GJ_checkOn_001.png") || !cache->spriteFrameByName("GJ_checkOff_001.png")) {
            cache->addSpriteFramesWithFile("GJ_GameSheet03.plist");
        }
        constexpr CCSize viewport{322.f, 194.f};
        constexpr CCSize contentSize{viewport.width, 283.f};
        auto* scroll = ScrollLayer::create(viewport);
        scroll->setPosition({172.f, 112.f});
        m_mainLayer->addChild(scroll);
        auto* scrollbar = Scrollbar::create(scroll, Scrollbar::Style::GDScrollbar);
        scrollbar->setPosition({338.f, 112.f});
        scrollbar->setID("ready-room-scrollbar");
        m_mainLayer->addChild(scrollbar);
        scroll->setID("ready-room-scroll");
        scroll->m_contentLayer->setContentSize(contentSize);
        m_content = CCNode::create();
        m_content->setContentSize(contentSize);
        scroll->m_contentLayer->addChild(m_content);
        addSeat(SpawnSide::Left, 76.f, host, host ? "Host (You)" : "Host", {46, 230, 255});
        addSeat(SpawnSide::Right, 246.f, !host, host ? "Guest" : "Guest (You)", {255, 148, 48});
        m_waiting = addLabel("Waiting for Guest", {246.f, 219.f}, 0.33f, m_content);
        m_mapName = addLabel("", {161.f, 24.f}, 0.36f, m_content);
        m_status = addLabel("", {161.f, 48.f}, 0.30f, m_content);
        addScrollButton(ButtonSprite::create("Leave", 0.43f), m_content, {38.f, 24.f},
            [this](Button*) { onClose(nullptr); });
        if (host) {
            m_maps = addScrollButton(ButtonSprite::create("Change Map", 0.43f), m_content, {271.f, 24.f},
                [this](Button*) { onMaps(); });
        }
        geode::cocos::handleTouchPriority(this);
        scroll->scrollToTop();
        refresh();
        scheduleUpdate();
        return true;
    }

    CCLabelBMFont* addLabel(char const* text, CCPoint position, float scale, CCNode* parent) {
        auto* label = CCLabelBMFont::create(text, "bigFont.fnt");
        label->setPosition(position);
        label->setScale(scale);
        parent->addChild(label);
        return label;
    }

    Button* addScrollButton(CCNode* art, CCNode* parent, CCPoint position, Button::ButtonCallback action) {
        auto* button = Button::createWithNode(art, std::move(action));
        button->setScaleMultiplier(1.08f);
        button->setSwallowTouches(false);
        button->setDragCancelDistance(6.f);
        button->setPosition(position);
        parent->addChild(button);
        return button;
    }

    ChoiceRow addChoice(CCNode* parent, CCPoint position, char const* title, char const* initial,
        ccColor3B color, std::function<void(int)> choose = {}) {
        addLabel(title, position + CCPoint{0.f, 24.f}, 0.34f, parent)->setColor(color);
        auto* plate = NineSlice::create("square02b_001.png");
        plate->setScale(0.30f);
        plate->setContentSize({103.f / 0.30f, 27.f / 0.30f});
        plate->setColor({0, 0, 0});
        plate->setOpacity(105);
        plate->setPosition(position);
        parent->addChild(plate);
        ChoiceRow row;
        row.value = addLabel(initial, position, 0.34f, parent);
        if (!choose) return row;
        for (int direction : {-1, 1}) {
            auto* arrow = CCDrawNode::create();
            arrow->setContentSize({21.f, 26.f});
            CCPoint triangle[]{{4.f, 4.f}, {17.f, 13.f}, {4.f, 22.f}};
            if (direction < 0) {
                for (auto& point : triangle) point.x = 21.f - point.x;
                std::swap(triangle[0], triangle[2]);
            }
            arrow->drawPolygon(triangle, 3, {1.f, 1.f, 1.f, 1.f}, 1.35f, {0.12f, 0.07f, 0.05f, 1.f});
            arrow->setAnchorPoint({0.5f, 0.5f});
            auto const index = direction > 0 ? 1 : 0;
            row.arrowArt[index] = arrow;
            row.arrows[index] = addScrollButton(arrow, parent,
                position + CCPoint{direction * 64.f, 0.f}, [choose, direction](Button*) { choose(direction); });
        }
        return row;
    }

    void addSeat(SpawnSide side, float x, bool local, char const* name, ccColor3B color) {
        constexpr float readyY = 75.f;
        constexpr float cubeScale = 1.65f;
        constexpr float swordScale = 1.16f;
        // Match the in-game gap at the preview Cube's scale while keeping the swords compact.
        constexpr float swordOffset = SwordHiltEdge * (cubeScale - swordScale);
        auto& seat = m_seats[static_cast<unsigned>(side)];
        addLabel(name, {x, 266.f}, 0.48f, m_content)->setColor(color);
        seat.occupied = CCNode::create();
        m_content->addChild(seat.occupied);
        seat.cube = SimplePlayer::create(1);
        seat.cube->setPosition({x, 219.f});
        seat.cube->setScale(cubeScale);
        seat.occupied->addChild(seat.cube);
        seat.sword.init(seat.occupied, 1);
        auto* sword = seat.sword.root;
        bool const left = side == SpawnSide::Left;
        sword->setPosition(seat.cube->getPosition() + CCPoint{left ? swordOffset : -swordOffset, 0.f});
        sword->setScale(swordScale);
        sword->setRotation(left ? 0.f : 180.f);
        if (local) {
            seat.skill = addChoice(seat.occupied, {x, 160.f}, "Active Skill", "None", color,
                [this](int direction) { cycleSkill(direction); });
            seat.skin = addChoice(seat.occupied, {x, 109.f}, "Sword Skin", "Default", color,
                [this](int direction) { cycleSwordSkin(direction); });
        } else {
            seat.skill = addChoice(seat.occupied, {x, 160.f}, "Active Skill", "None", color);
            seat.skin = addChoice(seat.occupied, {x, 109.f}, "Sword Skin", "Default", color);
        }

        auto* row = CCNode::create();
        row->setAnchorPoint({0.5f, 0.5f});
        constexpr CCSize readyRowSize{118.f, 24.f};
        row->setContentSize(readyRowSize);
        seat.checkOn = addReadyIcon("GJ_checkOn_001.png", row);
        seat.checkOff = addReadyIcon("GJ_checkOff_001.png", row);
        seat.readyText = addLabel("", {65.f, 12.f}, 0.34f, row);
        if (local) {
            m_readyButton = addScrollButton(row, seat.occupied, {x, readyY}, [this](Button*) { onToggleReady(); });
        } else {
            row->setPosition({x, readyY});
            seat.occupied->addChild(row);
        }
    }

    CCSprite* addReadyIcon(char const* frame, CCNode* row) {
        auto* icon = CCSprite::createWithSpriteFrameName(frame);
        if (icon) {
            icon->setPosition({24.f, 12.f});
            icon->setScale(0.50f);
            row->addChild(icon);
        }
        return icon;
    }

    void onToggleReady() {
        m_match->setLobbyReady(!m_match->lobby().ready(m_match->side()));
        refresh();
    }

    void cycleSkill(int direction) {
        if (!m_match->canSelectLobbySkill()) return;
        constexpr int count = static_cast<int>(LobbySkillNames.size());
        auto const current = static_cast<int>(m_match->lobby().skill(m_match->side()));
        m_match->selectLobbySkill(static_cast<LobbySkill>((current + count + direction) % count));
        refresh();
    }

    void cycleSwordSkin(int direction) {
        if (!m_match->canSelectSwordSkin()) return;
        constexpr int count = static_cast<int>(SwordSkinNames.size());
        auto const current = static_cast<int>(m_match->lobby().swordSkin(m_match->side()));
        m_match->selectSwordSkin(static_cast<SwordSkin>((current + count + direction) % count));
        refresh();
    }

    void onMaps() {
        if (auto* picker = ArenaMapPicker::create([self = Ref(this)](ArenaMapId id) {
            if (self->m_match) self->m_match->requestMap(id);
        })) picker->show();
    }

    void updateMap() {
        auto const id = m_match->selectedMap();
        if (id == m_seenMap) return;
        m_seenMap = id;
        m_map.reset();
        m_mapError.clear();
        if (id != ArenaMapId::Classic) {
            auto map = loadBundledArena(id);
            if (!map) {
                m_mapError = "This arena is missing or invalid. Reinstall BattleDash.";
                log::warn("BattleDash could not load {}: {}", arenaMapName(id), map.unwrapErr());
                return;
            }
            m_map = std::make_shared<ArenaMap const>(std::move(map).unwrap());
        }
        m_match->markMapLoaded(id);
        log::info("BattleDash selected bundled arena {}", arenaMapName(id));
    }

    void refresh(float dt = 0.f) {
        auto const& lobby = m_match->lobby();
        auto const ownSide = m_match->side();
        auto const showSeat = [&](SpawnSide side) {
            auto& seat = m_seats[static_cast<unsigned>(side)];
            bool const local = side == ownSide;
            bool const present = lobby.present(side);
            bool const ready = lobby.ready(side);
            if (!present && seat.occupied->isVisible()) seat.sword.clearMotes();
            seat.occupied->setVisible(present);
            if (!present) return;
            auto const appearance = local ? m_localAppearance : m_match->peerAppearance();
            if (appearance != seat.appearance) {
                paintAvatar(seat.cube, appearance);
                seat.appearance = appearance;
            }
            seat.skill.value->setString(lobbySkillName(lobby.skill(side)));
            seat.skill.value->limitLabelWidth(96.f, 0.34f, 0.15f);
            auto const skin = lobby.swordSkin(side);
            seat.skin.value->setString(SwordSkinNames[static_cast<unsigned>(skin)]);
            seat.sword.update(skin, side);
            seat.sword.updateMotes(side, 0, 1, dt);
            if (seat.checkOn) seat.checkOn->setVisible(ready);
            if (seat.checkOff) seat.checkOff->setVisible(!ready);
            seat.readyText->setString(ready ? "Ready" : "Not Ready");
            seat.readyText->setColor(ready ? ccColor3B{152, 255, 111} : ccColor3B{255, 242, 223});
        };
        showSeat(SpawnSide::Left);
        showSeat(SpawnSide::Right);
        m_waiting->setVisible(!lobby.present(SpawnSide::Right));
        bool const ready = lobby.ready(ownSide);
        bool const readyPending = ready != m_match->lobbyReadyRequested();
        bool const skillPending = m_match->lobbySkillPending();
        bool const skinPending = m_match->swordSkinPending();
        bool const mapPending = m_match->mapChangePending();
        bool const verified = m_match->hasLoadedMap() && !mapPending && m_mapError.empty();
        m_readyButton->setEnabled(!readyPending && (ready || (verified && !skillPending && !skinPending)));
        auto const setChoiceEnabled = [](ChoiceRow const& row, bool enabled) {
            for (std::size_t index = 0; index < row.arrows.size(); ++index) {
                row.arrows[index]->setEnabled(enabled);
                row.arrowArt[index]->setOpacity(enabled ? 255 : 100);
            }
        };
        auto const& local = m_seats[static_cast<unsigned>(ownSide)];
        setChoiceEnabled(local.skill, m_match->canSelectLobbySkill());
        setChoiceEnabled(local.skin, m_match->canSelectSwordSkin());
        if (m_maps) m_maps->setEnabled(!mapPending);
        m_mapName->setString(arenaMapName(m_match->selectedMap()));
        m_mapName->limitLabelWidth(126.f, 0.36f, 0.16f);
        m_status->setString(mapPending ? "Changing map..." : !m_mapError.empty() ? m_mapError.c_str() :
            !verified ? "Loading bundled arena..." :
            skinPending ? "Updating sword skin..." : skillPending ? "Updating skill..." :
            readyPending ? "Updating ready status..." : "");
        m_status->limitLabelWidth(310.f, 0.30f, 0.14f);
    }

    void update(float dt) override {
        m_match->tick();
        auto const phase = m_match->phase();
        if ((phase == RoomPhase::Waiting || phase == RoomPhase::Loading) && !m_match->swordSkinPending()) {
            auto const skin = m_match->lobby().swordSkin(m_match->side());
            if (skin != m_savedSwordSkin) {
                m_savedSwordSkin = skin;
                auto* mod = Mod::get();
                mod->setSavedValue(SwordSkinSaveKey, static_cast<std::uint32_t>(skin));
                if (auto result = mod->saveData(); !result) {
                    log::warn("BattleDash could not save the sword skin: {}", result.unwrapErr());
                }
            }
        }
        if (isRoomError(phase)) {
            returnToBrowser(phase == RoomPhase::Closed ? "Room closed." : roomError(phase));
        } else if (phase == RoomPhase::Loading) {
            if (!m_match->hasLoadedMap() || (m_match->selectedMap() != ArenaMapId::Classic && !m_map)) {
                returnToBrowser("Could not open the selected arena.");
                return;
            }
            if (auto* scene = makeArenaScene(m_match->side(), m_match, m_map)) {
                m_match.reset();
                dismiss();
                geode::cocos::switchToScene(scene);
            } else {
                returnToBrowser("Could not open the arena.");
            }
        } else {
            updateMap();
            refresh(dt);
        }
    }

    void dismiss() {
        unscheduleUpdate();
        Popup::onClose(nullptr);
    }

    void returnToBrowser(char const* message) {
        m_match->close();
        m_match.reset();
        dismiss();
        showRoomBrowser(message);
    }

    void onClose(CCObject*) override { returnToBrowser(nullptr); }

    std::shared_ptr<MatchClient> m_match;
    std::shared_ptr<ArenaMap const> m_map;
    CubeAppearance m_localAppearance = readLobbyAppearance();
    std::array<SeatView, 2> m_seats;
    ArenaMapId m_seenMap = ArenaMapId::None;
    std::string m_mapError;
    CCNode* m_content = nullptr;
    CCLabelBMFont* m_waiting = nullptr;
    CCLabelBMFont* m_status = nullptr;
    CCLabelBMFont* m_mapName = nullptr;
    Button* m_readyButton = nullptr;
    Button* m_maps = nullptr;
    SwordSkin m_savedSwordSkin = savedSwordSkin();
};

class ArenaPopup final : public Popup {
public:
    static ArenaPopup* create(char const* message = nullptr) {
        auto* popup = new ArenaPopup();
        if (popup->init(message)) {
            popup->autorelease();
            return popup;
        }
        delete popup;
        return nullptr;
    }

private:
    static constexpr std::size_t RoomsPerPage = 3;
    static constexpr float RoomRowHeight = 24.f;
    struct RoomRow {
        CCDrawNode* background;
        CCLabelBMFont* address;
        CCLabelBMFont* status;
        CCMenuItemSpriteExtra* join;
    };

    bool init(char const* message) {
        if (!Popup::init(356.f, 242.f)) {
            return false;
        }
        setTitle("BattleDash LAN Rooms");
        auto const port = Mod::get()->getSettingValue<std::int64_t>("server-port");
        if (port >= 1 && port <= 65535) m_port = static_cast<std::uint16_t>(port);
        m_ip = TextInput::create(170.f, "Host IPv4");
        m_ip->setFilter("0123456789.");
        m_ip->setMaxCharCount(15);
        m_ip->setString(Mod::get()->getSettingValue<std::string>("server-address"));
        m_ip->setPosition({103.f, 194.f});
        m_mainLayer->addChild(m_ip);

        m_view = addButton("View IP", {231.f, 194.f}, menu_selector(ArenaPopup::onLookup), 0.47f);
        m_refresh = addButton("Find LAN", {305.f, 194.f}, menu_selector(ArenaPopup::onDiscover), 0.47f);
        for (std::size_t i = 0; i < RoomsPerPage; ++i) {
            float const y = 157.f - static_cast<float>(i) * 28.f;
            auto* background = CCDrawNode::create();
            float const halfHeight = RoomRowHeight / 2.f;
            CCPoint rect[]{{18.f, y - halfHeight}, {338.f, y - halfHeight},
                {338.f, y + halfHeight}, {18.f, y + halfHeight}};
            background->drawPolygon(rect, 4, {0.17f, 0.085f, 0.046f, 0.75f}, 0.f, {});
            m_mainLayer->addChild(background);
            auto* address = makeLabel("", {30.f, y}, 0.47f);
            address->setAnchorPoint({0.f, 0.5f});
            auto* state = makeLabel("", {165.f, y}, 0.39f);
            state->setAnchorPoint({0.f, 0.5f});
            auto* join = addButton("Join", {305.f, y}, menu_selector(ArenaPopup::onJoin), 0.38f);
            // Fit the frame inside the row even while the press animation enlarges it.
            join->m_scaleMultiplier = 1.1f;
            float const pressedHeight = join->getContentSize().height * join->m_scaleMultiplier;
            join->m_baseScale = std::min(1.f, (RoomRowHeight - 4.f) / pressedHeight);
            join->setScale(join->m_baseScale);
            join->setTag(static_cast<int>(i));
            m_rows[i] = {background, address, state, join};
        }
        m_prev = addButton("<", {102.f, 72.f}, menu_selector(ArenaPopup::onPage), 0.36f);
        m_next = addButton(">", {254.f, 72.f}, menu_selector(ArenaPopup::onPage), 0.36f);
        m_prev->setTag(-1);
        m_next->setTag(1);
        m_roomHint = makeLabel("", {178.f, 72.f}, 0.40f);

        m_host = addButton("Host LAN", {178.f, 24.f}, menu_selector(ArenaPopup::onHost), 0.48f);

        m_status = makeLabel(message ? message : "", {178.f, 54.f}, 0.38f);
        m_browser.open(m_port);
        refreshRooms();
        scheduleUpdate();
        return true;
    }

    CCLabelBMFont* makeLabel(char const* text, CCPoint position, float scale) {
        auto* label = CCLabelBMFont::create(text, "bigFont.fnt");
        label->setPosition(position);
        label->setScale(scale);
        m_mainLayer->addChild(label);
        return label;
    }

    CCMenuItemSpriteExtra* addButton(char const* title, CCPoint position, SEL_MenuHandler action, float scale = 0.52f) {
        auto* button = CCMenuItemSpriteExtra::create(ButtonSprite::create(title, scale), this, action);
        button->setPosition(position);
        m_buttonMenu->addChild(button);
        return button;
    }

    void setBusy(bool busy) {
        m_ip->setEnabled(!busy);
        m_host->setEnabled(!busy);
        m_view->setEnabled(!busy);
        m_refresh->setEnabled(!busy);
        refreshRooms();
    }

    void refreshRooms() {
        m_listings = m_browser.rooms();
        auto const pages = std::max<std::size_t>(1, (m_listings.size() + RoomsPerPage - 1) / RoomsPerPage);
        m_page = std::min(m_page, pages - 1);
        for (std::size_t i = 0; i < RoomsPerPage; ++i) {
            auto const index = m_page * RoomsPerPage + i;
            auto const& row = m_rows[i];
            bool const present = index < m_listings.size();
            row.background->setVisible(present);
            row.address->setVisible(present);
            row.status->setVisible(present);
            row.join->setVisible(false);
            if (!present) continue;
            auto const& room = m_listings[index];
            bool const open = room.availability == RoomAvailability::Open;
            bool const compatible = room.version == ArenaVersion;
            row.address->setString(room.address.c_str());
            auto const status = !compatible ? "Different version"
                : open ? "1/2  Open" : room.availability == RoomAvailability::Full ? "2/2  Full" : "2/2  In match";
            row.status->setString(status);
            row.join->setVisible(open && compatible);
            row.join->setEnabled(!m_match && !m_startingRelay);
        }
        m_prev->setVisible(pages > 1);
        m_next->setVisible(pages > 1);
        m_prev->setEnabled(!m_match && !m_startingRelay && m_page > 0);
        m_next->setEnabled(!m_match && !m_startingRelay && m_page + 1 < pages);
        m_roomHint->setPositionY(m_listings.empty() ? 127.f : 72.f);
        if (pages > 1) {
            m_roomHint->setString(fmt::format("Page {} / {}", m_page + 1, pages).c_str());
        } else if (!m_listings.empty()) {
            m_roomHint->setString("");
        } else if (!m_browser.isOpen()) {
            m_roomHint->setString("Room search unavailable.");
        } else if (m_browser.status() == RoomSearchStatus::Searching) {
            m_roomHint->setString(m_browser.isManual() ? "Checking relay..." : "Finding LAN rooms...");
        } else if (m_browser.isManual()) {
            m_roomHint->setString(m_browser.status() == RoomSearchStatus::Ready ? "Relay online. No room." : "No reply. Check IP and UDP port.");
        } else {
            m_roomHint->setString("No LAN rooms found. Try View IP.");
        }
    }

    void connect(RoomRole role, std::string const& ip, std::uint64_t room = 0) {
        auto session = std::make_shared<MatchClient>();
        bool const ownsRelay = role == RoomRole::Host;
        if (!session->open(ip, m_port, role, ArenaVersion, room, ownsRelay, savedSwordSkin())) {
            if (ownsRelay) stopEmbeddedRelay();
            setBusy(false);
            m_status->setString("Enter a valid IPv4 and UDP port.");
            return;
        }
        session->setLobbyAppearance(readLobbyAppearance());
        m_match = std::move(session);
        setBusy(true);
        m_status->setString("Connecting to relay...");
    }

    EmbeddedRelayStatus startRelay() {
        return startEmbeddedRelay(Mod::get()->getResourcesDir().native(), m_port);
    }

    void onHost(CCObject*) {
        auto const status = startRelay();
        if (status == EmbeddedRelayStatus::Failed) {
            m_status->setString("Could not launch the built-in relay.");
            return;
        }
        m_startingRelay = true;
        m_relayStopping = status == EmbeddedRelayStatus::Stopping;
        setBusy(true);
        m_status->setString("Starting the built-in relay...");
    }

    void updateRelayStartup() {
        auto const status = m_relayStopping ? startRelay() : pollEmbeddedRelay();
        m_relayStopping = status == EmbeddedRelayStatus::Stopping;
        if (m_relayStopping || status == EmbeddedRelayStatus::Starting) return;
        m_startingRelay = false;
        if (status == EmbeddedRelayStatus::Ready) {
            connect(RoomRole::Host, "127.0.0.1");
        } else {
            stopEmbeddedRelay();
            setBusy(false);
            m_status->setString(status == EmbeddedRelayStatus::PortUnavailable
                ? "UDP port unavailable." : "Built-in relay did not start.");
        }
    }

    void onJoin(CCObject* sender) {
        auto const index = m_page * RoomsPerPage + static_cast<std::size_t>(sender->getTag());
        if (m_match || m_startingRelay || index >= m_listings.size()) return;
        auto const& room = m_listings[index];
        if (room.availability == RoomAvailability::Open && room.version == ArenaVersion) {
            connect(RoomRole::Guest, room.address, room.id);
        }
    }

    void onLookup(CCObject*) {
        if (!m_browser.isOpen() && !m_browser.open(m_port)) return;
        if (!m_browser.lookup(m_ip->getString())) {
            m_status->setString("Enter a valid host IPv4 address.");
            return;
        }
        m_page = 0;
        m_status->setString("");
        refreshRooms();
    }

    void onDiscover(CCObject*) {
        if (m_browser.isOpen()) m_browser.discover();
        else m_browser.open(m_port);
        m_page = 0;
        m_status->setString("");
        refreshRooms();
    }

    void onPage(CCObject* sender) {
        if (sender->getTag() > 0) ++m_page;
        else if (m_page > 0) --m_page;
        refreshRooms();
    }

    void update(float dt) override {
        m_browser.tick();
        m_refreshDelay -= dt;
        if (m_refreshDelay <= 0.f) {
            refreshRooms();
            m_refreshDelay = 0.2f;
        }
        if (m_startingRelay) updateRelayStartup();
        if (!m_match) return;
        m_match->tick();
        auto const phase = m_match->phase();
        if (isRoomError(phase)) {
            m_match.reset();
            setBusy(false);
            m_status->setString(phase == RoomPhase::Closed ? "That room is no longer available." : roomError(phase));
        } else if (phase == RoomPhase::Waiting) {
            if (auto* lobby = ArenaLobbyPopup::create(m_match)) {
                m_match.reset();
                onClose(nullptr);
                lobby->show();
            } else {
                m_match.reset();
                setBusy(false);
                m_status->setString("Could not open the ready room.");
            }
        }
    }

    void onClose(CCObject* sender) override {
        unscheduleUpdate();
        m_browser.close();
        if (m_startingRelay) stopEmbeddedRelay();
        if (m_match) m_match->close();
        m_match.reset();
        Popup::onClose(sender);
    }

    TextInput* m_ip = nullptr;
    CCLabelBMFont* m_status = nullptr;
    CCLabelBMFont* m_roomHint = nullptr;
    CCMenuItemSpriteExtra* m_host = nullptr;
    CCMenuItemSpriteExtra* m_view = nullptr;
    CCMenuItemSpriteExtra* m_refresh = nullptr;
    CCMenuItemSpriteExtra* m_prev = nullptr;
    CCMenuItemSpriteExtra* m_next = nullptr;
    std::array<RoomRow, RoomsPerPage> m_rows{};
    std::vector<RoomListing> m_listings;
    std::size_t m_page = 0;
    std::uint16_t m_port = 0;
    float m_refreshDelay = 0.f;
    bool m_startingRelay = false;
    bool m_relayStopping = false;
    RoomBrowser m_browser;
    std::shared_ptr<MatchClient> m_match;
};

void showRoomBrowser(char const* message) {
    if (auto* popup = ArenaPopup::create(message)) popup->show();
}

class ArenaResultPopup final : public Popup {
public:
    static ArenaResultPopup* create(MatchClient const& match, std::function<void()> exit,
        std::function<void()> again, std::function<void()> returnToRooms) {
        auto* popup = new ArenaResultPopup();
        if (popup->init(match, std::move(exit), std::move(again), std::move(returnToRooms))) {
            popup->autorelease();
            return popup;
        }
        delete popup;
        return nullptr;
    }

    void show() override {
        m_restoreHiddenCursor = CCEGLView::sharedOpenGLView()->getShouldHideCursor();
        Popup::show();
        PlatformToolbox::showCursor();
    }

    void refresh(MatchClient const& match) {
        bool const closed = isRoomError(match.phase());
        auto const peerBit = match.side() == SpawnSide::Left ? 2u : 1u;
        bool const waiting = match.rematchRequested();
        bool const peerReady = (match.round().rematchMask & peerBit) != 0;
        m_exitButton->setEnabled(!closed);
        m_exitButton->setVisible(!closed);
        m_againButton->setVisible(!closed);
        m_againButton->setEnabled(!closed && !waiting);
        m_roomsButton->setVisible(closed);
        m_roomsButton->setEnabled(closed);
        m_escapeHint->setVisible(closed);
        m_status->setString(closed ? matchEndMessage(match) : waiting ? "Waiting for opponent..." :
            peerReady ? "Opponent is ready" : "");
    }

    void dismiss(bool resumeGame) {
        m_buttonMenu->setTouchEnabled(false);
        Popup::onClose(nullptr);
        if (resumeGame && m_restoreHiddenCursor) PlatformToolbox::hideCursor();
    }

    void onClose(CCObject* sender) override {
        if (m_roomsButton->isEnabled()) onBackToRooms(sender);
    }

private:
    bool init(MatchClient const& match, std::function<void()> exit, std::function<void()> again,
        std::function<void()> returnToRooms) {
        if (!Popup::init(270.f, 145.f)) return false;
        m_exit = std::move(exit);
        m_again = std::move(again);
        m_returnToRooms = std::move(returnToRooms);
        auto const winner = match.round().winner;
        setTitle(winner == RoundWinner::Left ? "Cyan wins!" : winner == RoundWinner::Right ? "Orange wins!" : "Match ended");
        m_closeBtn->removeFromParent();
        m_closeBtn = nullptr;

        auto const score = match.score();
        if (winner != RoundWinner::None) addLabel(fmt::format("{} - {}", score.left, score.right).c_str(), 89.f, 0.64f);
        m_status = addLabel("", 64.f, 0.36f);
        m_escapeHint = addLabel("Esc also returns to rooms", 10.f, 0.23f);
        m_exitButton = addButton("Exit", 69.f, menu_selector(ArenaResultPopup::onExitRound));
        m_againButton = addButton("Play Again", 196.f, menu_selector(ArenaResultPopup::onPlayAgain));
        m_roomsButton = addButton("Back to Rooms", 135.f, menu_selector(ArenaResultPopup::onBackToRooms));
        return true;
    }

    CCLabelBMFont* addLabel(char const* text, float y, float scale) {
        auto* label = CCLabelBMFont::create(text, "bigFont.fnt");
        label->setPosition({135.f, y});
        label->setScale(scale);
        m_mainLayer->addChild(label);
        return label;
    }

    CCMenuItemSpriteExtra* addButton(char const* title, float x, SEL_MenuHandler action) {
        auto* button = CCMenuItemSpriteExtra::create(ButtonSprite::create(title, 0.52f), this, action);
        button->setPosition({x, 29.f});
        m_buttonMenu->addChild(button);
        return button;
    }

    void onExitRound(CCObject*) {
        Ref<ArenaResultPopup> keepAlive(this);
        m_exit();
    }
    void onPlayAgain(CCObject*) { m_again(); }
    void onBackToRooms(CCObject*) {
        Ref<ArenaResultPopup> keepAlive(this);
        m_returnToRooms();
    }

    std::function<void()> m_exit;
    std::function<void()> m_again;
    std::function<void()> m_returnToRooms;
    CCLabelBMFont* m_status = nullptr;
    CCLabelBMFont* m_escapeHint = nullptr;
    CCMenuItemSpriteExtra* m_exitButton = nullptr;
    CCMenuItemSpriteExtra* m_againButton = nullptr;
    CCMenuItemSpriteExtra* m_roomsButton = nullptr;
    bool m_restoreHiddenCursor = false;
};

} // namespace
} // namespace battledash

class $modify(BattleDashArenaMenu, MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) {
            return false;
        }
        auto const window = CCDirector::get()->getWinSize();
        auto* menu = CCMenu::create();
        menu->setID("battledash-arena-menu"_spr);
        menu->setPosition({window.width / 2.f, window.height * 0.29f});
        auto* button = CCMenuItemSpriteExtra::create(ButtonSprite::create("BattleDash", 0.62f), this, menu_selector(BattleDashArenaMenu::onArena));
        menu->addChild(button);
        addChild(menu, 2);
        if (std::exchange(battledash::openRoomBrowserOnReturn, false)) {
            if (auto* popup = battledash::ArenaPopup::create()) {
                popup->m_scene = this;
                popup->show();
            }
        }
        return true;
    }

    void onArena(CCObject*) {
        battledash::showRoomBrowser();
    }
};

class $modify(BattleDashArenaPlayLayer, PlayLayer) {
    struct Fields {
        std::optional<battledash::SpawnSide> spawn;
        CCSize cameraWindow{0.f, 0.f};
        std::shared_ptr<battledash::MatchClient> match;
        battledash::ArenaMap const* bundledMap = nullptr;
        Ref<battledash::ArenaTicker> ticker;
        Ref<battledash::ArenaResultPopup> result;
        Ref<SimplePlayer> remote;
        battledash::CubeAppearance localAppearance;
        battledash::CubeAppearance remoteAppearance;
        battledash::SwordView localSword;
        battledash::SwordView remoteSword;
        battledash::RainbowTrail localRainbow;
        battledash::RainbowTrail remoteRainbow;
        battledash::EdgePlayerIndicator peerIndicator;
        bool localInvisible = false;
        battledash::MiniCubeForm localMini;
        battledash::SkillHud skillHud;
        battledash::EquippedSkillHud equippedHud;
        std::array<battledash::EquippedCastView, 2> castViews;
        CCDrawNode* freezeEffects = nullptr;
        bool pinnedByFreeze = false;
        CCDrawNode* localTeamMarker = nullptr;
        CCDrawNode* remoteTeamMarker = nullptr;
        battledash::ShieldView localShield;
        battledash::ShieldView remoteShield;
        battledash::FighterHud localHud;
        battledash::FighterHud remoteHud;
        battledash::ScoreHud scoreHud;
        battledash::ArenaHitEffects hitEffects;
        CCLabelBMFont* status = nullptr;
        std::uint32_t round = 0;
        std::uint32_t jump = 0;
        std::uint32_t life = 0;
        std::uint32_t peerLife = 0;
        std::uint32_t localDeathEffect = 0;
        bool ready = false;
        bool playing = false;
        bool grounded = false;
        bool canDoubleJump = false;
        bool groundPressSeen = false;
        bool airPressPending = false;
        bool nativeOrbUsed = false;
        bool defeated = false;
        bool environmentDeath = false;
    };

    bool init(GJGameLevel* level, bool dontCreateObjects) {
        m_fields->spawn = battledash::arenaSpawn(level);
        m_fields->match = battledash::arenaMatch(level);
        auto* arena = battledash::arenaBinding(level);
        m_fields->bundledMap = arena ? arena->map.get() : nullptr;
        if (!PlayLayer::init(level, dontCreateObjects)) {
            return false;
        }
        if (auto const side = m_fields->spawn; side && m_player1) {
            if (auto* parent = m_player1->getParent()) {
                if (auto* map = m_fields->bundledMap) {
                    battledash::drawArenaMapMarkers(parent, m_player1->getZOrder() - 1, *map);
                    log::info("BattleDash loaded bundled arena: {}", map->name);
                } else {
                    battledash::addArenaElements(parent, m_player1->getZOrder() - 1);
                    battledash::addSpawnMarker(parent, battledash::SpawnSide::Left, battledash::LeftColor);
                    battledash::addSpawnMarker(parent, battledash::SpawnSide::Right, battledash::RightColor);
                }
                m_fields->localSword.init(parent, m_player1->getZOrder() + 1);
                if (m_fields->match) {
                    auto const otherSide = *side == battledash::SpawnSide::Left
                        ? battledash::SpawnSide::Right : battledash::SpawnSide::Left;
                    m_fields->remoteSword.init(parent, m_player1->getZOrder() + 1);
                    m_fields->localRainbow.init(parent, m_player1->getZOrder() - 1);
                    m_fields->remoteRainbow.init(parent, m_player1->getZOrder() - 1);
                    auto* ring = battledash::makeShieldFrame(false);
                    auto* arc = battledash::makeShieldFrame(true);
                    m_fields->localShield.init(parent, m_player1->getZOrder() + 2, *side, ring, arc);
                    m_fields->remoteShield.init(parent, m_player1->getZOrder() + 2, otherSide, ring, arc);
                    m_fields->localTeamMarker = battledash::makeTeamMarker(*side);
                    m_fields->remoteTeamMarker = battledash::makeTeamMarker(otherSide);
                    addChild(m_fields->localTeamMarker, 98);
                    addChild(m_fields->remoteTeamMarker, 98);
                    m_fields->hitEffects.init(parent, m_player1->getZOrder() + 4);
                    for (auto& castView : m_fields->castViews) castView.init(parent, m_player1->getZOrder() + 3);
                    m_fields->freezeEffects = CCDrawNode::create();
                    parent->addChild(m_fields->freezeEffects, m_player1->getZOrder() + 4);
                }
            }
            log::debug("Arena v{}: {} spawn; platformer={}", battledash::ArenaVersion,
                *side == battledash::SpawnSide::Left ? "left" : "right", m_isPlatformer);
        }
        if (m_fields->match) {
            m_fields->round = m_fields->match->round().number;
            auto* status = CCLabelBMFont::create("Loading both players...", "bigFont.fnt");
            status->setScale(0.45f);
            auto const size = CCDirector::get()->getWinSize();
            m_fields->scoreHud.init(this, 99, size);
            m_fields->skillHud.init(this, 99);
            m_fields->equippedHud.init(this, m_fields->match->equippedSkill());
            status->setPosition({size.width * 0.5f, size.height - 43.f});
            addChild(status, 100);
            m_fields->status = status;
        }
        return true;
    }

    void onEnterTransitionDidFinish() {
        PlayLayer::onEnterTransitionDidFinish();
        if (m_fields->match && !m_fields->ticker) {
            auto* ticker = new battledash::ArenaTicker([this](float dt) { updateMatch(dt); }, [this] {
                if (!m_isPaused && m_fields->ready && !m_fields->defeated && m_player1 && !m_player1->m_isDead) {
                    m_fields->match->requestShield();
                }
            });
            ticker->autorelease();
            m_fields->ticker = ticker;
            CCDirector::get()->getScheduler()->scheduleUpdateForTarget(ticker, 0, false);
            CCMouseDispatcher::get()->addDelegate(ticker);
        }
    }

    void onExit() {
        dismissResult();
        if (m_fields->ticker) {
            CCMouseDispatcher::get()->removeDelegate(m_fields->ticker);
            CCDirector::get()->getScheduler()->unscheduleUpdateForTarget(m_fields->ticker);
            m_fields->ticker = nullptr;
        }
        if (m_fields->match) m_fields->match->close();
        PlayLayer::onExit();
    }

    void pauseGame(bool unfocused) {
        if (m_fields->match && (unfocused || m_fields->result)) return;
        PlayLayer::pauseGame(unfocused);
        if (m_isPaused) {
            clearJumpInput();
            if (m_fields->match) m_fields->match->cancelPendingCast();
        }
    }

    void startGame() {
        PlayLayer::startGame();
        if (auto const side = m_fields->spawn; side && m_player1) {
            placeAtSpawn(*side);
            resetDoubleJump();
            m_fields->cameraWindow = CCSize{0.f, 0.f};
            if (m_fields->match) {
                m_player1->releaseAllButtons();
                if (!m_fields->ready) {
                    m_fields->localAppearance = battledash::readLocalAppearance(*m_player1);
                    auto const deathEffect = GameManager::sharedState()->getPlayerDeathEffect();
                    m_fields->localDeathEffect = deathEffect == 0 ? battledash::DefaultDeathEffect
                                                                : static_cast<std::uint32_t>(deathEffect);
                }
                m_fields->ready = true;
            }
        }
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        if (auto const side = m_fields->spawn; side && m_player1) {
            resetDoubleJump();
            placeAtSpawn(*side);
            m_fields->cameraWindow = CCSize{0.f, 0.f};
        }
    }

    void destroyPlayer(PlayerObject* player, GameObject* object) {
        auto* fields = m_fields.self();
        if (!fields->bundledMap || !fields->match || !fields->ready || !player || player != m_player1) {
            PlayLayer::destroyPlayer(player, object);
            return;
        }
        // Geometry Dash handles this collision probe without killing the player.
        // Preserve the native check before translating a collision into a scored death.
        if (object && m_anticheatSpike && object->m_uniqueID == m_anticheatSpike->m_uniqueID) {
            PlayLayer::destroyPlayer(player, object);
            return;
        }
        if (!fields->playing || fields->defeated || player->m_isDead) return;
        // BattleDash uses the relay's death effect and respawn instead of the level restart.
        auto const position = player->getPosition();
        log::debug("BattleDash arena death: life {}, object #{}, position ({:.1f}, {:.1f})",
            fields->life, object ? object->m_objectID : 0, position.x, position.y);
        fields->environmentDeath = true;
        fields->defeated = true;
        resetDoubleJump();
        player->releaseAllButtons();
        player->m_isDead = true;
        player->setVisible(false);
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);
        if (!m_fields->spawn) {
            return;
        }
        if (m_player1 && !pinFrozenPlayer()) {
            observeJump();
            if (!m_fields->bundledMap) updatePortals();
        }
        if (m_fields->bundledMap) return;

        auto const window = CCDirector::get()->getWinSize();
        if (window.width == m_fields->cameraWindow.width && window.height == m_fields->cameraWindow.height) {
            return;
        }
        constexpr float FrameWidth = 660.f;
        constexpr float FrameHeight = 340.f;
        auto const zoom = std::min(window.width / FrameWidth, window.height / FrameHeight);
        updateZoom(zoom, 0.f, 0, 1.f, 0, 0);
        updateStaticCameraPos({battledash::CameraCenterX, battledash::CameraCenterY}, true, true, false, 0.f, 0, 1.f);
        if (m_attemptLabel) {
            m_attemptLabel->setVisible(false);
        }
        m_fields->cameraWindow = window;
    }

    void updatePortals() {
        auto* fields = m_fields.self();
        if (m_isPaused || m_player1->m_isDead || fields->defeated ||
            (fields->match && (!fields->ready || !fields->match->canPlay()))) return;

        auto const position = m_player1->getPosition();
        for (auto const& portal : battledash::ArenaPortals) {
            if (std::abs(position.x - portal.entrance.x) > 13.f ||
                std::abs(position.y - portal.entrance.y) > 24.f) continue;
            movePlayerTo(portal.exit);
            fields->localSword.clearEffects();
            m_player1->m_yVelocity = 0.0;
            fields->grounded = false;
            return;
        }
    }

    void placeAtSpawn(battledash::SpawnSide side) {
        auto* map = m_fields->bundledMap;
        movePlayerTo(map ? map->spawn[static_cast<std::size_t>(side)] : battledash::spawnPosition(side));
    }

    void levelComplete() {
        if (!m_fields->bundledMap) PlayLayer::levelComplete();
    }

    void activatePlatformerEndTrigger(EndTriggerGameObject* object, std::vector<int> const& remapKeys) {
        if (!m_fields->bundledMap) PlayLayer::activatePlatformerEndTrigger(object, remapKeys);
    }

    void movePlayerTo(CCPoint const& position) {
        // Platformer integrates this position separately from the sprite transform.
        m_player1->m_position = position;
        m_player1->setPosition(position);
        m_player1->setLastPosition(position);
    }

    bool pinFrozenPlayer() {
        auto* fields = m_fields.self();
        bool const frozen = fields->match && fields->match->frozen(true) && !fields->defeated &&
            m_player1 && !m_player1->m_isDead;
        if (!frozen) {
            fields->pinnedByFreeze = false;
            return false;
        }
        if (!fields->pinnedByFreeze) {
            fields->pinnedByFreeze = true;
            m_player1->releaseAllButtons();
            resetDoubleJump();
        }
        auto const& pose = fields->match->frozenPose();
        bool const inverted = (pose.flags & battledash::AvatarState::Inverted) != 0;
        if (inverted != m_player1->m_isUpsideDown) flipGravity(m_player1, inverted, true);
        m_player1->m_yVelocity = 0;
        m_player1->m_platformerXVelocity = 0;
        movePlayerTo({pose.x, pose.y});
        m_player1->setRotation(pose.rotation);
        return true;
    }

    void clearJumpInput() {
        m_fields->groundPressSeen = false;
        m_fields->airPressPending = false;
        m_fields->nativeOrbUsed = false;
    }

    void resetDoubleJump() {
        m_fields->grounded = false;
        m_fields->canDoubleJump = false;
        clearJumpInput();
    }

    void onFreshJumpPress() {
        auto* fields = m_fields.self();
        if (m_isPaused || fields->defeated || m_player1->m_isDead || !fields->match->canPlay()) return;
        if (m_player1->m_isOnGround && !fields->groundPressSeen) {
            fields->canDoubleJump = false;
            fields->grounded = fields->groundPressSeen = true;
            return;
        }
        fields->airPressPending = true;
        fields->nativeOrbUsed = false;
    }

    void onNativeOrbUsed() {
        m_fields->nativeOrbUsed = m_fields->airPressPending;
    }

    void observeJump() {
        auto* fields = m_fields.self();
        bool const grounded = m_player1->m_isOnGround;
        // Use native takeoff so buffered/held jumps work and walking off a step stays unarmed.
        auto const awayFromGround = m_player1->m_isUpsideDown ? -m_player1->m_yVelocity : m_player1->m_yVelocity;
        bool const tookOff = fields->grounded && !grounded && awayFromGround > 0.0;
        fields->grounded = grounded;
        bool const airPress = fields->airPressPending;
        bool const mapOrbWon = fields->nativeOrbUsed;
        clearJumpInput();
        if (m_player1->m_isDead || fields->defeated || !fields->match || !fields->match->canPlay()) return;
        if (grounded) {
            fields->canDoubleJump = false;
            return;
        }
        if (tookOff) {
            ++fields->jump;
            fields->canDoubleJump = true;
        }
        if (!airPress || !fields->canDoubleJump) return;
        if (mapOrbWon) {
            log::debug("BattleDash map Orb used; double jump still available (jump {})", fields->jump);
            return;
        }
        auto const position = m_player1->getPosition();
        auto const previousVelocity = m_player1->m_yVelocity;
        // Match the native yellow Orb impulse for regular and mini Cubes.
        auto const impulse = static_cast<float>(m_player1->m_yStart) *
            (m_player1->m_vehicleSize < 1.f ? 0.8f : 1.f);
        m_player1->boostPlayer(m_player1->m_isUpsideDown ? -impulse : impulse);
        m_player1->m_ringJumpedSincePress = true;
        m_player1->m_jumpBuffered = false;
        fields->canDoubleJump = false;
        log::debug("BattleDash double jump {} at ({:.1f}, {:.1f}); velocity {:.2f} -> {:.2f}",
            fields->jump, position.x, position.y, previousVelocity, m_player1->m_yVelocity);
    }

    void applyFighter(battledash::FighterState const& fighter) {
        auto* fields = m_fields.self();
        if (!m_player1) return;
        if (fighter.life != fields->life) {
            fields->life = fighter.life;
            restoreAtSpawn();
        } else if (fighter.health == 0) {
            fields->environmentDeath = false;
            if (!fields->defeated) m_player1->releaseAllButtons();
            fields->defeated = true;
            resetDoubleJump();
            m_player1->setVisible(false);
        }
    }

    void restoreAtSpawn() {
        m_fields->defeated = false;
        m_fields->environmentDeath = false;
        m_fields->localSword.clearEffects();
        m_fields->localRainbow.clear();
        resetDoubleJump();
        if (!m_player1) return;
        m_player1->m_isDead = false;
        updateMiniCube();
        m_player1->releaseAllButtons();
        if (m_player1->m_isUpsideDown) flipGravity(m_player1, false, true);
        m_player1->m_yVelocity = 0.0;
        m_player1->m_platformerXVelocity = 0.0;
        m_player1->setRotation(0.f);
        placeAtSpawn(*m_fields->spawn);
        m_player1->setVisible(true);
    }

    void dismissResult(bool resumeGame = false) {
        if (!m_fields->result) return;
        m_fields->result->dismiss(resumeGame);
        m_fields->result = nullptr;
    }

    void resumeArenaIfPaused() {
        if (m_isPaused) {
            auto* pause = getChildByType<PauseLayer>();
            if (!pause && getParent()) pause = getParent()->getChildByType<PauseLayer>();
            if (pause) pause->onResume(nullptr);
            else PlayLayer::resume();
        }
    }

    void prepareRound(std::uint32_t number) {
        dismissResult(true);
        resumeArenaIfPaused();
        m_fields->round = number;
        m_fields->jump = m_fields->life = m_fields->peerLife = 0;
        m_fields->hitEffects.clear();
        m_fields->remoteSword.clearEffects();
        m_fields->remoteRainbow.clear();
        m_fields->localHud.displayedHealth.reset();
        m_fields->remoteHud.displayedHealth.reset();
        restoreAtSpawn();
        if (m_fields->remote) m_fields->remote->setVisible(false);
        m_fields->ready = m_player1 != nullptr;
    }

    void updateResult(battledash::MatchClient& match) {
        bool const finished = match.phase() == battledash::RoomPhase::Finished;
        if ((finished || battledash::isRoomError(match.phase())) && !m_fields->result) {
            resumeArenaIfPaused();
            auto* popup = battledash::ArenaResultPopup::create(match, [this] {
                dismissResult();
                PlayLayer::onQuit();
            }, [this] {
                m_fields->match->requestRematch();
                m_fields->result->refresh(*m_fields->match);
            }, [this] {
                dismissResult();
                battledash::openRoomBrowserOnReturn = true;
                PlayLayer::onQuit();
            });
            if (popup) {
                m_fields->result = popup;
                popup->refresh(match);
                popup->show();
                if (finished) {
                    auto const score = match.score();
                    log::info("BattleDash round {} finished: {} - {}", match.round().number, score.left, score.right);
                } else {
                    log::info("BattleDash match ended: {}", battledash::matchEndMessage(match));
                }
            }
        }
        if (m_fields->result) m_fields->result->refresh(match);
    }

    void updateMatch(float dt) {
        using battledash::AvatarState;
        using battledash::RoomPhase;
        auto* fields = m_fields.self();
        auto& match = *fields->match;
        auto const& localAppearance = fields->localAppearance;
        AvatarState avatar;
        if (m_player1 && fields->ready) {
            auto const position = m_player1->getPosition();
            avatar = {position.x, position.y, m_player1->getRotation(),
                localAppearance.icon, localAppearance.primary, localAppearance.secondary,
                m_player1->m_isDead || fields->defeated || !m_player1->isVisible() ? 0u : AvatarState::Visible};
            if (avatar.flags && m_player1->m_isUpsideDown) avatar.flags |= AvatarState::Inverted;
        }
        match.tick(fields->ready ? fields->round : 0, avatar, fields->jump, fields->life,
            localAppearance.glow, fields->localDeathEffect, fields->environmentDeath);
        auto const phase = match.phase();
        if (match.round().number != fields->round) prepareRound(match.round().number);
        bool const playing = match.canPlay();
        if (playing && !fields->playing) {
            log::info("BattleDash LAN started on the {} side", *fields->spawn == battledash::SpawnSide::Left ? "left" : "right");
        } else if (!playing && fields->playing && m_player1) {
            m_player1->releaseAllButtons();
            resetDoubleJump();
        }
        fields->playing = playing;
        bool const roomError = battledash::isRoomError(phase);
        bool const finished = phase == RoomPhase::Finished;
        auto const size = CCDirector::get()->getWinSize();
        fields->scoreHud.update(match.score(), !roomError || fields->result, size);
        if (playing || finished) applyFighter(match.selfFighter());
        pinFrozenPlayer();
        updateResult(match);
        fields->status->setPosition({size.width * 0.5f, size.height - (playing ? 74.f : 43.f)});
        fields->status->setVisible(!fields->result && (!playing || fields->defeated));
        if (roomError) {
            fields->status->setString(battledash::roomError(phase));
        } else if (phase == RoomPhase::Countdown) {
            auto const count = std::clamp(static_cast<int>(std::ceil(match.countdownSeconds())), 1, 3);
            fields->status->setString(count == 3 ? "3" : count == 2 ? "2" : "1");
        } else if (!playing) {
            fields->status->setString("Loading both players...");
        } else if (fields->defeated) {
            fields->status->setString("Respawning...");
        }
        auto const ownSide = *fields->spawn;
        auto const otherSide = ownSide == battledash::SpawnSide::Left ? battledash::SpawnSide::Right : battledash::SpawnSide::Left;
        auto const peerLife = match.peerFighter().life;
        auto const peerAppearance = match.peerAppearance();
        auto const& self = match.selfFighter();
        auto const& peer = match.peerFighter();
        bool const skillsVisible = phase == RoomPhase::Playing;
        auto const activeKind = [skillsVisible](battledash::SkillState const& skill) {
            return skillsVisible && skill.secondsLeft() > 0.f ? skill.kind : battledash::ArenaSkill::None;
        };
        auto const selfSkill = activeKind(self.skill);
        auto const peerSkill = activeKind(peer.skill);
        bool const selfFast = selfSkill == battledash::ArenaSkill::SuperSpeed;
        bool const peerFast = peerSkill == battledash::ArenaSkill::SuperSpeed;
        bool const selfInvisible = selfSkill == battledash::ArenaSkill::Invisible && self.health;
        bool const peerInvisible = peerSkill == battledash::ArenaSkill::Invisible && peer.health;
        if (m_player1 && (selfInvisible || fields->localInvisible)) {
            m_player1->setOpacity(selfInvisible ? 0 : 255);
        }
        fields->localInvisible = selfInvisible;
        std::array<battledash::SkillState, 2> skillStates;
        skillStates[static_cast<std::size_t>(ownSide)] = self.skill;
        skillStates[static_cast<std::size_t>(otherSide)] = peer.skill;
        fields->skillHud.update(size, skillsVisible, match.skillRefreshSeconds(), skillStates);
        fields->equippedHud.update(size, ownSide, skillsVisible, match.frozen(true), selfFast, match.castCooldownSeconds());
        fields->castViews[0].update(match.cast(true), match.castAge(true), dt);
        fields->castViews[1].update(match.cast(false), match.castAge(false), dt);
        updateMiniCube();
        updateRemote(match.peer(), peerAppearance, dt, peerLife != fields->peerLife || match.frozen(false),
            peerSkill == battledash::ArenaSkill::MiniCube);
        if (fields->remote) fields->remote->setOpacity(peerInvisible ? 0 : 255);
        fields->peerIndicator.update(this, playing && !peerInvisible && peer.health ? fields->remote.data() : nullptr,
            size, otherSide, peerAppearance);
        if (auto* ice = fields->freezeEffects) {
            ice->clear();
            auto const drawIce = [ice](CCNode* avatar, bool frozen) {
                if (!avatar || !avatar->isVisible() || !frozen) return;
                auto const p = avatar->getPosition();
                float const half = 20.f * std::abs(avatar->getScaleX());
                CCPoint corners[]{{p.x - half, p.y - half}, {p.x + half, p.y - half},
                    {p.x + half, p.y + half}, {p.x - half, p.y + half}};
                ice->drawPolygon(corners, 4, {0.18f, 0.63f, 0.96f, 0.25f}, 1.3f, {0.54f, 0.88f, 1.f, 0.9f});
                ice->drawSegment(corners[3], {p.x - half * 0.2f, p.y + half * 0.2f}, 0.8f, {0.7f, 0.95f, 1.f, 0.8f});
            };
            drawIce(m_player1, !selfInvisible && match.frozen(true));
            drawIce(fields->remote, !peerInvisible && match.frozen(false));
        }
        fields->peerLife = peerLife;
        std::array<battledash::ArenaHitEffects::FighterView, 2> fighters{};
        fighters[static_cast<std::size_t>(ownSide)] = {m_player1, fields->life, localAppearance};
        fighters[static_cast<std::size_t>(otherSide)] = {fields->remote, peerLife, peerAppearance};
        if (roomError) fields->hitEffects.clear();
        else fields->hitEffects.update(match.hits(), fighters);
        bool const showSwordEffects = playing || phase == RoomPhase::Countdown;
        bool const selfFrozen = match.frozen(true);
        bool const peerFrozen = match.frozen(false);
        fields->localRainbow.update(m_player1, localAppearance,
            playing && selfFast && !selfFrozen && self.health && !fields->defeated, dt);
        fields->remoteRainbow.update(fields->remote, peerAppearance, playing && peerFast && !peerFrozen && peer.health, dt);
        fields->localSword.update(selfFast ? nullptr : m_player1, ownSide, selfFrozen ? 1.f : self.swingProgress(),
            selfFrozen ? battledash::ArenaSkill::None : selfSkill, match.lobby().swordSkin(ownSide), dt,
            showSwordEffects && !fields->defeated && m_player1 && !m_player1->m_isDead, playing && !selfFrozen);
        fields->remoteSword.update(peerFast ? nullptr : fields->remote.data(), otherSide, peerFrozen ? 1.f : peer.swingProgress(),
            peerFrozen ? battledash::ArenaSkill::None : peerSkill, match.lobby().swordSkin(otherSide), dt,
            showSwordEffects && (phase == RoomPhase::Countdown || peer.health > 0), playing && !peerFrozen);
        fields->localShield.update(m_player1, self, playing, selfSkill == battledash::ArenaSkill::InvincibleShield);
        fields->remoteShield.update(fields->remote, peer, playing, peerSkill == battledash::ArenaSkill::InvincibleShield);
        for (auto const& hit : match.hits()) {
            if (!hit.blocked()) continue;
            bool const local = hit.victim() == ownSide;
            if (hit.life == (local ? self.life : peer.life)) {
                (local ? fields->localShield : fields->remoteShield).block(hit);
            }
        }
        battledash::poseTeamMarker(fields->localTeamMarker, roomError || selfInvisible ? nullptr : m_player1,
            m_player1 && m_player1->m_isUpsideDown);
        battledash::poseTeamMarker(fields->remoteTeamMarker, peerInvisible ? nullptr : fields->remote.data(),
            (match.peer().flags & AvatarState::Inverted) != 0);
        bool const showHealth = phase == RoomPhase::Countdown || playing || finished;
        if (showHealth) {
            fields->localHud.update(this, ownSide, size, localAppearance, self);
            fields->remoteHud.update(this, otherSide, size, peerAppearance, peer);
        }
        fields->localHud.updateShield(ownSide, match.shieldCooldownProgress(), playing || phase == RoomPhase::Countdown);
        fields->localHud.updateNetwork(match.networkFor(ownSide));
        fields->remoteHud.updateNetwork(match.networkFor(otherSide));
        if (fields->localHud.root) fields->localHud.root->setVisible(showHealth || fields->result);
        if (fields->remoteHud.root) fields->remoteHud.root->setVisible(showHealth || fields->result);
    }

    void updateMiniCube() {
        auto const& match = *m_fields->match;
        auto const& skill = match.selfFighter().skill;
        m_fields->localMini.update(m_player1, match.phase() == battledash::RoomPhase::Playing &&
            skill.kind == battledash::ArenaSkill::MiniCube && skill.secondsLeft() > 0.f);
    }

    void updateRemote(battledash::AvatarState const& avatar, battledash::CubeAppearance const& appearance, float dt, bool respawned, bool mini) {
        auto* fields = m_fields.self();
        auto* parent = m_player1 ? m_player1->getParent() : nullptr;
        if (!parent || !(avatar.flags & battledash::AvatarState::Visible)) {
            if (fields->remote) fields->remote->setVisible(false);
            return;
        }

        bool const created = !fields->remote;
        if (created) {
            fields->remote = SimplePlayer::create(battledash::stockCubeIcon(appearance.icon));
            if (!fields->remote) return;
            parent->addChild(fields->remote, m_player1->getZOrder());
        }
        auto& remote = fields->remote;
        if (created || fields->remoteAppearance != appearance) {
            battledash::paintAvatar(remote, appearance);
            fields->remoteAppearance = appearance;
        }

        auto const current = remote->getPosition();
        bool const teleported = std::hypot(avatar.x - current.x, avatar.y - current.y) > battledash::PortalSnapDistance;
        if (respawned || teleported) {
            fields->remoteSword.clearEffects();
            fields->remoteRainbow.clear();
        }
        bool const snap = created || respawned || !remote->isVisible() || teleported;
        auto const blend = snap ? 1.f : 1.f - std::exp(-18.f * std::clamp(dt, 0.f, 0.1f));
        remote->setPosition({current.x + (avatar.x - current.x) * blend, current.y + (avatar.y - current.y) * blend});
        auto const angle = remote->getRotation();
        remote->setRotation(snap ? avatar.rotation : angle + std::remainder(avatar.rotation - angle, 360.f) * blend);
        float const scale = mini ? battledash::MiniCubeScale : 1.f;
        remote->setScaleX(scale);
        remote->setScaleY((avatar.flags & battledash::AvatarState::Inverted) ? -scale : scale);
        remote->setVisible(true);
    }
};

class $modify(BattleDashArenaKeyboard, CCKeyboardDispatcher) {
    bool dispatchKeyboardMSG(enumKeyCodes key, bool down, bool repeat, double timestamp) {
        if (key == KEY_E && down && !repeat) {
            if (auto* play = PlayLayer::get(); play && battledash::arenaMatch(play->m_level)) {
                auto* fields = static_cast<BattleDashArenaPlayLayer*>(play)->m_fields.self();
                if (!play->m_isPaused && !fields->result && fields->ready && !fields->defeated &&
                    play->m_player1 && !play->m_player1->m_isDead) fields->match->requestCast();
            }
        }
        // Keep the native top delegate in place for movement, pause and key releases.
        return CCKeyboardDispatcher::dispatchKeyboardMSG(key, down, repeat, timestamp);
    }
};

class $modify(BattleDashArenaJumpInput, PlayerObject) {
    BattleDashArenaPlayLayer* arenaPlayLayer() {
        auto* play = PlayLayer::get();
        if (!play || m_gameLayer != play || play->m_player1 != this || !battledash::arenaMatch(play->m_level)) {
            return nullptr;
        }
        return static_cast<BattleDashArenaPlayLayer*>(play);
    }

    void update(float dt) {
        if (auto* play = arenaPlayLayer(); play && play->pinFrozenPlayer()) return;
        PlayerObject::update(dt);
    }

    void updateMove(float dt) {
        // Platformer derives its horizontal target velocity from playerSpeed in updateMove.
        // Keep the map's speed setting available to jumps, portals and subsequent steps.
        auto* play = m_isPlatformer && !m_isDead ? arenaPlayLayer() : nullptr;
        if (play) {
            if (play->pinFrozenPlayer()) return;
            play->updateMiniCube();
            auto const& match = *play->m_fields->match;
            auto const& fighter = match.selfFighter();
            if (match.phase() == battledash::RoomPhase::Playing && fighter.health &&
                fighter.skill.kind == battledash::ArenaSkill::SuperSpeed && fighter.skill.secondsLeft() > 0.f) {
                float const speed = m_playerSpeed;
                m_playerSpeed = speed * 2.f;
                PlayerObject::updateMove(dt);
                m_playerSpeed = speed;
                return;
            }
        }
        PlayerObject::updateMove(dt);
    }

    bool pushButton(PlayerButton button) {
        if (auto* play = arenaPlayLayer(); play && play->m_fields->match->frozen(true)) return false;
        if (button == PlayerButton::Jump) {
            auto const held = m_holdingButtons.find(static_cast<int>(button));
            if (held == m_holdingButtons.end() || !held->second) {
                if (auto* play = arenaPlayLayer()) play->onFreshJumpPress();
            }
        }
        return PlayerObject::pushButton(button);
    }

    void ringJump(RingObject* object, bool skipCheck) {
        if (auto* play = arenaPlayLayer(); play && play->m_fields->match->frozen(true)) return;
        bool const usedRing = m_usedRingThisStep;
        bool const jumped = m_ringJumpedSincePress;
        PlayerObject::ringJump(object, skipCheck);
        if ((!usedRing && m_usedRingThisStep) || (!jumped && m_ringJumpedSincePress)) {
            if (auto* play = arenaPlayLayer()) play->onNativeOrbUsed();
        }
    }
};

class $modify(BattleDashArenaInput, GJBaseGameLayer) {
    void handleButton(bool down, int button, bool isPlayer1) {
        if (down) {
            auto* play = PlayLayer::get();
            if (static_cast<GJBaseGameLayer*>(play) == static_cast<GJBaseGameLayer*>(this)) {
                if (auto match = battledash::arenaMatch(play->m_level);
                    match && (!match->canPlay() || match->selfFighter().health == 0 || match->frozen(true) ||
                        (play->m_player1 && play->m_player1->m_isDead))) return;
            }
        }
        GJBaseGameLayer::handleButton(down, button, isPlayer1);
    }
};
