#include <Geode/Geode.hpp>
#include <Geode/cocos/robtop/mouse_dispatcher/CCMouseDispatcher.h>
#include <Geode/binding/PauseLayer.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/CCKeyboardDispatcher.hpp>
#include <Geode/modify/PlayerObject.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/utils/cocos.hpp>

#include <Windows.h>

#include "ArenaAppearance.hpp"
#include "ArenaAvatarEffects.hpp"
#include "ArenaHitEffects.hpp"
#include "ArenaHud.hpp"
#include "ArenaLevel.hpp"
#include "ArenaResultPopup.hpp"
#include "ArenaRoomUi.hpp"
#include "ArenaSkillEffects.hpp"
#include "ArenaStyle.hpp"
#include "ArenaSwordEffects.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <utility>

using namespace geode::prelude;

namespace battledash {

namespace {

constexpr float MiniCubeScale = 0.6f;
constexpr float JetpackRiderScale = 0.6f;
CCPoint const JetpackRiderOffset{6.f, 4.f};

bool rightButtonHeldInThisWindow() {
    auto const window = GetForegroundWindow();
    if (!window) return false;
    DWORD owner = 0;
    GetWindowThreadProcessId(window, &owner);
    return owner == GetCurrentProcessId() && (GetAsyncKeyState(VK_RBUTTON) & 0x8000) != 0;
}

struct MiniCubeForm {
    void update(PlayerObject* player, bool mini) {
        // Native scale controls movement, jump physics and map collision as well as visuals.
        if (player && (player->m_vehicleSize < 1.f) != mini) {
            player->togglePlayerScale(mini, true);
        }
    }
};

// The global scheduler keeps the heartbeat alive when the PlayLayer is paused.
class ArenaTicker final : public CCNode, public CCMouseDelegate {
public:
    ArenaTicker(std::function<void(float)> callback, std::function<void()> secondaryAction)
        : m_callback(std::move(callback)), m_secondaryAction(std::move(secondaryAction)) {}
    void update(float dt) override { m_callback(dt); }
    bool rightClick(float, float) override {
        m_secondaryAction();
        return false;
    }

private:
    std::function<void(float)> m_callback;
    std::function<void()> m_secondaryAction;
};

} // namespace

} // namespace battledash

class $modify(BattleDashArenaPlayLayer, PlayLayer) {
    struct Fields {
        std::optional<battledash::SpawnSide> spawn;
        CCSize cameraWindow{0.f, 0.f};
        std::shared_ptr<battledash::MatchClient> match;
        battledash::ArenaMap const* bundledMap = nullptr;
        Ref<battledash::ArenaTicker> ticker;
        Ref<battledash::ArenaResultPopup> result;
        Ref<SimplePlayer> remote;
        Ref<SimplePlayer> remoteRider;
        battledash::CubeAppearance localAppearance;
        battledash::CubeAppearance remoteAppearance;
        battledash::CubeAppearance remoteRiderAppearance;
        battledash::SwordView localSword;
        battledash::SwordView remoteSword;
        battledash::RainbowTrail localRainbow;
        battledash::RainbowTrail remoteRainbow;
        battledash::EdgePlayerIndicator peerIndicator;
        bool localInvisible = false;
        bool localJetpack = false;
        bool freeModeBeforeJetpack = false;
        bool remoteJetpack = false;
        battledash::MiniCubeForm localMini;
        battledash::SkillHud skillHud;
        battledash::EquippedSkillHud equippedHud;
        std::array<battledash::EquippedCastView, 2> castViews;
        battledash::JetpackEffects jetpackEffects;
        CCDrawNode* jetpackAim = nullptr;
        CCLabelBMFont* jetpackPrompt = nullptr;
        CCDrawNode* freezeEffects = nullptr;
        bool pinnedByFreeze = false;
        CCDrawNode* localTeamMarker = nullptr;
        CCDrawNode* remoteTeamMarker = nullptr;
        battledash::ShieldView localShield;
        battledash::ShieldView remoteShield;
        battledash::FighterHud localHud;
        battledash::FighterHud remoteHud;
        battledash::ScoreHud scoreHud;
        battledash::ArenaHitEffects hitEffects;
        CCLabelBMFont* status = nullptr;
        std::uint32_t round = 0;
        std::uint32_t jump = 0;
        std::uint32_t life = 0;
        std::uint32_t peerLife = 0;
        std::uint32_t localDeathEffect = 0;
        bool ready = false;
        bool playing = false;
        bool grounded = false;
        bool canDoubleJump = false;
        bool groundPressSeen = false;
        bool airPressPending = false;
        bool nativeOrbUsed = false;
        bool defeated = false;
        bool environmentDeath = false;
        float networkLogElapsed = 0.f;
        std::uint32_t poseGeneration = 0;
        bool teleportedLastFrame = false;
    };

