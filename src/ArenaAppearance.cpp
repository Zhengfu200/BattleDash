#include "ArenaAppearance.hpp"

#include <Geode/binding/GameManager.hpp>
#include <Geode/binding/PlayerObject.hpp>
#include <Geode/binding/SimplePlayer.hpp>

using namespace cocos2d;

namespace battledash {
namespace {

std::uint32_t packColor(ccColor3B color) {
    return (std::uint32_t{color.r} << 16) | (std::uint32_t{color.g} << 8) | color.b;
}

} // namespace

ccColor3B unpackColor(std::uint32_t color) {
    return {static_cast<GLubyte>(color >> 16), static_cast<GLubyte>(color >> 8), static_cast<GLubyte>(color)};
}

CubeAppearance readLocalAppearance(PlayerObject const& player) {
    auto appearance = readLobbyAppearance();
    appearance.primary = packColor(player.m_playerColor1);
    appearance.secondary = packColor(player.m_playerColor2);
    return appearance;
}

CubeAppearance readLobbyAppearance() {
    auto* manager = GameManager::sharedState();
    auto const glow = manager->getPlayerGlow()
        ? CubeAppearance::GlowEnabled | packColor(manager->colorForIdx(manager->getPlayerGlowColor()))
        : 0u;
    return {static_cast<std::uint32_t>(stockCubeIcon(manager->getPlayerFrame())),
        packColor(manager->colorForIdx(manager->getPlayerColor())),
        packColor(manager->colorForIdx(manager->getPlayerColor2())), glow};
}

int stockCubeIcon(std::uint32_t icon) {
    auto const count = GameManager::sharedState()->countForType(IconType::Cube);
    return icon >= 1 && count >= 1 && icon <= static_cast<std::uint32_t>(count) ? static_cast<int>(icon) : 1;
}

void paintAvatar(SimplePlayer* icon, CubeAppearance const& appearance, bool jetpack) {
    auto const type = jetpack ? IconType::Jetpack : IconType::Cube;
    auto const count = static_cast<std::uint32_t>(std::max(1, GameManager::sharedState()->countForType(type)));
    icon->updatePlayerFrame(static_cast<int>(appearance.icon >= 1 && appearance.icon <= count ? appearance.icon : 1), type);
    icon->setColors(unpackColor(appearance.primary), unpackColor(appearance.secondary));
    if (appearance.glow & CubeAppearance::GlowEnabled) {
        icon->setGlowOutline(unpackColor(appearance.glow));
    } else {
        icon->disableGlowOutline();
    }
}

} // namespace battledash
