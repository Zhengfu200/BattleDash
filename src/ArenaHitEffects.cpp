#include "ArenaHitEffects.hpp"
#include "ArenaAppearance.hpp"

#include <Geode/Geode.hpp>
#include <Geode/binding/CCCircleWave.hpp>
#include <Geode/binding/ExplodeItemNode.hpp>
#include <Geode/binding/SimplePlayer.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

using namespace cocos2d;

namespace battledash {
namespace {

constexpr float Turn = std::numbers::pi_v<float> * 2.f;
constexpr float FlashSeconds = 0.17f;
constexpr float SparkSeconds = 0.34f;
constexpr float BlockSeconds = 0.40f;
constexpr float BreakSeconds = 0.64f;

bool playStockDeath(CCNode* layer, CombatHit const& hit, CubeAppearance const& appearance) {
    using namespace geode::prelude;
    auto* files = CCFileUtils::sharedFileUtils();
    if (hit.deathEffect < DefaultDeathEffect || hit.deathEffect > LastStockDeathEffect) return false;
    auto* effect = CCNode::create();
    effect->setPosition({hit.x, hit.y});
    if (hit.deathEffect == DefaultDeathEffect) {
        if (!files->isFileExist(files->fullPathForFilename("explodeEffect.plist", false))) return false;
        auto* particles = CCParticleSystemQuad::create("explodeEffect.plist", false);
        auto* wave = CCCircleWave::create(10.f, 90.f, 0.5f, false, true);
        auto* cube = SimplePlayer::create(stockCubeIcon(appearance.icon));
        auto* texture = CCRenderTexture::create(40, 40);
        if (!particles || !wave || !cube || !texture) return false;
        paintAvatar(cube, appearance);
        cube->setPosition({20.f, 20.f});
        texture->beginWithClear(0.f, 0.f, 0.f, 0.f);
        cube->visit();
        texture->end();
        auto* fragments = ExplodeItemNode::create(texture);
        if (!fragments) return false;
        auto const color = unpackColor(appearance.primary);
        ccColor4F const tint{color.r / 255.f, color.g / 255.f, color.b / 255.f, 1.f};
        particles->setPositionType(kCCPositionTypeGrouped);
        particles->setStartColor(tint);
        particles->setAutoRemoveOnFinish(true);
        wave->m_color = color;
        effect->addChild(particles);
        effect->addChild(wave);
        effect->addChild(fragments);
        fragments->createSprites(3, 3, 0.f, 0.f, 6.f, 3.f, 1.4f, 0.f, tint, tint, false);
        particles->resetSystem();
    } else {
        auto const atlas = fmt::format("PlayerExplosion_{:02}.plist", hit.deathEffect - 1);
        auto const image = fmt::format("PlayerExplosion_{:02}.png", hit.deathEffect - 1);
        if (!files->isFileExist(files->fullPathForFilename(atlas.c_str(), false)) ||
            !files->isFileExist(files->fullPathForFilename(image.c_str(), false))) return false;
        auto* dictionary = CCDictionary::createWithContentsOfFile(atlas.c_str());
        auto* frames = dictionary ? typeinfo_cast<CCDictionary*>(dictionary->objectForKey("frames")) : nullptr;
        if (!frames || frames->count() == 0) return false;
        std::vector<std::string> names;
        auto* keys = frames->allKeys();
        for (unsigned i = 0; i < keys->count(); ++i) {
            auto* key = typeinfo_cast<CCString*>(keys->objectAtIndex(i));
            if (key) names.emplace_back(key->getCString());
        }
        std::sort(names.begin(), names.end());
        auto* cache = CCSpriteFrameCache::sharedSpriteFrameCache();
        cache->addSpriteFramesWithFile(atlas.c_str());
        auto* animationFrames = CCArray::create();
        for (auto const& name : names) {
            auto* frame = cache->spriteFrameByName(name.c_str());
            if (!frame) return false;
            animationFrames->addObject(frame);
        }
        if (animationFrames->count() == 0) return false;
        auto* sprite = CCSprite::createWithSpriteFrame(static_cast<CCSpriteFrame*>(animationFrames->objectAtIndex(0)));
        if (!sprite) return false;
        effect->addChild(sprite);
        sprite->runAction(CCSequence::create(
            CCAnimate::create(CCAnimation::createWithSpriteFrames(animationFrames, 0.045f)),
            CallFuncExt::create([sprite] { sprite->setVisible(false); }), nullptr));
    }
    layer->addChild(effect);
    effect->runAction(CCSequence::create(CCDelayTime::create(2.f),
        CallFuncExt::create([effect] { effect->removeFromParent(); }), nullptr));
    return true;
}

ccColor4F faded(float r, float g, float b, float alpha) {
    return {r * alpha, g * alpha, b * alpha, alpha};
}

CCPoint direction(float angle) {
    return {std::cos(angle), std::sin(angle)};
}

void drawFlash(CCDrawNode& layer, CCPoint center, float angle, float age) {
    ccColor4F const white = faded(1.f, 1.f, 1.f, 0.9f * (1.f - age / FlashSeconds));
    CCPoint points[4];
    for (int i = 0; i < 4; ++i) {
        points[i] = center + direction(angle + Turn * (0.125f + i * 0.25f)) * 20.f;
    }
    layer.drawPolygon(points, 4, white, 0.f, white);
}

void drawSparks(CCDrawNode& layer, CCPoint center, float age, float seed) {
    float const progress = age / SparkSeconds;
    float const alpha = 1.f - progress;
    auto const gold = faded(1.f, 0.78f, 0.29f, alpha);
    for (int i = 0; i < 8; ++i) {
        auto const ray = direction(seed + Turn * i / 8.f);
        float const distance = 14.f + (28.f + 12.f * (i % 3)) * progress;
        auto const tip = center + ray * (distance + 9.f * alpha);
        layer.drawSegment(center + ray * distance, tip, 1.05f, gold);
        layer.drawDot(tip, 1.25f, faded(1.f, 0.98f, 0.84f, alpha));
    }
}

void drawBlock(CCDrawNode& layer, CCPoint contact, float age, float seed) {
    float const progress = age / BlockSeconds;
    float const alpha = 1.f - std::clamp((age - 0.07f) / (BlockSeconds - 0.07f), 0.f, 1.f);
    float const travel = progress * (2.f - progress);
    ccColor4F const transparent{0.f, 0.f, 0.f, 0.f};
    auto const gold = faded(1.f, 0.74f, 0.25f, 0.92f * alpha);
    auto const white = faded(1.f, 0.98f, 0.86f, alpha);
    layer.drawCircle(contact, 5.f + 28.f * travel, transparent, 1.45f * alpha, gold, 32);
    layer.drawCircle(contact, 3.f + 19.f * travel, transparent, 1.05f * alpha, white, 32);

    float const flash = std::max(0.f, 1.f - age / 0.12f);
    if (flash > 0.f) {
        CCPoint diamond[]{contact + CCPoint{-8.f * flash, 0.f}, contact + CCPoint{0.f, -5.f * flash},
            contact + CCPoint{8.f * flash, 0.f}, contact + CCPoint{0.f, 5.f * flash}};
        layer.drawPolygon(diamond, 4, faded(1.f, 0.99f, 0.88f, flash), 0.f, transparent);
    }
    for (int i = 0; i < 7; ++i) {
        auto const ray = direction(seed + Turn * i / 7.f);
        float const distance = 4.f + (18.f + 8.f * (i % 3)) * travel;
        auto const tail = contact + ray * distance + CCPoint{0.f, -6.f * progress * progress};
        auto const tip = tail + ray * (7.f * alpha);
        layer.drawSegment(tail, tip, 1.1f * alpha, gold);
        layer.drawDot(tip, 1.4f * alpha, white);
    }
}

void drawShards(CCDrawNode& layer, CCPoint center, float age, float seed, SpawnSide victim) {
    float const progress = age / BreakSeconds;
    auto const tint = victim == SpawnSide::Left ? faded(0.37f, 0.9f, 1.f, 1.f - progress)
                                               : faded(1.f, 0.63f, 0.31f, 1.f - progress);
    for (int i = 0; i < 7; ++i) {
        float const angle = seed + Turn * i / 7.f;
        auto const offset = direction(angle) * (7.f + (36.f + 10.f * (i % 3)) * progress);
        CCPoint const position = center + offset + CCPoint{0.f, -29.f * progress * progress};
        float const spin = angle + (i % 2 ? -1.f : 1.f) * Turn * progress;
        float const size = (3.4f + 0.8f * (i % 3)) * (1.f - 0.4f * progress);
        CCPoint triangle[]{
            position + direction(spin) * size,
            position + direction(spin + 2.26f) * size,
            position + direction(spin + 4.18f) * size,
        };
        layer.drawPolygon(triangle, 3, tint, 0.f, tint);
    }
}

} // namespace

void ArenaHitEffects::init(CCNode* parent, int z) {
    m_layer = CCDrawNode::create();
    if (m_layer) parent->addChild(m_layer, z);
    m_deathLayer = CCNode::create();
    parent->addChild(m_deathLayer, z + 1);
}

void ArenaHitEffects::clear() {
    m_active.clear();
    if (m_layer) m_layer->clear();
    if (m_deathLayer) m_deathLayer->removeAllChildrenWithCleanup(true);
}

void ArenaHitEffects::update(std::span<CombatHit const> hits, std::array<FighterView, 2> const& fighters) {
    if (!m_layer || (m_active.empty() && hits.empty())) return;
    auto const now = Clock::now();
    auto const ageOf = [now](ActiveHit const& active) {
        return std::chrono::duration<float>(now - active.start).count();
    };
    for (auto const& hit : hits) {
        bool const showShards = !hit.blocked() && hit.lethal() && !playStockDeath(m_deathLayer, hit,
            fighters[static_cast<std::size_t>(hit.victim())].appearance);
        m_active.push_back({hit, now, showShards});
    }
    std::erase_if(m_active, [&](ActiveHit const& active) {
        float const duration = active.hit.blocked() ? BlockSeconds : (active.hit.lethal() ? BreakSeconds : SparkSeconds);
        return ageOf(active) >= duration;
    });
    m_layer->clear();

    for (auto const& active : m_active) {
        auto const& hit = active.hit;
        float const age = ageOf(active);
        float const seed = Turn * static_cast<float>(hit.id % 11) / 11.f;
        CCPoint const impact{hit.x, hit.y};
        if (hit.blocked()) {
            drawBlock(*m_layer, impact, age, seed);
            continue;
        }
        if (age < FlashSeconds) {
            auto const& fighter = fighters[static_cast<std::size_t>(hit.victim())];
            bool const follow = !hit.lethal() && hit.life == fighter.life && fighter.cube && fighter.cube->isVisible();
            auto const position = follow ? fighter.cube->getPosition() : impact;
            float const angle = follow ? -fighter.cube->getRotation() * Turn / 360.f : 0.f;
            drawFlash(*m_layer, position, angle, age);
        }
        if (age < SparkSeconds) drawSparks(*m_layer, impact, age, seed);
        if (active.showShards) drawShards(*m_layer, impact, age, seed, hit.victim());
    }
}

} // namespace battledash
