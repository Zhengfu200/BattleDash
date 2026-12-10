#include "ArenaResultPopup.hpp"
#include "ArenaRoomUi.hpp"

#include <Geode/Geode.hpp>
#include <Geode/binding/PlatformToolbox.hpp>

#include <utility>

using namespace geode::prelude;

namespace battledash {

ArenaResultPopup* ArenaResultPopup::create(MatchClient const& match, std::function<void()> exit,
        std::function<void()> again, std::function<void()> returnToRooms) {
    auto* popup = new ArenaResultPopup();
    if (popup->init(match, std::move(exit), std::move(again), std::move(returnToRooms))) {
        popup->autorelease();
        return popup;
    }
    delete popup;
    return nullptr;
}

void ArenaResultPopup::show() {
    m_restoreHiddenCursor = CCEGLView::sharedOpenGLView()->getShouldHideCursor();
    Popup::show();
    PlatformToolbox::showCursor();
}

void ArenaResultPopup::refresh(MatchClient const& match) {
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

void ArenaResultPopup::dismiss(bool resumeGame) {
    m_buttonMenu->setTouchEnabled(false);
    Popup::onClose(nullptr);
    if (resumeGame && m_restoreHiddenCursor) PlatformToolbox::hideCursor();
}

void ArenaResultPopup::onClose(CCObject* sender) {
    if (m_roomsButton->isEnabled()) onBackToRooms(sender);
}

bool ArenaResultPopup::init(MatchClient const& match, std::function<void()> exit, std::function<void()> again,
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

CCLabelBMFont* ArenaResultPopup::addLabel(char const* text, float y, float scale) {
    auto* label = CCLabelBMFont::create(text, "bigFont.fnt");
    label->setPosition({135.f, y});
    label->setScale(scale);
    m_mainLayer->addChild(label);
    return label;
}

CCMenuItemSpriteExtra* ArenaResultPopup::addButton(char const* title, float x, SEL_MenuHandler action) {
    auto* button = CCMenuItemSpriteExtra::create(ButtonSprite::create(title, 0.52f), this, action);
    button->setPosition({x, 29.f});
    m_buttonMenu->addChild(button);
    return button;
}

void ArenaResultPopup::onExitRound(CCObject*) {
    Ref<ArenaResultPopup> keepAlive(this);
    m_exit();
}

void ArenaResultPopup::onPlayAgain(CCObject*) { m_again(); }

void ArenaResultPopup::onBackToRooms(CCObject*) {
    Ref<ArenaResultPopup> keepAlive(this);
    m_returnToRooms();
}

} // namespace battledash
