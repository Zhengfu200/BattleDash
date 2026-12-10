#include "ArenaHud.hpp"
#include "ArenaSkillEffects.hpp"
#include "ArenaStyle.hpp"
#include "ArenaAppearance.hpp"

#include <Geode/Geode.hpp>

#include <algorithm>
#include <cmath>
#include <numbers>

using namespace geode::prelude;

namespace battledash {

namespace {

char const* skillName(ArenaSkill skill) {
    switch (skill) {
        case ArenaSkill::DualSwords: return "Dual Swords";
        case ArenaSkill::MiniCube: return "Mini Cube";
        case ArenaSkill::LongSword: return "Long Sword";
        case ArenaSkill::InvincibleShield: return "Invincible Shield";
        case ArenaSkill::QuadSwords: return "Quad Swords";
        case ArenaSkill::AutoAttack: return "Auto Attack";
        case ArenaSkill::SuperSpeed: return "Super Speed";
        case ArenaSkill::Heal: return "Heal";
        case ArenaSkill::Invisible: return "Invisible";
        default: return "";
    }
}

constexpr ccColor4F Transparent{0.f, 0.f, 0.f, 0.f};

CCSprite* heartHalf(CCSprite* heart, int side) {
    auto rect = heart->getTextureRect();
    bool const rotated = heart->isTextureRectRotated();
    rect.size.width *= 0.5f;
    if (rotated) rect.origin.y += side * rect.size.width;
    else rect.origin.x += side * rect.size.width;
    auto* half = CCSprite::createWithTexture(heart->getTexture());
    half->setTextureRect(rect, rotated, rect.size);
    half->setScale(heart->getScale());
    half->setColor(heart->getColor());
    float const sign = side == 0 ? -1.f : 1.f;
    half->setPosition(heart->getPosition() + CCPoint{sign * rect.size.width * half->getScale() * 0.5f, 0.f});
    return half;
}

void breakHeart(CCSprite* heart, CCNode* fragments, int remaining, int previous) {
    for (int i = remaining; i < previous; ++i) {
        auto* shard = heartHalf(heart, i);
        float const sign = i == 0 ? -1.f : 1.f;
        fragments->addChild(shard);
        auto* flight = CCSpawn::create(CCJumpBy::create(0.32f, {sign * 6.f, -7.f}, 5.f, 1),
            CCRotateBy::create(0.32f, sign * 42.f), CCFadeOut::create(0.32f), nullptr);
        shard->runAction(CCSequence::create(flight, CCRemoveSelf::create(), nullptr));
    }
}

} // namespace

void ScoreHud::init(CCNode* parent, int z, CCSize size) {
    board = CCNode::create();
    board->setPosition({size.width * 0.5f, size.height - TopMargin});
    parent->addChild(board, z);
    auto* panel = CCDrawNode::create();
    CCPoint box[]{{-42.f, -10.f}, {42.f, -10.f}, {42.f, 10.f}, {-42.f, 10.f}};
    panel->drawPolygon(box, 4, {0.035f, 0.075f, 0.15f, 0.95f}, 0.7f, {0.48f, 0.60f, 0.72f, 0.9f});
    board->addChild(panel);

    left = addLabel("0", -23.f, {46, 230, 255});
    addLabel("-", 0.f, {255, 250, 231});
    right = addLabel("0", 23.f, {255, 148, 54});
}

CCLabelBMFont* ScoreHud::addLabel(char const* text, float x, ccColor3B color) {
    auto* label = CCLabelBMFont::create(text, "bigFont.fnt");
    label->setPosition({x, 0.f});
    label->setScale(0.46f);
    label->setColor(color);
    board->addChild(label);
    return label;
}

void ScoreHud::update(ArenaScore score, bool visible, CCSize size) {
    board->setPosition({size.width * 0.5f, size.height - TopMargin});
    board->setVisible(visible);
    if (score == displayed) return;
    left->setString(fmt::format("{}", score.left).c_str());
    right->setString(fmt::format("{}", score.right).c_str());
    displayed = score;
}

void SkillHud::init(CCNode* parent, int z) {
    board = CCNode::create();
    parent->addChild(board, z);
    auto addLabel = [this](CCPoint position, float scale, ccColor3B color) {
        auto* label = CCLabelBMFont::create("", "bigFont.fnt");
        label->setPosition(position);
        label->setScale(scale);
        label->setColor(color);
        board->addChild(label);
        return label;
    };
    countdown = addLabel({0.f, 0.f}, 0.34f, {255, 250, 231});
    skills[0] = addLabel({-62.f, -15.f}, 0.31f, {46, 230, 255});
    skills[1] = addLabel({62.f, -15.f}, 0.31f, {255, 148, 54});
    board->setVisible(false);
}

void SkillHud::update(CCSize size, bool playing, float refresh, std::array<SkillState, 2> const& states) {
    board->setVisible(playing);
    if (!playing) return;
    board->setPosition({size.width * 0.5f, size.height - 39.f});
    auto const seconds = static_cast<int>(std::ceil(refresh));
    if (seconds != displayedCountdown) {
        countdown->setString(fmt::format("Next Skill {}s", seconds).c_str());
        displayedCountdown = seconds;
    }
    for (std::size_t i = 0; i < skills.size(); ++i) {
        auto const remaining = static_cast<int>(std::ceil(states[i].secondsLeft()));
        skills[i]->setVisible(remaining > 0);
        if (remaining > 0 && (remaining != displayedSeconds[i] || states[i].kind != displayedSkills[i])) {
            if (states[i].kind == ArenaSkill::Heal) skills[i]->setString(skillName(states[i].kind));
            else skills[i]->setString(fmt::format("{} {}s", skillName(states[i].kind), remaining).c_str());
            displayedSkills[i] = states[i].kind;
            displayedSeconds[i] = remaining;
        }
    }
}

void FighterHud::init(CCNode* parent, SpawnSide side, CubeAppearance const& avatar) {
    bool const left = side == SpawnSide::Left;
    float const sign = left ? 1.f : -1.f;
    ccColor4F const color = left ? LeftColor : RightColor;
    ccColor4F const background{0.035f, 0.075f, 0.15f, 0.92f};
    root = CCNode::create();
    parent->addChild(root, 99);
    auto* backing = CCDrawNode::create();
    float const start = left ? -13.f : -111.f;
    float const end = left ? 111.f : 13.f;
    CCPoint panel[]{{start, -14.f}, {end, -14.f}, {end, 14.f}, {start, 14.f}};
    backing->drawPolygon(panel, 4, background, 0.7f, color);
    root->addChild(backing);
    CCPoint networkPanel[]{{start, -16.f}, {end, -16.f}, {end, -31.f}, {start, -31.f}};
    backing->drawPolygon(networkPanel, 4, background, 0.5f, color);
    network = CCLabelBMFont::create("-- ms  Unknown", "bigFont.fnt");
    network->setPosition({(start + end) * 0.5f, -23.5f});
    network->setScale(0.29f);
    network->setColor({200, 209, 221});
    root->addChild(network);
    icon = SimplePlayer::create(stockCubeIcon(avatar.icon));
    icon->setScale(0.64f);
    root->addChild(icon);
    appearance = avatar;
    paintAvatar(icon, avatar);
    fragments = CCNode::create();
    root->addChild(fragments, 1);
    for (std::size_t i = 0; i < hearts.size(); ++i) {
        auto* heart = CCSprite::createWithSpriteFrameName("d_heart01_001.png");
        heart->setScale(18.f / heart->getContentSize().width);
        heart->setColor({255, 78, 100});
        heart->setPosition({sign * (28.f + 23.f * i), 0.f});
        root->addChild(heart);
        hearts[i] = heart;
        halfHearts[i] = heartHalf(heart, 0);
        root->addChild(halfHearts[i]);
        halfHearts[i]->setVisible(false);
    }
    goldHeart = CCSprite::createWithSpriteFrameName("d_heart01_001.png");
    goldHeart->setScale(21.f / goldHeart->getContentSize().width);
    goldHeart->setColor({255, 205, 77});
    goldHeart->setPosition({sign * 39.f, 0.f});
    goldHeart->setVisible(false);
    root->addChild(goldHeart);
    jetpackTimer = CCLabelBMFont::create("", "bigFont.fnt");
    jetpackTimer->setColor({255, 221, 111});
    jetpackTimer->setScale(0.46f);
    jetpackTimer->setPosition({sign * 70.f, 0.f});
    jetpackTimer->setVisible(false);
    root->addChild(jetpackTimer);
}

void FighterHud::update(CCNode* parent, SpawnSide side, CCSize size, CubeAppearance const& avatar, FighterState const& fighter) {
    if (!root) init(parent, side, avatar);
    root->setPosition({side == SpawnSide::Left ? 25.f : size.width - 25.f, size.height - 23.f});
    auto const flying = fighter.jetpack();
    if (appearance != avatar || displayedJetpack != flying) {
        paintAvatar(icon, avatar, flying);
        appearance = avatar;
    }
    auto const seconds = fighter.jetpackSecondsLeft();
    if (seconds != displayedJetpackSeconds) {
        jetpackTimer->setString(fmt::format("{}s", seconds).c_str());
        displayedJetpackSeconds = seconds;
    }
    goldHeart->setVisible(flying);
    jetpackTimer->setVisible(flying);
    if (displayedHealth == fighter.health && displayedLife == fighter.life && displayedJetpack == flying) return;
    bool const sameLife = displayedHealth.has_value() && displayedLife == fighter.life && !displayedJetpack && !flying;
    if (!sameLife || fighter.health > *displayedHealth) fragments->removeAllChildrenWithCleanup(true);
    for (std::size_t i = 0; i < hearts.size(); ++i) {
        auto const halves = [i](std::uint32_t health) {
            return std::clamp(static_cast<int>(health) - static_cast<int>(2 * i), 0, 2);
        };
        int const remaining = halves(fighter.health);
        if (sameLife) breakHeart(hearts[i], fragments, remaining, halves(*displayedHealth));
        hearts[i]->setVisible(!flying && remaining == 2);
        halfHearts[i]->setVisible(!flying && remaining == 1);
    }
    displayedHealth = fighter.health;
    displayedLife = fighter.life;
    displayedJetpack = flying;
}

void FighterHud::updateShield(SpawnSide side, float progress, bool visible) {
    if (!root) return;
    if (!visible) {
        if (shield) shield->setVisible(false);
        return;
    }
    if (!shield) {
        shield = CCDrawNode::create();
        shield->setPosition({side == SpawnSide::Left ? 125.f : -125.f, 0.f});
        root->addChild(shield);
    }
    shield->setVisible(true);
    constexpr int steps = 32;
    int const filled = progress >= 1.f ? steps : static_cast<int>(progress * steps);
    if (filled == shieldSteps) return;
    shieldSteps = filled;
    auto const team = side == SpawnSide::Left ? LeftColor : RightColor;
    ccColor4F const background{0.035f, 0.075f, 0.15f, 0.95f};
    ccColor4F const track{0.28f, 0.35f, 0.45f, 1.f};
    CCPoint shape[]{{-4.6f, 3.9f}, {-4.f, -1.8f}, {0.f, -5.6f}, {4.f, -1.8f}, {4.6f, 3.9f}};

    shield->clear();
    shield->drawCircle({0.f, 0.f}, 10.2f, background, 0.65f, track, steps);
    bool const ready = filled == steps;
    shield->drawPolygon(shape, 5, ready ? team : ccColor4F{0.17f, 0.22f, 0.3f, 1.f},
        0.55f, ready ? ccColor4F{0.92f, 1.f, 0.99f, 1.f} : track);
    if (ready) {
        shield->drawCircle({0.f, 0.f}, 10.2f, Transparent, 0.95f, team, steps);
        return;
    }

    CCPoint last{0.f, 10.2f};
    for (int i = 1; i <= filled; ++i) {
        float const angle = 2.f * std::numbers::pi_v<float> * i / steps;
        CCPoint const next{10.2f * std::sin(angle), 10.2f * std::cos(angle)};
        shield->drawSegment(last, next, 0.75f, team);
        last = next;
    }
}

void FighterHud::updateNetwork(NetworkLink link) {
    if (!network || displayedNetwork == link) return;
    displayedNetwork = link;
    char const* status = "Unknown";
    ccColor3B color{200, 209, 221};
    switch (link.status) {
        case LinkStatus::Connected:
            status = "Connected";
            color = {157, 255, 144};
            break;
        case LinkStatus::Unstable:
            status = "Unstable";
            color = {255, 214, 110};
            break;
        case LinkStatus::Disconnected:
            status = "Disconnected";
            color = {255, 132, 115};
            break;
        case LinkStatus::Unknown:
            break;
    }
    auto const text = link.rttMs ? fmt::format("{} ms  {}", link.rttMs, status) : fmt::format("-- ms  {}", status);
    network->setString(text.c_str());
    network->setColor(color);
}

void EquippedSkillHud::init(CCNode* parent, LobbySkill skill) {
    if (skill == LobbySkill::None) return;
    root = CCNode::create();
    auto* icon = makeEquippedSkillIcon(skill, 21.f);
    root->addChild(icon);
    label = CCLabelBMFont::create("E", "bigFont.fnt");
    label->setScale(0.38f);
    label->setAnchorPoint({0.f, 0.5f});
    label->setPosition({17.f, 0.f});
    root->addChild(label);
    parent->addChild(root, 99);
}

void EquippedSkillHud::update(CCSize size, SpawnSide side, bool playing, bool frozen, bool disarmed, float seconds) {
    if (!root) return;
    root->setVisible(playing);
    root->setPosition({side == SpawnSide::Left ? 26.f : size.width - 86.f, 24.f});
    auto const text = disarmed ? std::string("Locked") :
        seconds > 0.f ? fmt::format("E  {:.1f}s", seconds) : std::string("E");
    label->setString(text.c_str());
    label->setColor(frozen ? ccColor3B{150, 226, 255} : disarmed ? ccColor3B{176, 176, 176} : ccColor3B{255, 255, 255});
}

} // namespace battledash
