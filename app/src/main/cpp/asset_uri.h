#pragma once
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace nexus::assets {
bool DecodeBase64DataUri(std::string_view uri, std::string* mimeType,
                         std::vector<std::uint8_t>* bytes, std::string* error);
} // namespace nexus::assets
