#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include <mswsock.h>

#include "UdpSocket.hpp"

#include <algorithm>
#include <random>
#include <string>

namespace battledash {

UdpSocket::~UdpSocket() {
    close();
}

bool UdpSocket::openNonblocking() {
    close();
    WSADATA data{};
    if (WSAStartup(MAKEWORD(2, 2), &data) != 0) {
        return false;
    }

    m_socket = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (!isOpen()) {
        WSACleanup();
        return false;
    }
    u_long nonblocking = 1;
    if (ioctlsocket(m_socket, FIONBIO, &nonblocking) == SOCKET_ERROR) {
        close();
        return false;
    }
    return true;
}

bool UdpSocket::open(std::string_view address, std::uint16_t port) {
    if (!openNonblocking()) return false;
    sockaddr_in relay{};
    relay.sin_family = AF_INET;
    relay.sin_port = htons(port);
    if (!port || InetPtonA(AF_INET, std::string(address).c_str(), &relay.sin_addr) != 1 ||
        relay.sin_addr.s_addr == INADDR_ANY || relay.sin_addr.s_addr == INADDR_BROADCAST ||
        connect(m_socket, reinterpret_cast<sockaddr*>(&relay), sizeof(relay)) == SOCKET_ERROR) {
        close();
        return false;
    }
    return true;
}

bool UdpSocket::openDiscovery() {
    if (!openNonblocking()) return false;
    int enabled = 1;
    if (setsockopt(m_socket, SOL_SOCKET, SO_BROADCAST, reinterpret_cast<char const*>(&enabled), sizeof(enabled)) == SOCKET_ERROR) {
        close();
        return false;
    }
    // Allow the same socket to keep probing after a manual lookup hits a closed UDP port.
    BOOL reportUnreachable = FALSE;
    DWORD returned = 0;
    WSAIoctl(m_socket, SIO_UDP_CONNRESET, &reportUnreachable, sizeof(reportUnreachable),
        nullptr, 0, &returned, nullptr, nullptr);
    return true;
}

bool UdpSocket::isOpen() const {
    return m_socket != Invalid;
}

void UdpSocket::send(std::span<std::byte const> packet) const {
    ::send(m_socket, reinterpret_cast<char const*>(packet.data()), static_cast<int>(packet.size()), 0);
}

int UdpSocket::receive(std::span<std::byte> buffer) const {
    return recv(m_socket, reinterpret_cast<char*>(buffer.data()), static_cast<int>(buffer.size()), 0);
}

void UdpSocket::sendTo(std::span<std::byte const> packet, std::string const& address, std::uint16_t port) const {
    sockaddr_in target{};
    target.sin_family = AF_INET;
    target.sin_port = htons(port);
    if (InetPtonA(AF_INET, address.c_str(), &target.sin_addr) == 1) {
        sendto(m_socket, reinterpret_cast<char const*>(packet.data()), static_cast<int>(packet.size()), 0,
            reinterpret_cast<sockaddr*>(&target), sizeof(target));
    }
}

int UdpSocket::receiveFrom(std::span<std::byte> buffer, std::string& address, std::uint16_t& port) const {
    sockaddr_in source{};
    int sourceSize = sizeof(source);
    auto const bytes = recvfrom(m_socket, reinterpret_cast<char*>(buffer.data()), static_cast<int>(buffer.size()), 0,
        reinterpret_cast<sockaddr*>(&source), &sourceSize);
    if (bytes < 0) return bytes;
    char ipv4[INET_ADDRSTRLEN]{};
    if (!InetNtopA(AF_INET, &source.sin_addr, ipv4, sizeof(ipv4))) return -1;
    address = ipv4;
    port = ntohs(source.sin_port);
    return bytes;
}

bool isUnicastIPv4(std::string const& address) {
    IN_ADDR ipv4{};
    return InetPtonA(AF_INET, address.c_str(), &ipv4) == 1 && ipv4.s_addr != INADDR_ANY &&
        ipv4.s_addr != INADDR_BROADCAST && (ntohl(ipv4.s_addr) >> 24) < 224;
}

std::vector<std::string> lanBroadcastAddresses() {
    std::vector<std::string> addresses{"127.0.0.1", "255.255.255.255"};
    ULONG size = 0;
    if (GetIpAddrTable(nullptr, &size, FALSE) != ERROR_INSUFFICIENT_BUFFER) return addresses;
    std::vector<std::byte> buffer(size);
    auto* table = reinterpret_cast<MIB_IPADDRTABLE*>(buffer.data());
    if (GetIpAddrTable(table, &size, FALSE) != NO_ERROR) return addresses;
    for (DWORD i = 0; i < table->dwNumEntries; ++i) {
        auto const& row = table->table[i];
        auto const hostMask = ~ntohl(row.dwMask);
        if (!row.dwAddr || !row.dwMask || hostMask < 3 || (ntohl(row.dwAddr) >> 24) == 127 ||
            (row.wType & (MIB_IPADDR_DISCONNECTED | MIB_IPADDR_DELETED))) continue;
        IN_ADDR broadcast{};
        broadcast.s_addr = row.dwAddr | ~row.dwMask;
        char ipv4[INET_ADDRSTRLEN]{};
        if (InetNtopA(AF_INET, &broadcast, ipv4, sizeof(ipv4)) && std::ranges::find(addresses, ipv4) == addresses.end()) {
            addresses.emplace_back(ipv4);
        }
    }
    return addresses;
}

void UdpSocket::close() {
    if (isOpen()) {
        closesocket(m_socket);
        m_socket = Invalid;
        WSACleanup();
    }
}

std::uint64_t newSession() {
    std::random_device random;
    auto const session = (static_cast<std::uint64_t>(random()) << 32) | random();
    return session ? session : 1;
}

bool isNewer(std::uint32_t sequence, std::uint32_t previous) {
    auto const delta = sequence - previous;
    return delta != 0 && delta < 0x80000000u;
}

} // namespace battledash
