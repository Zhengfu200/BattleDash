#include "ArenaAvatarEffects.hpp"
#include "ArenaStyle.hpp"
#include "ArenaAppearance.hpp"

#include <Geode/Geode.hpp>

#include <algorithm>
#include <cmath>
#include <numbers>

using namespace geode::prelude;

namespace battledash {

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

void EdgePlayerIndicator::update(CCNode* hud, CCNode* cube, CCSize size, SpawnSide side, CubeAppearance const& selected,
    bool flying) {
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
        paintAvatar(icon, selected, flying);
        appearance = selected;
        jetpack = flying;
        hud->addChild(root, 98);
    }
    if (appearance != selected || jetpack != flying) {
        paintAvatar(icon, selected, flying);
        appearance = selected;
        jetpack = flying;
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

void RainbowTrail::init(CCNode* parent, int z) {
    node = CCDrawNode::create();
    parent->addChild(node, z);
}

void RainbowTrail::clear() {
    count = 0;
    time = 0.f;
    if (node) node->clear();
    if (shine) shine->setVisible(false);
}

void RainbowTrail::update(CCNode* avatar, CubeAppearance const& appearance, bool active, float dt) {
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

void ShieldView::init(CCNode* parent, int z, SpawnSide side, CCSpriteFrame* ring, CCSpriteFrame* arcFrame) {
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

void ShieldView::update(CCNode* avatar, FighterState const& fighter, bool playing, bool invincible) {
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

void ShieldView::block(CombatHit const& hit) {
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

} // namespace battledash
