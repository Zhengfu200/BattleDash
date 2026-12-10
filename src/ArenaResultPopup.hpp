#pragma once

#include "MatchClient.hpp"

#include <Geode/ui/Popup.hpp>

#include <functional>

namespace battledash {

class ArenaResultPopup final : public geode::Popup {
public:
    static ArenaResultPopup* create(MatchClient const& match, std::function<void()> exit,
        std::function<void()> again, std::function<void()> returnToRooms);

    void show() override;

    void refresh(MatchClient const& match);

    void dismiss(bool resumeGame);

    void onClose(cocos2d::CCObject* sender) override;

private:
    bool init(MatchClient const& match, std::function<void()> exit, std::function<void()> again,
        std::function<void()> returnToRooms);

    cocos2d::CCLabelBMFont* addLabel(char const* text, float y, float scale);

    CCMenuItemSpriteExtra* addButton(char const* title, float x, cocos2d::SEL_MenuHandler action);

    void onExitRound(cocos2d::CCObject*);
    void onPlayAgain(cocos2d::CCObject*);
    void onBackToRooms(cocos2d::CCObject*);

    std::function<void()> m_exit;
    std::function<void()> m_again;
    std::function<void()> m_returnToRooms;
    cocos2d::CCLabelBMFont* m_status = nullptr;
    cocos2d::CCLabelBMFont* m_escapeHint = nullptr;
    CCMenuItemSpriteExtra* m_exitButton = nullptr;
    CCMenuItemSpriteExtra* m_againButton = nullptr;
    CCMenuItemSpriteExtra* m_roomsButton = nullptr;
    bool m_restoreHiddenCursor = false;
};

} // namespace battledash
