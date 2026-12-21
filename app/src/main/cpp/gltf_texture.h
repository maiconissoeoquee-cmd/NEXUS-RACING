#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>
namespace nexus::assets {
struct DecodedImage { int width=0; int height=0; std::vector<std::uint8_t> rgba; };
bool DecodeImageRgba(const std::uint8_t* bytes, std::size_t size, DecodedImage* output,
                     std::string* error, int maxDimension = 0);
}
