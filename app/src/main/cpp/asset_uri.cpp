#include "asset_uri.h"

#include <array>
#include <cctype>
#include <limits>

namespace nexus::assets {
namespace {
int DecodeBase64Value(unsigned char c) {
    if(c>='A'&&c<='Z') return c-'A';
    if(c>='a'&&c<='z') return c-'a'+26;
    if(c>='0'&&c<='9') return c-'0'+52;
    if(c=='+') return 62;
    if(c=='/') return 63;
    return -1;
}
}
bool DecodeBase64DataUri(std::string_view uri,std::string* mimeType,
                         std::vector<std::uint8_t>* bytes,std::string* error) {
    if(error) error->clear();
    if(!bytes || uri.size()<6 || uri.substr(0,5)!="data:") {
        if(error) *error="Image URI is not a valid data URI.";
        return false;
    }
    const std::size_t comma=uri.find(',');
    if(comma==std::string_view::npos) {
        if(error) *error="Data URI is missing its payload separator.";
        return false;
    }
    const std::string_view header=uri.substr(5,comma-5);
    if(header.find(";base64")==std::string_view::npos) {
        if(error) *error="Only base64-encoded image data URIs are supported.";
        return false;
    }
    if(mimeType) {
        const std::size_t semicolon=header.find(';');
        const std::string_view mime=header.substr(0,semicolon);
        *mimeType=mime.empty()?"application/octet-stream":std::string(mime);
    }
    const std::string_view payload=uri.substr(comma+1);
    if(payload.empty() || payload.size()%4!=0 ||
       payload.size()>static_cast<std::size_t>(std::numeric_limits<int>::max())) {
        if(error) *error="Base64 data URI has an empty or invalid payload length.";
        return false;
    }
    bytes->clear();
    bytes->reserve((payload.size()/4)*3);
    std::uint32_t accumulator=0;
    int bits=0;
    int padding=0;
    bool sawPadding=false;
    for(unsigned char c:payload) {
        if(std::isspace(c)) continue;
        if(c=='=') {
            sawPadding=true;
            ++padding;
            if(padding>2) {
                if(error) *error="Base64 data URI has excessive padding.";
                bytes->clear();
                return false;
            }
            continue;
        }
        if(sawPadding) {
            if(error) *error="Base64 data URI contains data after padding.";
            bytes->clear();
            return false;
        }
        const int value=DecodeBase64Value(c);
        if(value<0) {
            if(error) *error="Base64 data URI contains an invalid character.";
            bytes->clear();
            return false;
        }
        accumulator=(accumulator<<6)|static_cast<std::uint32_t>(value);
        bits+=6;
        if(bits>=8) {
            bits-=8;
            bytes->push_back(static_cast<std::uint8_t>((accumulator>>bits)&0xffu));
        }
    }
    if(padding==1 && bits!=2) {
        if(error) *error="Base64 data URI has invalid one-byte padding.";
        bytes->clear();
        return false;
    }
    if(padding==2 && bits!=4) {
        if(error) *error="Base64 data URI has invalid two-byte padding.";
        bytes->clear();
        return false;
    }
    if(bytes->empty()) {
        if(error) *error="Base64 data URI decoded to an empty image.";
        return false;
    }
    return true;
}
} // namespace nexus::assets
