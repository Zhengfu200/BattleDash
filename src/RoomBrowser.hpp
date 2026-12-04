#pragma once

#include "UdpSocket.hpp"

#include <chrono>

namespace battledash {

enum class RoomAvailability : std::uint32_t { Empty, Open, Full, InMatch };
enum class RoomSearchStatus { Searching, Ready, NoReply };

struct RoomListing {
    std::string address;
    std::uint64_t id;
    std::uint32_t version;
    RoomAvailability availability;
};

class RoomBrowser {
public:
    bool open(std::uint16_t port);
    void discover();
    bool lookup(std::string const& address);
    void tick();
    std::vector<RoomListing> rooms() const;

    bool isManual() const { return !m_target.empty(); }
    bool isOpen() const { return m_socket.isOpen(); }
    RoomSearchStatus status() const;
    void close() { m_socket.close(); }

private:
    using Clock = std::chrono::steady_clock;
    struct SeenRoom {
        RoomListing room;
        Clock::time_point seenAt;
    };

    void restart();
    UdpSocket m_socket;
    std::uint16_t m_port = 0;
    std::uint32_t m_sequence = 0;
    std::uint64_t m_nonce = 0;
    std::string m_target;
    std::vector<std::string> m_broadcastAddresses;
    std::vector<SeenRoom> m_rooms;
    Clock::time_point m_started{};
    Clock::time_point m_nextProbe{};
    Clock::time_point m_lastReply{};
};

} // namespace battledash
