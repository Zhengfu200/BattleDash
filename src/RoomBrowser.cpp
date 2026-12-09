#include "RoomBrowser.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstring>
#include <utility>

namespace battledash {
namespace {

using namespace std::chrono_literals;
constexpr std::uint32_t QueryMagic = 0x51524442; // BDRQ.
constexpr std::uint32_t StatusMagic = 0x53524442; // BDRS.
constexpr auto ProbeInterval = 1s;
constexpr auto ReplyLifetime = 3500ms;
constexpr auto SearchTime = 10s;
constexpr std::size_t MaxEndpoints = 128;

struct RoomQuery {
    std::uint32_t magic;
    std::uint32_t sequence;
    std::uint64_t nonce;
};

struct RoomStatus {
    RoomQuery header;
    std::uint64_t id;
    std::uint32_t version;
    RoomAvailability availability;
};

static_assert(std::endian::native == std::endian::little);
static_assert(sizeof(RoomQuery) == 16 && sizeof(RoomStatus) == 32);

} // namespace

bool RoomBrowser::open(std::uint16_t port) {
    if (!port || !m_socket.openDiscovery()) return false;
    m_port = port;
    discover();
    return true;
}

void RoomBrowser::restart() {
    m_rooms.clear();
    m_nonce = newSession();
    m_started = Clock::now();
    m_nextProbe = {};
    m_lastReply = {};
}

void RoomBrowser::discover() {
    m_target.clear();
    m_broadcastAddresses = lanBroadcastAddresses();
    restart();
}

bool RoomBrowser::lookup(std::string const& address) {
    if (!isUnicastIPv4(address)) return false;
    m_target = address;
    restart();
    return true;
}

RoomSearchStatus RoomBrowser::status() const {
    auto const now = Clock::now();
    if (m_lastReply != Clock::time_point{} && now - m_lastReply < ReplyLifetime) return RoomSearchStatus::Ready;
    return now - m_started < SearchTime ? RoomSearchStatus::Searching : RoomSearchStatus::NoReply;
}

void RoomBrowser::tick() {
    if (!m_socket.isOpen()) return;
    auto const now = Clock::now();
    if (now >= m_nextProbe) {
        RoomQuery const query{QueryMagic, ++m_sequence, m_nonce};
        auto const bytes = std::as_bytes(std::span(&query, 1));
        if (isManual()) m_socket.sendTo(bytes, m_target, m_port);
        else for (auto const& address : m_broadcastAddresses) m_socket.sendTo(bytes, address, m_port);
        m_nextProbe = now + ProbeInterval;
    }
    std::erase_if(m_rooms, [&](auto const& entry) { return now - entry.seenAt >= ReplyLifetime; });
    for (int i = 0; i < 32; ++i) {
        // Leave space for one extra byte to distinguish malformed packet lengths.
        std::array<std::byte, sizeof(RoomStatus) + 1> bytes{};
        std::string address;
        std::uint16_t port = 0;
        auto const received = m_socket.receiveFrom(bytes, address, port);
        if (received < 0) break;
        if (received != sizeof(RoomStatus) || port != m_port || (isManual() && address != m_target)) continue;
        RoomStatus reply{};
        std::memcpy(&reply, bytes.data(), sizeof(reply));
        if (reply.header.magic != StatusMagic || reply.header.nonce != m_nonce ||
            reply.header.sequence != m_sequence || reply.availability > RoomAvailability::InMatch) continue;
        bool const empty = reply.availability == RoomAvailability::Empty;
        if (empty ? (reply.id != 0 || reply.version != 0) : (!reply.id || !reply.version)) continue;
        m_lastReply = now;
        auto const previous = std::ranges::find_if(m_rooms, [&](auto const& entry) { return entry.room.address == address; });
        if (empty) {
            if (previous != m_rooms.end()) m_rooms.erase(previous);
            continue;
        }
        SeenRoom entry{{std::move(address), reply.id, reply.version, reply.availability}, now};
        if (previous != m_rooms.end()) *previous = std::move(entry);
        else if (m_rooms.size() < MaxEndpoints) m_rooms.push_back(std::move(entry));
    }
}

std::vector<RoomListing> RoomBrowser::rooms() const {
    std::vector<RoomListing> result;
    for (auto const& entry : m_rooms) {
        auto const previous = std::ranges::find(result, entry.room.id, &RoomListing::id);
        if (previous == result.end()) result.push_back(entry.room);
        else if (entry.room.address == "127.0.0.1") *previous = entry.room;
    }
    return result;
}

} // namespace battledash
