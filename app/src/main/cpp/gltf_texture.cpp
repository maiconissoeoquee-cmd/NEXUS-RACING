#define STB_IMAGE_IMPLEMENTATION
#define STBI_NO_STDIO
#include "third_party/stb_image.h"
#include "gltf_texture.h"
#include <limits>
#include <string>
namespace nexus::assets {
bool DecodeImageRgba(const std::uint8_t* bytes, std::size_t size, DecodedImage* output, std::string* error) {
    if (error) error->clear();
    if (!output || !bytes || size==0 || size>static_cast<std::size_t>(std::numeric_limits<int>::max())) {
        if (error) *error="Image input is empty or exceeds decoder limits.";
        return false;
    }
    *output=DecodedImage{};
    int width=0,height=0,channels=0;
    stbi_uc* decoded=stbi_load_from_memory(bytes,static_cast<int>(size),&width,&height,&channels,STBI_rgb_alpha);
    if (!decoded || width<=0 || height<=0) {
        if (error) *error=std::string("Image decode failed: ")+stbi_failure_reason();
        if (decoded) stbi_image_free(decoded);
        return false;
    }
    const std::size_t w=static_cast<std::size_t>(width), h=static_cast<std::size_t>(height);
    if (w>std::numeric_limits<std::size_t>::max()/h || w*h>std::numeric_limits<std::size_t>::max()/4) {
        stbi_image_free(decoded);
        if (error) *error="Decoded image dimensions overflow addressable memory.";
        return false;
    }
    output->width=width; output->height=height;
    output->rgba.assign(decoded,decoded+w*h*4);
    stbi_image_free(decoded);
    return true;
}
}