    bool init(GJGameLevel* level, bool dontCreateObjects) {
        m_fields->spawn = battledash::arenaSpawn(level);
        m_fields->match = battledash::arenaMatch(level);
        m_fields->bundledMap = battledash::arenaMap(level);
        if (!PlayLayer::init(level, dontCreateObjects)) {
            return false;
        }
        if (auto const side = m_fields->spawn; side && m_player1) {
            if (auto* parent = m_player1->getParent()) {
                if (auto* map = m_fields->bundledMap) {
                    battledash::drawArenaMapMarkers(parent, m_player1->getZOrder() - 1, *map);
                    log::info("BattleDash loaded bundled arena: {}", map->name);
                } else {
                    battledash::addArenaElements(parent, m_player1->getZOrder() - 1);
                    battledash::addSpawnMarker(parent, battledash::SpawnSide::Left, battledash::LeftColor);
                    battledash::addSpawnMarker(parent, battledash::SpawnSide::Right, battledash::RightColor);
                }
                m_fields->localSword.init(parent, m_player1->getZOrder() + 1);
                if (m_fields->match) {
                    auto const otherSide = *side == battledash::SpawnSide::Left
                        ? battledash::SpawnSide::Right : battledash::SpawnSide::Left;
                    m_fields->remoteSword.init(parent, m_player1->getZOrder() + 1);
                    m_fields->localRainbow.init(parent, m_player1->getZOrder() - 1);
                    m_fields->remoteRainbow.init(parent, m_player1->getZOrder() - 1);
                    auto* ring = battledash::makeShieldFrame(false);
                    auto* arc = battledash::makeShieldFrame(true);
                    m_fields->localShield.init(parent, m_player1->getZOrder() + 2, *side, ring, arc);
                    m_fields->remoteShield.init(parent, m_player1->getZOrder() + 2, otherSide, ring, arc);
                    m_fields->localTeamMarker = battledash::makeTeamMarker(*side);
                    m_fields->remoteTeamMarker = battledash::makeTeamMarker(otherSide);
                    addChild(m_fields->localTeamMarker, 98);
                    addChild(m_fields->remoteTeamMarker, 98);
                    m_fields->hitEffects.init(parent, m_player1->getZOrder() + 4);
                    for (auto& castView : m_fields->castViews) castView.init(parent, m_player1->getZOrder() + 3);
                    m_fields->jetpackEffects.init(parent, m_player1->getZOrder() + 4);
                    m_fields->freezeEffects = CCDrawNode::create();
                    parent->addChild(m_fields->freezeEffects, m_player1->getZOrder() + 4);
                }
            }
            log::debug("Arena v{}: {} spawn; platformer={}", battledash::ArenaVersion,
                *side == battledash::SpawnSide::Left ? "left" : "right", m_isPlatformer);
        }
        if (m_fields->match) {
            m_fields->round = m_fields->match->round().number;
            auto* status = CCLabelBMFont::create("Loading both players...", "bigFont.fnt");
            status->setScale(0.45f);
            auto const size = CCDirector::get()->getWinSize();
            m_fields->scoreHud.init(this, 99, size);
            m_fields->skillHud.init(this, 99);
            m_fields->equippedHud.init(this, m_fields->match->equippedSkill());
            status->setPosition({size.width * 0.5f, size.height - 43.f});
            addChild(status, 100);
            m_fields->status = status;
            auto* aim = CCDrawNode::create();
            cocos2d::ccColor4F const gold{1.f, 0.86f, 0.47f, 0.95f};
            aim->drawCircle({}, 7.f, {0.f, 0.f, 0.f, 0.14f}, 0.85f, gold, 28);
            aim->drawSegment({-11.f, 0.f}, {-5.f, 0.f}, 0.75f, gold);
            aim->drawSegment({5.f, 0.f}, {11.f, 0.f}, 0.75f, gold);
            aim->drawSegment({0.f, -11.f}, {0.f, -5.f}, 0.75f, gold);
            aim->drawSegment({0.f, 5.f}, {0.f, 11.f}, 0.75f, gold);
            aim->setVisible(false);
            addChild(aim, 101);
            m_fields->jetpackAim = aim;
            auto* prompt = CCLabelBMFont::create("Press X to transform", "bigFont.fnt");
            prompt->setColor({255, 213, 104});
            prompt->setScale(0.43f);
            prompt->setVisible(false);
            addChild(prompt, 100);
            m_fields->jetpackPrompt = prompt;
        }
        return true;
    }

    void onEnterTransitionDidFinish() {
        PlayLayer::onEnterTransitionDidFinish();
        if (m_fields->match && !m_fields->ticker) {
            auto* ticker = new battledash::ArenaTicker([this](float dt) { updateMatch(dt); }, [this] {
                if (m_isPaused || !m_fields->ready || m_fields->defeated || !m_player1 || m_player1->m_isDead) return;
                auto& match = *m_fields->match;
                if (!match.selfFighter().jetpack()) {
                    match.requestShield();
                } else if (auto const heading = jetpackAimHeading()) {
                    match.requestJetpackShot(*heading);
                }
            });
            ticker->autorelease();
            m_fields->ticker = ticker;
            CCDirector::get()->getScheduler()->scheduleUpdateForTarget(ticker, 0, false);
            CCMouseDispatcher::get()->addDelegate(ticker);
        }
    }

    void onExit() {
        dismissResult();
        if (m_fields->ticker) {
            CCMouseDispatcher::get()->removeDelegate(m_fields->ticker);
            CCDirector::get()->getScheduler()->unscheduleUpdateForTarget(m_fields->ticker);
            m_fields->ticker = nullptr;
        }
        if (m_fields->match) m_fields->match->close();
        PlayLayer::onExit();
    }

    void pauseGame(bool unfocused) {
        if (m_fields->match && (unfocused || m_fields->result)) return;
        PlayLayer::pauseGame(unfocused);
        if (m_isPaused) {
            clearJumpInput();
            if (m_fields->match) m_fields->match->cancelPendingCast();
        }
    }

