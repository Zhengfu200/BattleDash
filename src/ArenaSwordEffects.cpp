#include "ArenaSwordEffects.hpp"

#include <Geode/Geode.hpp>

#include <algorithm>
#include <cmath>
#include <iterator>
#include <numbers>
#include <utility>

using namespace geode::prelude;

namespace battledash {

struct SwordEffectStyle {
    SwordSkin skin;
    ccColor4F edge;
    ccColor4F core;
};

namespace {

constexpr float SwordBladeBase = 32.f;
constexpr float SwordBladeTip = 57.f;
constexpr float LongSwordBladeScale = 2.5f;
constexpr float SwordTrailLifetime = 0.12f;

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

} // namespace

void SwordVisual::init(CCNode* parent, int z) {
    root = CCNode::create();
    defaultArt = CCDrawNode::create();
    drawSword(defaultArt, false);
    root->addChild(defaultArt);
    parent->addChild(root, z);
}

void SwordVisual::update(SwordSkin selected, SpawnSide side, bool longSword) {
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

float SwordVisual::tip() const {
    return extended ? SwordBladeBase + LongSwordBladeScale * (SwordBladeTip - SwordBladeBase) : SwordBladeTip;
}

void SwordVisual::clearMotes() {
    moteTime = 0.f;
    if (motes) motes->clear();
}

void SwordVisual::updateMotes(SpawnSide side, int bladeIndex, int bladeCount, float dt) {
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

void SwordVisual::loadSprites(SpawnSide side) {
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

CCPoint SwordTrail::Pose::point(float radius, float offset) const {
    float const radians = -rotation * std::numbers::pi_v<float> / 180.f;
    float const x = std::cos(radians);
    float const y = std::sin(radians);
    return center + CCPoint{x * radius - y * offset, y * radius + x * offset};
}

void SwordTrail::clear() {
    size = 0;
    previousProgress = 1.f;
    wasAutomatic = false;
}

void SwordTrail::addPose(Pose pose) {
    if (size == poses.size()) {
        std::move(poses.begin() + 1, poses.end(), poses.begin());
        --size;
    }
    poses[size++] = pose;
}

void SwordTrail::drawBand(CCDrawNode& node, Pose const& from, Pose const& to, float radius, float offset,
        float fromWidth, float toWidth, ccColor4F color) const {
    CCPoint points[]{from.point(radius - fromWidth, offset), from.point(radius + fromWidth, offset),
        to.point(radius + toWidth, offset), to.point(radius - toWidth, offset)};
    if ((points[1] - points[0]).cross(points[2] - points[0]) < 0.f) std::reverse(std::begin(points), std::end(points));
    node.drawPolygon(points, 4, color, 0.f, color);
}

void SwordTrail::drawSweep(CCDrawNode& node, SwordEffectStyle const& style, Pose const& from, Pose const& to,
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

void SwordTrail::update(CCDrawNode& node, SwordEffectStyle const& style, Pose const& current, float progress,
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

void SwordView::init(CCNode* parent, int z) {
    trailLayer = CCDrawNode::create();
    if (trailLayer) parent->addChild(trailLayer, z);
    for (auto& blade : blades) {
        blade.init(parent, z);
        blade.root->setVisible(false);
    }
}

void SwordView::clearEffects() {
    if (trailLayer) trailLayer->clear();
    for (auto& trail : trails) trail.clear();
    for (auto& blade : blades) blade.clearMotes();
}

void SwordView::update(CCNode* avatar, SpawnSide side, float swing, ArenaSkill skill, SwordSkin skin,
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

} // namespace battledash
