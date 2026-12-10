#include "ArenaRoomUi.hpp"
#include "ArenaLevel.hpp"
#include "ArenaSwordEffects.hpp"
#include "ArenaAppearance.hpp"

#include <Geode/Geode.hpp>
#include <Geode/ui/Button.hpp>
#include <Geode/ui/NineSlice.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/Scrollbar.hpp>
#include <Geode/ui/ScrollLayer.hpp>

#include <cmath>
#include <functional>
#include <utility>

using namespace geode::prelude;

namespace battledash {

namespace {

constexpr std::array SwordSkinNames{"Default", "Diamond", "Ember", "Moonsteel", "Solar", "Void"};
constexpr std::string_view SwordSkinSaveKey = "sword-skin";

} // namespace

SwordSkin savedSwordSkin() {
    auto const value = Mod::get()->getSavedValue<double>(SwordSkinSaveKey);
    if (value >= 0. && value <= static_cast<unsigned>(SwordSkin::Void) && value == std::trunc(value)) {
        return static_cast<SwordSkin>(static_cast<unsigned>(value));
    }
    return SwordSkin::Default;
}

namespace {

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

} // namespace


Popup* createArenaLobby(std::shared_ptr<MatchClient> match) {
    return ArenaLobbyPopup::create(std::move(match));
}

} // namespace battledash
