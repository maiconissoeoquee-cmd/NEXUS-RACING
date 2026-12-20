#include "asset_uri.h"

#include <cassert>
#include <cstdint>
#include <iostream>
#include <string>
#include <vector>

int main() {
    std::string mime;
    std::string error;
    std::vector<std::uint8_t> bytes;
    assert(nexus::assets::DecodeBase64DataUri(
        "data:image/png;base64,SGVsbG8=", &mime, &bytes, &error));
    assert(mime=="image/png");
    const std::string decoded(bytes.begin(),bytes.end());
    assert(decoded=="Hello");

    assert(nexus::assets::DecodeBase64DataUri(
        "data:application/octet-stream;base64,AAECAwQ=", &mime, &bytes, &error));
    assert(bytes.size()==5 && bytes[0]==0 && bytes[1]==1 && bytes[4]==4);

    assert(!nexus::assets::DecodeBase64DataUri(
        "data:image/png,SGVsbG8=", &mime, &bytes, &error));
    assert(!error.empty());
    assert(!nexus::assets::DecodeBase64DataUri(
        "data:image/png;base64,SGVs@@8=", &mime, &bytes, &error));
    assert(!nexus::assets::DecodeBase64DataUri(
        "data:image/png;base64,SGVsbG8===", &mime, &bytes, &error));
    assert(!nexus::assets::DecodeBase64DataUri(
        "https://example.com/image.png", &mime, &bytes, &error));

    std::cout << "Asset data URI tests passed\n";
    return 0;
}