    void startGame() {
        PlayLayer::startGame();
        if (auto const side = m_fields->spawn; side && m_player1) {
            placeAtSpawn(*side);
            resetDoubleJump();
            m_fields->cameraWindow = CCSize{0.f, 0.f};
            if (m_fields->match) {
                m_player1->releaseAllButtons();
                if (!m_fields->ready) {
                    m_fields->localAppearance = battledash::readLocalAppearance(*m_player1);
                    auto const deathEffect = GameManager::sharedState()->getPlayerDeathEffect();
                    m_fields->localDeathEffect = deathEffect == 0 ? battledash::DefaultDeathEffect
                                                                : static_cast<std::uint32_t>(deathEffect);
                }
                m_fields->ready = true;
            }
        }
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        if (auto const side = m_fields->spawn; side && m_player1) {
            resetDoubleJump();
            placeAtSpawn(*side);
            m_fields->cameraWindow = CCSize{0.f, 0.f};
        }
    }

    void destroyPlayer(PlayerObject* player, GameObject* object) {
        auto* fields = m_fields.self();
        if (!fields->bundledMap || !fields->match || !fields->ready || !player || player != m_player1) {
            PlayLayer::destroyPlayer(player, object);
            return;
        }
        // Geometry Dash handles this collision probe without killing the player.
        // Preserve the native check before translating a collision into a scored death.
        if (object && m_anticheatSpike && object->m_uniqueID == m_anticheatSpike->m_uniqueID) {
            PlayLayer::destroyPlayer(player, object);
            return;
        }
        if (!fields->playing || fields->defeated || player->m_isDead) return;
        // BattleDash uses the relay's death effect and respawn instead of the level restart.
        auto const position = player->getPosition();
        log::debug("BattleDash arena death: life {}, object #{}, position ({:.1f}, {:.1f})",
            fields->life, object ? object->m_objectID : 0, position.x, position.y);
        fields->environmentDeath = true;
        fields->defeated = true;
        resetDoubleJump();
        player->releaseAllButtons();
        player->m_isDead = true;
        player->setVisible(false);
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);
        if (!m_fields->spawn) {
            return;
        }
        if (m_player1 && !pinFrozenPlayer()) {
            if (!m_fields->localJetpack) observeJump();
            if (!m_fields->bundledMap) updatePortals();
        }
        if (m_fields->bundledMap) return;

