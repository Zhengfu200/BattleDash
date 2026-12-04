#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <string_view>

namespace battledash {

struct PlayerState {
    float x;
    float y;
    float rotation;
    std::uint32_t attempt;
    std::uint32_t flags;

    static constexpr std::uint32_t Visible = 1;
};

struct Peer {
    std::uint64_t session;
    PlayerState state;
    std::uint32_t reserved;
};

class RelayClient {
public:
    RelayClient();
    ~RelayClient();

    bool open(std::string_view address, std::uint16_t port, std::uint64_t room);
    void send(PlayerState state);
    bool receive();
    std::span<Peer const> peers() const;
    bool connected() const;
    void close();

private:
    struct Connection;
    std::unique_ptr<Connection> m_connection;
};

} // namespace battledash
