#include "ArenaRoomUi.hpp"
#include "ArenaAppearance.hpp"
#include "ArenaLevel.hpp"
#include "EmbeddedRelay.hpp"
#include "RoomBrowser.hpp"

#include <Geode/Geode.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/TextInput.hpp>

#include <algorithm>
#include <utility>

using namespace geode::prelude;

namespace battledash {

namespace {

bool openRoomBrowserOnReturn = false;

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
            if (auto* lobby = createArenaLobby(m_match)) {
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

} // namespace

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

void showRoomBrowser(char const* message) {
    if (auto* popup = ArenaPopup::create(message)) popup->show();
}

void reopenRoomBrowserOnReturn() {
    openRoomBrowserOnReturn = true;
}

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