        auto const window = CCDirector::get()->getWinSize();
        if (window.width == m_fields->cameraWindow.width && window.height == m_fields->cameraWindow.height) {
            return;
        }
        constexpr float FrameWidth = 660.f;
        constexpr float FrameHeight = 340.f;
        auto const zoom = std::min(window.width / FrameWidth, window.height / FrameHeight);
        updateZoom(zoom, 0.f, 0, 1.f, 0, 0);
        updateStaticCameraPos(battledash::classicCameraCenter(), true, true, false, 0.f, 0, 1.f);
        if (m_attemptLabel) {
            m_attemptLabel->setVisible(false);
        }
        m_fields->cameraWindow = window;
    }

    void updatePortals() {
        auto* fields = m_fields.self();
        if (m_isPaused || m_player1->m_isDead || fields->defeated ||
            (fields->match && (!fields->ready || !fields->match->canPlay()))) return;

        auto const position = m_player1->getPosition();
        for (auto const& portal : battledash::classicArenaPortals()) {
            if (std::abs(position.x - portal.entrance.x) > 13.f ||
                std::abs(position.y - portal.entrance.y) > 24.f) continue;
            movePlayerTo(portal.exit);
            fields->localSword.clearEffects();
            m_player1->m_yVelocity = 0.0;
            fields->grounded = false;
            return;
        }
    }

    void placeAtSpawn(battledash::SpawnSide side) {
        auto* map = m_fields->bundledMap;
        movePlayerTo(map ? map->spawn[static_cast<std::size_t>(side)] : battledash::spawnPosition(side));
    }

    void levelComplete() {
        if (!m_fields->bundledMap) PlayLayer::levelComplete();
    }

    void activatePlatformerEndTrigger(EndTriggerGameObject* object, std::vector<int> const& remapKeys) {
        if (!m_fields->bundledMap) PlayLayer::activatePlatformerEndTrigger(object, remapKeys);
    }

    void movePlayerTo(CCPoint const& position) {
        // Platformer integrates this position separately from the sprite transform.
        m_player1->m_position = position;
        m_player1->setPosition(position);
        m_player1->setLastPosition(position);
    }

    std::optional<float> jetpackAimHeading() {
        auto* parent = m_player1 ? m_player1->getParent() : nullptr;
        if (!parent) return std::nullopt;
        auto const aim = parent->convertToNodeSpace(geode::cocos::getMousePos());
        auto const delta = aim - m_player1->getPosition();
        if (std::hypot(delta.x, delta.y) <= 0.1f) return std::nullopt;
        return std::atan2(delta.y, delta.x);
    }

    bool pinFrozenPlayer() {
        auto* fields = m_fields.self();
        bool const frozen = fields->match && fields->match->frozen(true) && !fields->defeated &&
            m_player1 && !m_player1->m_isDead;
        if (!frozen) {
            fields->pinnedByFreeze = false;
            return false;
        }
        if (!fields->pinnedByFreeze) {
            fields->pinnedByFreeze = true;
            m_player1->releaseAllButtons();
            resetDoubleJump();
        }
        auto const& pose = fields->match->frozenPose();
        bool const inverted = (pose.flags & battledash::AvatarState::Inverted) != 0;
        if (inverted != m_player1->m_isUpsideDown) flipGravity(m_player1, inverted, true);
        m_player1->m_yVelocity = 0;
        m_player1->m_platformerXVelocity = 0;
        movePlayerTo({pose.x, pose.y});
        m_player1->setRotation(pose.rotation);
        return true;
    }

    void clearJumpInput() {
        m_fields->groundPressSeen = false;
        m_fields->airPressPending = false;
        m_fields->nativeOrbUsed = false;
    }

    void resetDoubleJump() {
        m_fields->grounded = false;
        m_fields->canDoubleJump = false;
        clearJumpInput();
    }

    void onFreshJumpPress() {
        auto* fields = m_fields.self();
        if (m_isPaused || fields->defeated || fields->localJetpack || m_player1->m_isDead || !fields->match->canPlay()) return;
        if (m_player1->m_isOnGround && !fields->groundPressSeen) {
            fields->canDoubleJump = false;
            fields->grounded = fields->groundPressSeen = true;
            return;
        }
        fields->airPressPending = true;
        fields->nativeOrbUsed = false;
    }

    void onNativeOrbUsed() {
        m_fields->nativeOrbUsed = m_fields->airPressPending;
    }

    void observeJump() {
        auto* fields = m_fields.self();
        bool const grounded = m_player1->m_isOnGround;
        // Use native takeoff so buffered/held jumps work and walking off a step stays unarmed.
        auto const awayFromGround = m_player1->m_isUpsideDown ? -m_player1->m_yVelocity : m_player1->m_yVelocity;
        bool const tookOff = fields->grounded && !grounded && awayFromGround > 0.0;
        fields->grounded = grounded;
        bool const airPress = fields->airPressPending;
        bool const mapOrbWon = fields->nativeOrbUsed;
        clearJumpInput();
        if (m_player1->m_isDead || fields->defeated || !fields->match || !fields->match->canPlay()) return;
        if (grounded) {
            fields->canDoubleJump = false;
            return;
        }
        if (tookOff) {
            ++fields->jump;
            fields->canDoubleJump = true;
        }
        if (!airPress || !fields->canDoubleJump) return;
        if (mapOrbWon) {
            log::debug("BattleDash map Orb used; double jump still available (jump {})", fields->jump);
            return;
        }
        auto const position = m_player1->getPosition();
        auto const previousVelocity = m_player1->m_yVelocity;
        // Match the native yellow Orb impulse for regular and mini Cubes.
        auto const impulse = static_cast<float>(m_player1->m_yStart) *
            (m_player1->m_vehicleSize < 1.f ? 0.8f : 1.f);
        m_player1->boostPlayer(m_player1->m_isUpsideDown ? -impulse : impulse);
        m_player1->m_ringJumpedSincePress = true;
        m_player1->m_jumpBuffered = false;
        fields->canDoubleJump = false;
        log::debug("BattleDash double jump {} at ({:.1f}, {:.1f}); velocity {:.2f} -> {:.2f}",
            fields->jump, position.x, position.y, previousVelocity, m_player1->m_yVelocity);
    }

    void applyFighter(battledash::FighterState const& fighter) {
        auto* fields = m_fields.self();
        if (!m_player1) return;
        if (fighter.life != fields->life) {
            fields->life = fighter.life;
            restoreAtSpawn();
        } else if (fighter.health == 0) {
            fields->environmentDeath = false;
            if (!fields->defeated) m_player1->releaseAllButtons();
            fields->defeated = true;
            resetDoubleJump();
            m_player1->setVisible(false);
        }
    }

    void setLocalJetpack(bool active) {
        auto* fields = m_fields.self();
        if (!m_player1 || fields->localJetpack == active) return;
        auto const position = m_player1->getPosition();
        fields->localJetpack = active;
        resetDoubleJump();
        fields->localSword.clearEffects();
        m_player1->m_jumpBuffered = false;
        if (active) {
            // Ship collision uses portal flight bounds unless free mode is enabled.
            fields->freeModeBeforeJetpack = m_gameState.m_isFreeMode;
            m_gameState.m_isFreeMode = true;
        }
        m_player1->switchedToMode(active ? GameObjectType::ShipPortal : GameObjectType::CubePortal);
        m_player1->toggleFlyMode(active, true);
        movePlayerTo(position);
        if (active) {
            fields->jetpackEffects.transform(true, position);
        } else {
            m_gameState.m_isFreeMode = fields->freeModeBeforeJetpack;
            m_player1->m_yVelocity = 0.0;
        }
    }

    void restoreAtSpawn() {
        m_fields->defeated = false;
        m_fields->environmentDeath = false;
        m_fields->localSword.clearEffects();
        m_fields->localRainbow.clear();
        resetDoubleJump();
        if (!m_player1) return;
        m_player1->m_isDead = false;
        setLocalJetpack(false);
        updateMiniCube();
        m_player1->releaseAllButtons();
        if (m_player1->m_isUpsideDown) flipGravity(m_player1, false, true);
        m_player1->m_yVelocity = 0.0;
        m_player1->m_platformerXVelocity = 0.0;
        m_player1->setRotation(0.f);
        placeAtSpawn(*m_fields->spawn);
        m_player1->setVisible(true);
    }

    void dismissResult(bool resumeGame = false) {
        if (!m_fields->result) return;
        m_fields->result->dismiss(resumeGame);
        m_fields->result = nullptr;
    }

    void resumeArenaIfPaused() {
        if (m_isPaused) {
            auto* pause = getChildByType<PauseLayer>();
            if (!pause && getParent()) pause = getParent()->getChildByType<PauseLayer>();
            if (pause) pause->onResume(nullptr);
            else PlayLayer::resume();
        }
    }

    void prepareRound(std::uint32_t number) {
        dismissResult(true);
        resumeArenaIfPaused();
        m_fields->round = number;
        m_fields->jump = m_fields->life = m_fields->peerLife = 0;
        m_fields->hitEffects.clear();
        m_fields->remoteSword.clearEffects();
        m_fields->remoteRainbow.clear();
        m_fields->jetpackEffects.transformations = {};
        m_fields->localHud.displayedHealth.reset();
        m_fields->remoteHud.displayedHealth.reset();
        restoreAtSpawn();
        if (m_fields->remote) m_fields->remote->setVisible(false);
        m_fields->ready = m_player1 != nullptr;
    }

    void updateResult(battledash::MatchClient& match) {
        bool const finished = match.phase() == battledash::RoomPhase::Finished;
        if ((finished || battledash::isRoomError(match.phase())) && !m_fields->result) {
            resumeArenaIfPaused();
            auto* popup = battledash::ArenaResultPopup::create(match, [this] {
                dismissResult();
                PlayLayer::onQuit();
            }, [this] {
                m_fields->match->requestRematch();
                m_fields->result->refresh(*m_fields->match);
            }, [this] {
                dismissResult();
                battledash::reopenRoomBrowserOnReturn();
                PlayLayer::onQuit();
            });
            if (popup) {
                m_fields->result = popup;
                popup->refresh(match);
                popup->show();
                if (finished) {
                    auto const score = match.score();
                    log::info("BattleDash round {} finished: {} - {}", match.round().number, score.left, score.right);
                } else {
                    log::info("BattleDash match ended: {}", battledash::matchEndMessage(match));
                }
            }
        }
        if (m_fields->result) m_fields->result->refresh(match);
    }

    void updateMatch(float dt) {
        using battledash::AvatarState;
        using battledash::RoomPhase;
        auto* fields = m_fields.self();
        auto& match = *fields->match;
        auto const& localAppearance = fields->localAppearance;
        auto const vehicleIcon = static_cast<std::uint32_t>(std::max(1, GameManager::sharedState()->getPlayerJetpack()));
        auto activeAppearance = localAppearance;
        if (fields->localJetpack) activeAppearance.icon = vehicleIcon;
        AvatarState avatar;
        battledash::JetpackAppearance jetpackAppearance;
        if (m_player1 && fields->ready) {
            if (m_player1->m_wasTeleported && !fields->teleportedLastFrame) ++fields->poseGeneration;
            fields->teleportedLastFrame = m_player1->m_wasTeleported;
            auto const position = m_player1->getPosition();
            avatar = {position.x, position.y, m_player1->getRotation(),
                activeAppearance.icon, activeAppearance.primary, activeAppearance.secondary,
                m_player1->m_isDead || fields->defeated || !m_player1->isVisible() ? 0u : AvatarState::Visible};
            if (avatar.flags && m_player1->m_isUpsideDown) avatar.flags |= AvatarState::Inverted;
            // Platformer reverses the player node; the vehicle sprite's flip flag need not change.
            jetpackAppearance = {localAppearance.icon, vehicleIcon, m_player1->m_isGoingLeft};
        }
        auto const heldHeading = fields->localJetpack && !m_isPaused && !fields->defeated &&
            (avatar.flags & AvatarState::Visible) && battledash::rightButtonHeldInThisWindow()
            ? jetpackAimHeading() : std::nullopt;
        match.setJetpackTrigger(heldHeading.has_value(), heldHeading.value_or(0.f));
        match.tick(fields->ready ? fields->round : 0, avatar, fields->jump, fields->life,
            localAppearance.glow, fields->localDeathEffect, fields->environmentDeath, fields->poseGeneration, jetpackAppearance);
        auto const phase = match.phase();
        fields->networkLogElapsed += dt;
        if (fields->networkLogElapsed >= 1.f) {
            fields->networkLogElapsed = 0.f;
            auto const sample = match.sampleDiagnostics();
            if (Mod::get()->getSettingValue<bool>("network-diagnostics")) {
                log::info("BattleDash network send={:.1f} Hz receive={:.1f} Hz roundTrip={:.1f} ms "
                    "arrivalJitter={:.1f} ms replyAge={:.1f} ms sequenceGaps={}",
                    sample.sendHz, sample.replyHz, sample.roundTripMs, sample.arrivalJitterMs,
                    sample.replyAgeMs, sample.sequenceGaps);
            }
        }
        if (match.round().number != fields->round) prepareRound(match.round().number);
        bool const playing = match.canPlay();
        if (playing && !fields->playing) {
            log::info("BattleDash LAN started on the {} side", *fields->spawn == battledash::SpawnSide::Left ? "left" : "right");
        } else if (!playing && fields->playing && m_player1) {
            m_player1->releaseAllButtons();
            resetDoubleJump();
        }
        fields->playing = playing;
        bool const roomError = battledash::isRoomError(phase);
        bool const finished = phase == RoomPhase::Finished;
        auto const size = CCDirector::get()->getWinSize();
        fields->scoreHud.update(match.score(), !roomError || fields->result, size);
        if (playing || finished) applyFighter(match.selfFighter());
        setLocalJetpack(playing && !fields->defeated && match.selfFighter().jetpack());
        fields->jetpackAim->setVisible(fields->localJetpack && !m_isPaused);
        if (fields->localJetpack) fields->jetpackAim->setPosition(convertToNodeSpace(geode::cocos::getMousePos()));
        fields->jetpackPrompt->setPosition({size.width * 0.5f, size.height - 76.f});
        fields->jetpackPrompt->setVisible(playing && !fields->defeated && !m_isPaused &&
            !fields->localJetpack && match.jetpackReady());
        pinFrozenPlayer();
        updateResult(match);
        fields->status->setPosition({size.width * 0.5f, size.height - (playing ? 74.f : 43.f)});
        fields->status->setVisible(!fields->result && (!playing || fields->defeated));
        if (roomError) {
            fields->status->setString(battledash::roomError(phase));
        } else if (phase == RoomPhase::Countdown) {
            auto const count = std::clamp(static_cast<int>(std::ceil(match.countdownSeconds())), 1, 3);
            fields->status->setString(count == 3 ? "3" : count == 2 ? "2" : "1");
        } else if (!playing) {
            fields->status->setString("Loading both players...");
        } else if (fields->defeated) {
            fields->status->setString("Respawning...");
        }
        auto const ownSide = *fields->spawn;
        auto const otherSide = ownSide == battledash::SpawnSide::Left ? battledash::SpawnSide::Right : battledash::SpawnSide::Left;
        auto const peerLife = match.peerFighter().life;
        auto const& self = match.selfFighter();
        auto const& peer = match.peerFighter();
        auto const& peerJetpack = match.peerJetpackAppearance();
        auto peerAppearance = match.peerAppearance();
        auto peerCubeAppearance = peerAppearance;
        if (peerJetpack.cubeIcon) peerCubeAppearance.icon = peerJetpack.cubeIcon;
        if (!peer.jetpack()) peerAppearance = peerCubeAppearance;
        else if (peerJetpack.vehicleIcon) peerAppearance.icon = peerJetpack.vehicleIcon;
        bool const skillsVisible = phase == RoomPhase::Playing;
        auto const activeKind = [skillsVisible](battledash::SkillState const& skill) {
            return skillsVisible && skill.secondsLeft() > 0.f ? skill.kind : battledash::ArenaSkill::None;
        };
        auto const selfSkill = activeKind(self.skill);
        auto const peerSkill = activeKind(peer.skill);
        bool const selfFast = selfSkill == battledash::ArenaSkill::SuperSpeed;
        bool const peerFast = peerSkill == battledash::ArenaSkill::SuperSpeed;
        bool const selfInvisible = selfSkill == battledash::ArenaSkill::Invisible && self.health;
        bool const peerInvisible = peerSkill == battledash::ArenaSkill::Invisible && peer.health;
        if (m_player1 && (selfInvisible || fields->localInvisible)) {
            m_player1->setOpacity(selfInvisible ? 0 : 255);
        }
        fields->localInvisible = selfInvisible;
        std::array<battledash::SkillState, 2> skillStates;
        skillStates[static_cast<std::size_t>(ownSide)] = self.skill;
        skillStates[static_cast<std::size_t>(otherSide)] = peer.skill;
        fields->skillHud.update(size, skillsVisible, match.skillRefreshSeconds(), skillStates);
        fields->equippedHud.update(size, ownSide, skillsVisible && !self.jetpack(), match.frozen(true),
            selfFast, match.castCooldownSeconds());
        fields->castViews[0].update(match.cast(true), match.castAge(true), dt);
        fields->castViews[1].update(match.cast(false), match.castAge(false), dt);
        fields->jetpackEffects.update(match.jetpackShots(), match.jetpackSnapshotAge(), dt);
        updateMiniCube();
        auto const peerPose = match.renderedPeer();
        updateRemote(peerPose.avatar, peerAppearance, dt, peerLife != fields->peerLife || match.frozen(false),
            peerSkill == battledash::ArenaSkill::MiniCube, peer.jetpack(), peerPose.jetpackAppearance);
        if (fields->remote) fields->remote->setOpacity(peerInvisible ? 0 : 255);
        fields->peerIndicator.update(this, playing && !peerInvisible && peer.health ? fields->remote.data() : nullptr,
            size, otherSide, peerAppearance, peer.jetpack());
        if (auto* ice = fields->freezeEffects) {
            ice->clear();
            auto const drawIce = [ice](CCNode* avatar, bool frozen) {
                if (!avatar || !avatar->isVisible() || !frozen) return;
                auto const p = avatar->getPosition();
                float const half = 20.f * std::abs(avatar->getScaleX());
                CCPoint corners[]{{p.x - half, p.y - half}, {p.x + half, p.y - half},
                    {p.x + half, p.y + half}, {p.x - half, p.y + half}};
                ice->drawPolygon(corners, 4, {0.18f, 0.63f, 0.96f, 0.25f}, 1.3f, {0.54f, 0.88f, 1.f, 0.9f});
                ice->drawSegment(corners[3], {p.x - half * 0.2f, p.y + half * 0.2f}, 0.8f, {0.7f, 0.95f, 1.f, 0.8f});
            };
            drawIce(m_player1, !selfInvisible && match.frozen(true));
            drawIce(fields->remote, !peerInvisible && match.frozen(false));
        }
        fields->peerLife = peerLife;
        std::array<battledash::ArenaHitEffects::FighterView, 2> fighters{};
        fighters[static_cast<std::size_t>(ownSide)] = {m_player1, fields->life, localAppearance};
        fighters[static_cast<std::size_t>(otherSide)] = {fields->remote, peerLife, peerCubeAppearance};
        if (roomError) fields->hitEffects.clear();
        else fields->hitEffects.update(match.hits(), fighters);
        bool const showSwordEffects = playing || phase == RoomPhase::Countdown;
        bool const selfFrozen = match.frozen(true);
        bool const peerFrozen = match.frozen(false);
        fields->localRainbow.update(m_player1, localAppearance,
            playing && selfFast && !selfFrozen && self.health && !fields->defeated, dt);
        fields->remoteRainbow.update(fields->remote, peerAppearance, playing && peerFast && !peerFrozen && peer.health, dt);
        fields->localSword.update(selfFast || self.jetpack() ? nullptr : m_player1, ownSide, selfFrozen ? 1.f : self.swingProgress(),
            selfFrozen ? battledash::ArenaSkill::None : selfSkill, match.lobby().swordSkin(ownSide), dt,
            showSwordEffects && !fields->defeated && m_player1 && !m_player1->m_isDead, playing && !selfFrozen);
        fields->remoteSword.update(peerFast || peer.jetpack() ? nullptr : fields->remote.data(), otherSide, peerFrozen ? 1.f : peer.swingProgress(),
            peerFrozen ? battledash::ArenaSkill::None : peerSkill, match.lobby().swordSkin(otherSide), dt,
            showSwordEffects && (phase == RoomPhase::Countdown || peer.health > 0), playing && !peerFrozen);
        fields->localShield.update(m_player1, self, playing, selfSkill == battledash::ArenaSkill::InvincibleShield);
        fields->remoteShield.update(fields->remote, peer, playing, peerSkill == battledash::ArenaSkill::InvincibleShield);
        for (auto const& hit : match.hits()) {
            if (!hit.blocked()) continue;
            bool const local = hit.victim() == ownSide;
            if (hit.life == (local ? self.life : peer.life)) {
                (local ? fields->localShield : fields->remoteShield).block(hit);
            }
        }
        battledash::poseTeamMarker(fields->localTeamMarker, roomError || selfInvisible ? nullptr : m_player1,
            m_player1 && m_player1->m_isUpsideDown);
        battledash::poseTeamMarker(fields->remoteTeamMarker, peerInvisible ? nullptr : fields->remote.data(),
            (peerPose.avatar.flags & AvatarState::Inverted) != 0);
        bool const showHealth = phase == RoomPhase::Countdown || playing || finished;
        if (showHealth) {
            activeAppearance.icon = self.jetpack() ? vehicleIcon : localAppearance.icon;
            fields->localHud.update(this, ownSide, size, activeAppearance, self);
            fields->remoteHud.update(this, otherSide, size, peerAppearance, peer);
        }
        fields->localHud.updateShield(ownSide, match.shieldCooldownProgress(),
            !self.jetpack() && (playing || phase == RoomPhase::Countdown));
        fields->localHud.updateNetwork(match.networkFor(ownSide));
        fields->remoteHud.updateNetwork(match.networkFor(otherSide));
        if (fields->localHud.root) fields->localHud.root->setVisible(showHealth || fields->result);
        if (fields->remoteHud.root) fields->remoteHud.root->setVisible(showHealth || fields->result);
    }

    void updateMiniCube() {
        auto const& match = *m_fields->match;
        auto const& skill = match.selfFighter().skill;
        m_fields->localMini.update(m_player1, match.phase() == battledash::RoomPhase::Playing &&
            skill.kind == battledash::ArenaSkill::MiniCube && skill.secondsLeft() > 0.f);
    }

    void updateRemote(battledash::AvatarState const& avatar, battledash::CubeAppearance const& appearance,
        float dt, bool respawned, bool mini, bool jetpack, battledash::JetpackAppearance const& jetpackAppearance) {
        auto* fields = m_fields.self();
        auto* parent = m_player1 ? m_player1->getParent() : nullptr;
        if (!parent || !(avatar.flags & battledash::AvatarState::Visible)) {
            if (fields->remote) fields->remote->setVisible(false);
            return;
        }

        bool const created = !fields->remote;
        if (created) {
            fields->remote = SimplePlayer::create(battledash::stockCubeIcon(appearance.icon));
            if (!fields->remote) return;
            parent->addChild(fields->remote, m_player1->getZOrder());
        }
        auto& remote = fields->remote;
        bool const changedForm = fields->remoteJetpack != jetpack;
        if (created || fields->remoteAppearance != appearance || changedForm) {
            if (jetpack && !fields->remoteJetpack) fields->jetpackEffects.transform(false, {avatar.x, avatar.y});
            battledash::paintAvatar(remote, appearance, jetpack);
            fields->remoteAppearance = appearance;
            fields->remoteJetpack = jetpack;
        }
        if (jetpack) {
            auto riderAppearance = appearance;
            riderAppearance.icon = jetpackAppearance.cubeIcon ? jetpackAppearance.cubeIcon : 1;
            if (!fields->remoteRider) {
                fields->remoteRider = SimplePlayer::create(battledash::stockCubeIcon(riderAppearance.icon));
                if (fields->remoteRider) {
                    fields->remoteRider->setScale(battledash::JetpackRiderScale);
                    remote->addChild(fields->remoteRider, -1);
                    battledash::paintAvatar(fields->remoteRider, riderAppearance);
                    fields->remoteRiderAppearance = riderAppearance;
                }
            } else if (fields->remoteRiderAppearance != riderAppearance) {
                battledash::paintAvatar(fields->remoteRider, riderAppearance);
                fields->remoteRiderAppearance = riderAppearance;
            }
            if (fields->remoteRider && remote->m_firstLayer) {
                fields->remoteRider->setPosition(remote->m_firstLayer->getPosition() + battledash::JetpackRiderOffset);
            }
        }
        if (fields->remoteRider) fields->remoteRider->setVisible(jetpack);

        auto const current = remote->getPosition();
        bool const teleported = std::hypot(avatar.x - current.x, avatar.y - current.y) > battledash::PortalSnapDistance;
        if (respawned || teleported) {
            fields->remoteSword.clearEffects();
            fields->remoteRainbow.clear();
        }
        // The Jetpack pose already comes from the network interpolation buffer.
        bool const snap = jetpack || changedForm || created || respawned || !remote->isVisible() || teleported;
        float const smoothing = Mod::get()->getSettingValue<bool>("legacy-remote-smoothing") ? 18.f : 40.f;
        auto const blend = snap ? 1.f : 1.f - std::exp(-smoothing * std::clamp(dt, 0.f, 0.1f));
        remote->setPosition({current.x + (avatar.x - current.x) * blend, current.y + (avatar.y - current.y) * blend});
        auto const angle = remote->getRotation();
        remote->setRotation(snap ? avatar.rotation : angle + std::remainder(avatar.rotation - angle, 360.f) * blend);
        float const scale = mini ? battledash::MiniCubeScale : 1.f;
        remote->setScaleX(jetpack && jetpackAppearance.facingLeft ? -scale : scale);
        remote->setScaleY((avatar.flags & battledash::AvatarState::Inverted) ? -scale : scale);
        remote->setVisible(true);
    }
};

