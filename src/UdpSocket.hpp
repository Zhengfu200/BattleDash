#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace battledash {

class UdpSocket {
public:
    UdpSocket() = default;
    ~UdpSocket();
    UdpSocket(UdpSocket const&) = delete;
    UdpSocket& operator=(UdpSocket const&) = delete;

    bool open(std::string_view address, std::uint16_t port);
    bool openDiscovery();
    bool isOpen() const;
    void send(std::span<std::byte const> packet) const;
    int receive(std::span<std::byte> buffer) const;
    void sendTo(std::span<std::byte const> packet, std::string const& address, std::uint16_t port) const;
    int receiveFrom(std::span<std::byte> buffer, std::string& address, std::uint16_t& port) const;
    void close();

private:
    bool openNonblocking();
    static constexpr std::uintptr_t Invalid = ~std::uintptr_t{0};
    std::uintptr_t m_socket = Invalid;
};

std::uint64_t newSession();
bool isNewer(std::uint32_t sequence, std::uint32_t previous);
bool isUnicastIPv4(std::string const& address);
std::vector<std::string> lanBroadcastAddresses();

} // namespace battledash
