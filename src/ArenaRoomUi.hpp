#pragma once

#include "MatchClient.hpp"

#include <memory>

namespace geode { class Popup; }

namespace battledash {

char const* roomError(RoomPhase phase);
char const* matchEndMessage(MatchClient const& match);
void showRoomBrowser(char const* message = nullptr);
void reopenRoomBrowserOnReturn();

SwordSkin savedSwordSkin();
geode::Popup* createArenaLobby(std::shared_ptr<MatchClient> match);

} // namespace battledash