class $modify(BattleDashArenaKeyboard, CCKeyboardDispatcher) {
    bool dispatchKeyboardMSG(enumKeyCodes key, bool down, bool repeat, double timestamp) {
        if ((key == KEY_E || key == KEY_X) && down && !repeat) {
            if (auto* play = PlayLayer::get(); play && battledash::arenaMatch(play->m_level)) {
                auto* fields = static_cast<BattleDashArenaPlayLayer*>(play)->m_fields.self();
                if (!play->m_isPaused && !fields->result && fields->ready && !fields->defeated &&
                    play->m_player1 && !play->m_player1->m_isDead) {
                    if (key == KEY_X) fields->match->requestJetpack();
                    else fields->match->requestCast();
                }
            }
        }
        // Keep the native top delegate in place for movement, pause and key releases.
        return CCKeyboardDispatcher::dispatchKeyboardMSG(key, down, repeat, timestamp);
    }
};

class $modify(BattleDashArenaJumpInput, PlayerObject) {
    BattleDashArenaPlayLayer* arenaPlayLayer() {
        auto* play = PlayLayer::get();
        if (!play || m_gameLayer != play || play->m_player1 != this || !battledash::arenaMatch(play->m_level)) {
            return nullptr;
        }
        return static_cast<BattleDashArenaPlayLayer*>(play);
    }

