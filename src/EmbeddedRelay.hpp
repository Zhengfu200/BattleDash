#pragma once

#include <cstdint>
#include <filesystem>

namespace battledash {

enum class EmbeddedRelayStatus { Starting, Ready, Stopping, PortUnavailable, Failed };

EmbeddedRelayStatus startEmbeddedRelay(std::filesystem::path const& resources, std::uint16_t port);
EmbeddedRelayStatus pollEmbeddedRelay();
void stopEmbeddedRelay();

} // namespace battledash
