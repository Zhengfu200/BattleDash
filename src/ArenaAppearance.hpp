#pragma once

#include "MatchClient.hpp"

#include <Geode/cocos/include/ccTypes.h>

class PlayerObject;
class SimplePlayer;

namespace battledash {

CubeAppearance readLocalAppearance(PlayerObject const& player);
CubeAppearance readLobbyAppearance();
int stockCubeIcon(std::uint32_t icon);
cocos2d::ccColor3B unpackColor(std::uint32_t color);
void paintAvatar(SimplePlayer* icon, CubeAppearance const& appearance, bool jetpack = false);

} // namespace battledash
