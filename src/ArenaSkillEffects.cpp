#include "ArenaSkillEffects.hpp"

#include <Geode/Geode.hpp>

#include <algorithm>
#include <cmath>
#include <numbers>

using namespace geode::prelude;

namespace battledash {

CCNode* makeEquippedSkillIcon(LobbySkill skill, float size) {
    if (skill == LobbySkill::Bomb) {
        auto* bomb = CCDrawNode::create();
        bomb->drawDot({}, size * 0.41f, {0.82f, 0.85f, 0.98f, 1.f});
        bomb->drawDot({}, size * 0.34f, {0.13f, 0.16f, 0.25f, 1.f});
        bomb->drawDot({-size * 0.11f, size * 0.13f}, size * 0.07f, {0.60f, 0.69f, 0.90f, 1.f});
        bomb->drawSegment({size * 0.18f, size * 0.29f}, {size * 0.35f, size * 0.45f}, size * 0.06f,
            {1.f, 0.67f, 0.20f, 1.f});
        bomb->drawDot({size * 0.38f, size * 0.48f}, size * 0.10f, {1.f, 0.91f, 0.43f, 1.f});
        return bomb;
    }
    if (skill == LobbySkill::Laser) {
        auto* laser = CCDrawNode::create();
        laser->drawSegment({-size / 2.f, 0.f}, {size / 2.f, 0.f}, size * 0.16f, {0.1f, 0.76f, 1.f, 0.75f});
        laser->drawSegment({-size / 2.f, 0.f}, {size / 2.f, 0.f}, size * 0.06f, {0.86f, 1.f, 1.f, 1.f});
        laser->setRotation(-33.f);
        return laser;
    }
    auto* root = CCNode::create();
    bool const spike = skill == LobbySkill::HomingSpike;
    auto const* frame = spike ? "spike_01_001.png" : "fireball_01_001.png";
    auto* cache = CCSpriteFrameCache::sharedSpriteFrameCache();
    if (!cache->spriteFrameByName(frame)) cache->addSpriteFramesWithFile("GJ_GameSheet.plist");
    if (auto* sprite = CCSprite::createWithSpriteFrameName(frame)) {
        auto const dimensions = sprite->getContentSize();
        sprite->setScale(size / std::max(dimensions.width, dimensions.height));
        root->addChild(sprite);
        if (!spike) {
            sprite->setColor(skill == LobbySkill::FreezeFireball ? ccColor3B{76, 173, 255} : ccColor3B{255, 117, 48});
            if (auto* core = CCSprite::createWithSpriteFrameName("fireball_01_color_001.png")) {
                core->setPosition({dimensions.width / 2.f, dimensions.height / 2.f});
                core->setColor(skill == LobbySkill::FreezeFireball ? ccColor3B{151, 222, 255} : ccColor3B{255, 220, 106});
                sprite->addChild(core);
            }
        }
    }
    return root;
}

void EquippedCastView::init(CCNode* parent, int z) {
    root = CCNode::create();
    beams = CCDrawNode::create();
    root->addChild(beams);
    particles = CCDrawNode::create();
    root->addChild(particles);
    parent->addChild(root, z);
}

void EquippedCastView::drawTrail(CCPoint position, CCPoint direction, float age, int lane) {
    CCPoint const across{-direction.y, direction.x};
    for (int index = 0; index < 8; ++index) {
        float const phase = std::fmod(age * 5.f + index / 8.f, 1.f);
        float const fade = 1.f - phase;
        float const drift = std::sin(index * 2.4f + lane) * (4.f + phase * 10.f);
        auto const point = position - direction * (9.f + phase * 48.f) + across * drift;
        if (skill == LobbySkill::Fireball) {
            particles->drawDot(point, 0.8f + 2.f * fade, {1.f, 0.25f + 0.55f * fade, 0.08f, fade});
        } else if (skill == LobbySkill::HomingSpike) {
            CCPoint shard[]{point + direction * (6.f * fade), point + across * (3.f * fade),
                point - direction * (3.f * fade)};
            particles->drawPolygon(shard, 3, {0.88f, 0.28f, 1.f, fade}, 0.f, {});
        } else {
            ccColor4F const ice{0.64f, 0.93f, 1.f, fade};
            float const radius = 3.5f * fade;
            particles->drawSegment(point - across * radius, point + across * radius, 0.6f, ice);
            particles->drawSegment(point - direction * radius, point + direction * radius, 0.6f, ice);
        }
    }
}

void EquippedCastView::drawBombBlast(CCPoint origin, float age) {
    float const progress = std::clamp(age / BombBlastSeconds, 0.f, 1.f);
    float const fade = 1.f - progress;
    float const radius = BombBlastRadius * (1.f - 0.74f * fade * fade);
    particles->drawDot(origin, radius * 0.84f, {1.f, 0.29f, 0.06f, fade * 0.30f});
    particles->drawDot(origin, radius * 0.50f, {1.f, 0.77f, 0.32f, fade * fade * 0.85f});
    constexpr int rays = 18;
    for (int i = 0; i < rays; ++i) {
        auto const angle = 2.f * std::numbers::pi_v<float> * i / rays;
        auto const next = angle + 2.f * std::numbers::pi_v<float> / rays;
        CCPoint const direction{std::cos(angle), std::sin(angle)};
        particles->drawSegment(origin + direction * radius,
            origin + CCPoint{std::cos(next), std::sin(next)} * radius,
            0.7f + fade, {1.f, 0.79f, 0.38f, fade * 0.82f});
        auto const spark = origin + direction * (radius * (0.73f + (i % 4) * 0.09f));
        particles->drawSegment(spark, spark + direction * (3.f + 8.f * fade), 0.9f,
            {1.f, 0.38f + (i % 3) * 0.20f, 0.09f, fade});
    }
}

void EquippedCastView::update(EquippedCast const& cast, float age, float delta) {
    if (!root) return;
    particles->clear();
    if (!cast.id) {
        root->setVisible(false);
        previousId = 0;
        return;
    }
    bool const laser = cast.skill == LobbySkill::Laser;
    bool const bomb = cast.skill == LobbySkill::Bomb;
    bool const blast = cast.skill == LobbySkill::BombBlast;
    bool const newCast = cast.id != previousId || cast.skill != skill;
    if (newCast || !laser) root->setVisible(true);
    bool const homing = cast.skill == LobbySkill::HomingSpike;
    int const count = homing || bomb ? 1 : cast.skill == LobbySkill::Fireball ? 8 : 4;
    CCPoint const origin{cast.x, cast.y};
    if (cast.skill != skill) {
        for (auto*& node : projectiles) {
            if (node) node->removeFromParent();
            node = nullptr;
        }
        if (!laser && !blast) {
            for (int index = 0; index < count; ++index) {
                projectiles[index] = makeEquippedSkillIcon(cast.skill, homing ? 23.f : 20.f);
                root->addChild(projectiles[index]);
            }
        }
        skill = cast.skill;
    }
    if (blast) {
        if (age < BombBlastSeconds) drawBombBlast(origin, age);
    } else if (bomb) {
        float const horizontal = std::copysign(360.f, std::cos(cast.heading));
        float const vertical = std::copysign(1.f, std::sin(cast.heading));
        auto const positionAt = [&](float time) {
            return origin + CCPoint{horizontal * time, vertical * (390.f * time - 550.f * time * time)};
        };
        projectiles[0]->setVisible(age < BombSeconds);
        projectiles[0]->setPosition(positionAt(age));
        projectiles[0]->setRotation(std::copysign(age * 230.f, horizontal));
        for (int i = 1; age < BombSeconds && i <= 5; ++i) {
            float const delay = i * 0.026f;
            if (age < delay) break;
            particles->drawDot(positionAt(age - delay), 3.f - i * 0.35f, {1.f, 0.54f, 0.15f, 0.70f - i * 0.11f});
        }
    } else if (laser) {
        if (age >= LaserSeconds) root->setVisible(false);
        if (newCast) {
            beams->clear();
            for (auto const direction : {CCPoint{1.f, 0.f}, CCPoint{-1.f, 0.f}, CCPoint{0.f, 1.f}, CCPoint{0.f, -1.f}}) {
                auto const end = origin + direction * 24000.f;
                beams->drawSegment(origin, end, 6.f, {0.14f, 0.71f, 1.f, 0.65f});
                beams->drawSegment(origin, end, 2.f, {0.83f, 1.f, 1.f, 1.f});
            }
        }
        if (age < LaserSeconds) {
            for (auto const direction : {CCPoint{1.f, 0.f}, CCPoint{-1.f, 0.f}, CCPoint{0.f, 1.f}, CCPoint{0.f, -1.f}}) {
                CCPoint const across{-direction.y, direction.x};
                for (int index = 0; index < 16; ++index) {
                    float const phase = std::fmod(age * 2.f + index / 16.f, 1.f);
                    auto const spark = origin + direction * (phase * 900.f) +
                        across * ((index % 2 ? -1.f : 1.f) * (7.f + 7.f * phase));
                    particles->drawSegment(spark, spark + direction * 13.f, 1.f,
                        {0.55f, 0.99f, 1.f, 1.f - phase});
                }
            }
        }
    } else if (homing) {
        spikePosition = previousId != cast.id ? origin :
            spikePosition + (origin - spikePosition) * std::clamp(delta * 24.f, 0.f, 1.f);
        projectiles[0]->setVisible(age < HomingSeconds);
        projectiles[0]->setPosition(spikePosition);
        projectiles[0]->setRotation(90.f - cast.heading * 180.f / std::numbers::pi_v<float>);
        if (age < HomingSeconds) drawTrail(spikePosition, {std::cos(cast.heading), std::sin(cast.heading)}, age, 0);
    } else {
        float const distance = age * FireballSpeed;
        float const range = cast.skill == LobbySkill::FreezeFireball ? FreezeFireballRange : FireballRange;
        for (int index = 0; index < count; ++index) {
            float const angle = std::numbers::pi_v<float> * 2.f * index / count;
            auto* projectile = projectiles[index];
            projectile->setVisible(distance <= range);
            CCPoint const direction{std::cos(angle), std::sin(angle)};
            auto const position = origin + direction * distance;
            projectile->setPosition(position);
            projectile->setRotation(90.f - angle * 180.f / std::numbers::pi_v<float>);
            if (distance <= range) drawTrail(position, direction, age, index);
        }
    }
    beams->setVisible(laser);
    previousId = cast.id;
}

void JetpackEffects::init(CCNode* parent, int z) {
    particles = CCDrawNode::create();
    parent->addChild(particles, z);
    for (auto*& projectile : projectiles) {
        // The screenshot matches the rounded stock fireball and its color overlay.
        projectile = makeEquippedSkillIcon(LobbySkill::Fireball, 27.f);
        projectile->setVisible(false);
        parent->addChild(projectile, z + 1);
    }
}

void JetpackEffects::transform(bool local, CCPoint position) {
    transformations[local ? 0 : 1] = {position, 0.50f};
}

void JetpackEffects::update(std::array<JetpackShot, JetpackShotSlots> const& shots, float age, float dt) {
    if (!particles) return;
    particles->clear();
    auto const burst = [this](CCPoint origin, float progress, float size, float phase) {
        float const fade = 1.f - progress;
        float const radius = size * (0.16f + 0.84f * progress);
        particles->drawCircle(origin, radius, {1.f, 0.39f, 0.07f, fade * 0.19f}, 1.2f,
            {1.f, 0.74f, 0.27f, fade * 0.9f}, 24);
        for (int i = 0; i < 14; ++i) {
            auto const angle = 2.f * std::numbers::pi_v<float> * i / 14.f + phase;
            CCPoint const direction{std::cos(angle), std::sin(angle)};
            auto const point = origin + direction * (radius * (0.72f + (i % 4) * 0.14f));
            particles->drawSegment(point, point + direction * (3.f + 5.f * fade), 0.7f + fade,
                {1.f, 0.41f + (i % 3) * 0.19f, 0.10f + fade * 0.30f, fade});
        }
    };
    for (auto& transformation : transformations) {
        if (transformation.remaining <= 0.f) continue;
        auto const progress = 1.f - transformation.remaining * 2.f;
        burst(transformation.origin, progress, 43.f, progress * 1.4f);
        transformation.remaining -= dt;
    }
    for (std::size_t i = 0; i < shots.size(); ++i) {
        auto const& shot = shots[i];
        auto* sprite = projectiles[i];
        float const remaining = shot.remainingMs * 0.001f - age;
        sprite->setVisible(shot.id && !shot.impact && remaining > 0.f);
        if (!shot.id || remaining <= 0.f) continue;
        CCPoint const origin{shot.x, shot.y};
        if (shot.impact) {
            burst(origin, 1.f - remaining / (JetpackShotImpactMs * 0.001f), 29.f, shot.heading);
            continue;
        }
        CCPoint const direction{std::cos(shot.heading), std::sin(shot.heading)};
        CCPoint const cross{-direction.y, direction.x};
        auto const position = origin + direction * (JetpackShotSpeed * std::min(age, 0.034f));
        auto const flight = JetpackShotFlightMs * 0.001f - remaining;
        sprite->setPosition(position);
        sprite->setRotation(flight * 520.f);
        particles->drawDot(position, 13.f, {1.f, 0.32f, 0.06f, 0.23f});
        for (int spark = 0; spark < 11; ++spark) {
            float const tail = std::fmod(flight * 4.f + spark / 11.f, 1.f);
            float const fade = 1.f - tail;
            auto const point = position - direction * (8.f + tail * 37.f) +
                cross * (std::sin(flight * 16.f + spark * 2.4f) * (2.f + tail * 7.f));
            particles->drawDot(point, 0.5f + fade * 2.5f, {1.f, 0.16f + fade * 0.75f, 0.04f + fade * 0.41f, fade});
        }
    }
}

} // namespace battledash
