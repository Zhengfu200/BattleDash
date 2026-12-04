#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>

#include "RelayClient.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <unordered_map>

using namespace geode::prelude;
using namespace std::chrono_literals;

namespace {

using Clock = std::chrono::steady_clock;
using battledash::PlayerState;

struct Ghost {
    Ref<CCDrawNode> node;
    PlayerState target{};
    bool seen = false;
};

std::uint64_t roomKey(std::string const& code, bool mainLevel, int levelID, int levelVersion) {
    auto key = fmt::format("{}/{}/{}/{}", mainLevel ? "main" : "online", levelID, levelVersion, code);
    std::uint64_t hash = 14695981039346656037ull;
    for (unsigned char c : key) {
        hash = (hash ^ c) * 1099511628211ull;
    }
    return hash;
}

CCDrawNode* makeGhost() {
    auto* node = CCDrawNode::create();
    ccColor4F const rim{0.4f, 0.95f, 1.f, 0.9f};
    CCPoint corners[]{{-13.f, -13.f}, {13.f, -13.f}, {13.f, 13.f}, {-13.f, 13.f}};
    CCPoint center[]{{-4.f, -4.f}, {4.f, -4.f}, {4.f, 4.f}, {-4.f, 4.f}};
    node->drawPolygon(corners, 4, {0.12f, 0.65f, 0.8f, 0.35f}, 1.5f, rim);
    node->drawPolygon(center, 4, rim, 0.f, rim);
    return node;
}

} // namespace

class $modify(BattleDashPlayLayer, PlayLayer) {
    struct Fields {
        battledash::RelayClient relay;
        std::unordered_map<std::uint64_t, Ghost> ghosts;
        CCLabelBMFont* status = nullptr;
        Clock::time_point nextSend{};
        std::uint32_t attempt = 0;
        bool active = false;
        bool connected = false;
        std::size_t peerCount = 0;
    };

    bool init(GJGameLevel* level, bool dontCreateObjects) {
        if (!PlayLayer::init(level, dontCreateObjects)) {
            return false;
        }
        auto* mod = Mod::get();
        auto const levelID = level->m_levelID.value();
        if (m_useReplay || dontCreateObjects || levelID <= 0 || level->m_levelType == GJLevelType::Editor ||
            !mod->getSettingValue<bool>("enabled")) {
            return true;
        }

        auto const address = mod->getSettingValue<std::string>("server-address");
        auto const port = mod->getSettingValue<std::int64_t>("server-port");
        auto const code = mod->getSettingValue<std::string>("room-code");
        auto const room = roomKey(code, level->m_levelType == GJLevelType::Main, levelID, level->m_levelVersion);
        auto* fields = m_fields.self();
        fields->status = CCLabelBMFont::create("BattleDash: waiting for relay", "bigFont.fnt");
        fields->status->setAnchorPoint({0.f, 1.f});
        fields->status->setPosition({8.f, CCDirector::sharedDirector()->getWinSize().height - 8.f});
        fields->status->setScale(0.32f);
        addChild(fields->status, 100);

        if (code.empty() || code.size() > 64) {
            fields->status->setString("BattleDash: use a room code of 1-64 bytes");
            return true;
        }
        if (port < 1 || port > 65535 || !fields->relay.open(address, static_cast<std::uint16_t>(port), room)) {
            fields->status->setString("BattleDash: check relay IPv4 and port");
            return true;
        }
        fields->active = true;
        return true;
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);
        auto* fields = m_fields.self();
        if (!fields->active || !m_player1 || !m_player1->getParent()) {
            return;
        }

        auto const now = Clock::now();
        if (now >= fields->nextSend) {
            auto const position = m_player1->getPosition();
            auto const flags = m_player1->m_isDead || !m_player1->isVisible() ? 0u : PlayerState::Visible;
            fields->relay.send({position.x, position.y, m_player1->getRotation(), fields->attempt, flags});
            fields->nextSend = now + 50ms;
        }

        bool const received = fields->relay.receive();
        bool const connected = fields->relay.connected();
        if (received || connected != fields->connected) {
            auto const peers = connected ? fields->relay.peers() : std::span<battledash::Peer const>{};
            updateGhosts(peers);
            if (connected != fields->connected || fields->peerCount != peers.size()) {
                fields->connected = connected;
                fields->peerCount = peers.size();
                if (connected) {
                    auto const text = fmt::format("BattleDash: {} other player{}", peers.size(), peers.size() == 1 ? "" : "s");
                    fields->status->setString(text.c_str());
                    log::debug("Relay connected, {} other player(s) in room", peers.size());
                } else {
                    fields->status->setString("BattleDash: waiting for relay");
                }
            }
        }

        auto const blend = 1.f - std::exp(-18.f * std::clamp(dt, 0.f, 0.1f));
        for (auto& [session, ghost] : fields->ghosts) {
            auto const& target = ghost.target;
            if (!ghost.node->isVisible()) {
                continue;
            }
            auto const position = ghost.node->getPosition();
            auto const rotation = ghost.node->getRotation();
            ghost.node->setPosition({position.x + (target.x - position.x) * blend, position.y + (target.y - position.y) * blend});
            ghost.node->setRotation(rotation + std::remainder(target.rotation - rotation, 360.f) * blend);
        }
    }

    void resetLevel() {
        ++m_fields->attempt;
        PlayLayer::resetLevel();
    }

    void onExit() {
        auto* fields = m_fields.self();
        fields->active = false;
        fields->relay.close();
        for (auto& [session, ghost] : fields->ghosts) {
            ghost.node->removeFromParent();
        }
        fields->ghosts.clear();
        PlayLayer::onExit();
    }

    void updateGhosts(std::span<battledash::Peer const> peers) {
        auto& ghosts = m_fields->ghosts;
        for (auto& [session, ghost] : ghosts) {
            ghost.seen = false;
        }
        auto* parent = m_player1->getParent();
        for (auto const& [session, state, reserved] : peers) {
            auto [it, inserted] = ghosts.try_emplace(session);
            auto& ghost = it->second;
            if (inserted) {
                ghost.node = makeGhost();
            }
            if (ghost.node->getParent() != parent) {
                ghost.node->removeFromParent();
                parent->addChild(ghost.node, m_player1->getZOrder() + 1);
            }
            auto const position = ghost.node->getPosition();
            if (inserted || !ghost.node->isVisible() || ghost.target.attempt != state.attempt ||
                std::hypot(state.x - position.x, state.y - position.y) > 180.f) {
                ghost.node->setPosition({state.x, state.y});
                ghost.node->setRotation(state.rotation);
            }
            ghost.node->setVisible((state.flags & PlayerState::Visible) != 0);
            ghost.target = state;
            ghost.seen = true;
        }
        for (auto it = ghosts.begin(); it != ghosts.end();) {
            if (it->second.seen) {
                ++it;
            } else {
                it->second.node->removeFromParent();
                it = ghosts.erase(it);
            }
        }
    }
};
