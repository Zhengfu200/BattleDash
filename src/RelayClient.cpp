#include "RelayClient.hpp"
#include "UdpSocket.hpp"

#include <array>
#include <bit>
#include <chrono>
#include <cmath>

namespace battledash {
namespace {

using Clock = std::chrono::steady_clock;
using namespace std::chrono_literals;

constexpr std::uint32_t Magic = 0x31304442; // BD01, little endian.
constexpr std::uint32_t Leave = 2;
constexpr std::size_t MaxPeers = 31;

struct Update {
    std::uint32_t magic;
    std::uint32_t sequence;
    std::uint64_t room;
    Peer player;
};

struct Snapshot {
    std::uint32_t magic;
    std::uint32_t sequence;
    std::uint32_t count;
    std::uint32_t reserved;
    std::array<Peer, MaxPeers> players;
};

static_assert(std::endian::native == std::endian::little);
static_assert(sizeof(Peer) == 32 && sizeof(Update) == 48);
static_assert(sizeof(Snapshot) == 16 + MaxPeers * sizeof(Peer));

bool valid(Peer const& peer) {
    auto const& state = peer.state;
    return peer.session != 0 && (state.flags & ~PlayerState::Visible) == 0 &&
        std::isfinite(state.x) && std::isfinite(state.y) && std::isfinite(state.rotation);
}

} // namespace

struct RelayClient::Connection {
    UdpSocket socket;
    std::uint64_t room = 0;
    std::uint64_t session = 0;
    std::uint32_t sent = 0;
    Snapshot snapshot{};
    Clock::time_point lastReply{};

};

RelayClient::RelayClient() = default;
RelayClient::~RelayClient() = default;

bool RelayClient::open(std::string_view address, std::uint16_t port, std::uint64_t room) {
    close();
    auto connection = std::make_unique<Connection>();
    if (!connection->socket.open(address, port)) {
        return false;
    }
    connection->session = newSession();
    connection->room = room;
    m_connection = std::move(connection);
    return true;
}

void RelayClient::send(PlayerState state) {
    if (m_connection) {
        auto& connection = *m_connection;
        Update const packet{Magic, ++connection.sent, connection.room, {connection.session, state, 0}};
        connection.socket.send(std::as_bytes(std::span(&packet, 1)));
    }
}

bool RelayClient::receive() {
    if (!m_connection) {
        return false;
    }
    auto& connection = *m_connection;
    bool received = false;
    for (int read = 0; read < 8; ++read) {
        Snapshot packet{};
        auto const bytes = connection.socket.receive(std::as_writable_bytes(std::span(&packet, 1)));
        if (bytes < 0) {
            break;
        }
        constexpr int HeaderSize = 16;
        if (bytes < HeaderSize || packet.magic != Magic || packet.count > MaxPeers ||
            bytes != HeaderSize + static_cast<int>(packet.count * sizeof(Peer)) ||
            (connection.lastReply != Clock::time_point{} && !isNewer(packet.sequence, connection.snapshot.sequence))) {
            continue;
        }

        // Pack the valid entries at the front of the snapshot.
        std::uint32_t count = 0;
        for (std::uint32_t i = 0; i < packet.count; ++i) {
            auto const& peer = packet.players[i];
            if (peer.session != connection.session && valid(peer)) {
                packet.players[count++] = peer;
            }
        }
        packet.count = count;
        connection.snapshot = packet;
        connection.lastReply = Clock::now();
        received = true;
    }
    return received;
}

std::span<Peer const> RelayClient::peers() const {
    if (!m_connection) {
        return {};
    }
    auto const& snapshot = m_connection->snapshot;
    return {snapshot.players.data(), snapshot.count};
}

bool RelayClient::connected() const {
    return m_connection && m_connection->lastReply != Clock::time_point{} &&
        Clock::now() - m_connection->lastReply < 2s;
}

void RelayClient::close() {
    send({0, 0, 0, 0, Leave});
    m_connection.reset();
}

} // namespace battledash