    void update(float dt) {
        if (auto* play = arenaPlayLayer(); play && play->pinFrozenPlayer()) return;
        PlayerObject::update(dt);
    }

    void updateMove(float dt) {
        // Platformer derives its horizontal target velocity from playerSpeed in updateMove.
        // Keep the map's speed setting available to jumps, portals and subsequent steps.
        auto* play = m_isPlatformer && !m_isDead ? arenaPlayLayer() : nullptr;
        if (play) {
            if (play->pinFrozenPlayer()) return;
            play->updateMiniCube();
            auto const& match = *play->m_fields->match;
            auto const& fighter = match.selfFighter();
            if (match.phase() == battledash::RoomPhase::Playing && fighter.health &&
                fighter.skill.kind == battledash::ArenaSkill::SuperSpeed && fighter.skill.secondsLeft() > 0.f) {
                float const speed = m_playerSpeed;
                m_playerSpeed = speed * 2.f;
                PlayerObject::updateMove(dt);
                m_playerSpeed = speed;
                return;
            }
        }
        PlayerObject::updateMove(dt);
    }

    bool pushButton(PlayerButton button) {
        if (auto* play = arenaPlayLayer(); play && play->m_fields->match->frozen(true)) return false;
        if (button == PlayerButton::Jump) {
            auto const held = m_holdingButtons.find(static_cast<int>(button));
            if (held == m_holdingButtons.end() || !held->second) {
                if (auto* play = arenaPlayLayer()) play->onFreshJumpPress();
            }
        }
        return PlayerObject::pushButton(button);
    }

    void ringJump(RingObject* object, bool skipCheck) {
        if (auto* play = arenaPlayLayer(); play && play->m_fields->match->frozen(true)) return;
        bool const usedRing = m_usedRingThisStep;
        bool const jumped = m_ringJumpedSincePress;
        PlayerObject::ringJump(object, skipCheck);
        if ((!usedRing && m_usedRingThisStep) || (!jumped && m_ringJumpedSincePress)) {
            if (auto* play = arenaPlayLayer()) play->onNativeOrbUsed();
        }
    }
};

class $modify(BattleDashArenaInput, GJBaseGameLayer) {
    void handleButton(bool down, int button, bool isPlayer1) {
        if (down) {
            auto* play = PlayLayer::get();
            if (static_cast<GJBaseGameLayer*>(play) == static_cast<GJBaseGameLayer*>(this)) {
                if (auto match = battledash::arenaMatch(play->m_level);
                    match && (!match->canPlay() || match->selfFighter().health == 0 || match->frozen(true) ||
                        (play->m_player1 && play->m_player1->m_isDead))) return;
            }
        }
        GJBaseGameLayer::handleButton(down, button, isPlayer1);
    }
};
