#define STB_IMAGE_IMPLEMENTATION
#define STBI_NO_STDIO
#include "third_party/stb_image.h"
#include "gltf_texture.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <string>
#include <utility>
namespace nexus::assets {
bool DecodeImageRgba(const std::uint8_t* bytes, std::size_t size, DecodedImage* output,
                     std::string* error, int maxDimension) {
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
    const int longest=std::max(width,height);
    if (maxDimension>0 && longest>maxDimension) {
        const float scale=static_cast<float>(maxDimension)/static_cast<float>(longest);
        const int targetWidth=std::max(1,static_cast<int>(std::lround(width*scale)));
        const int targetHeight=std::max(1,static_cast<int>(std::lround(height*scale)));
        const std::size_t targetW=static_cast<std::size_t>(targetWidth);
        const std::size_t targetH=static_cast<std::size_t>(targetHeight);
        if (targetW>std::numeric_limits<std::size_t>::max()/targetH ||
            targetW*targetH>std::numeric_limits<std::size_t>::max()/4) {
            stbi_image_free(decoded);
            if (error) *error="Resized image dimensions overflow addressable memory.";
            return false;
        }
        std::vector<std::uint8_t> resized(targetW*targetH*4);
        for (int y=0;y<targetHeight;++y) {
            const float sourceY=(static_cast<float>(y)+0.5f)*height/targetHeight-0.5f;
            const float floorY=std::floor(sourceY);
            const int y0=std::clamp(static_cast<int>(floorY),0,height-1);
            const int y1=std::min(y0+1,height-1);
            const float fy=std::clamp(sourceY-floorY,0.0f,1.0f);
            for (int x=0;x<targetWidth;++x) {
                const float sourceX=(static_cast<float>(x)+0.5f)*width/targetWidth-0.5f;
                const float floorX=std::floor(sourceX);
                const int x0=std::clamp(static_cast<int>(floorX),0,width-1);
                const int x1=std::min(x0+1,width-1);
                const float fx=std::clamp(sourceX-floorX,0.0f,1.0f);
                const std::size_t p00=(static_cast<std::size_t>(y0)*w+static_cast<std::size_t>(x0))*4u;
                const std::size_t p10=(static_cast<std::size_t>(y0)*w+static_cast<std::size_t>(x1))*4u;
                const std::size_t p01=(static_cast<std::size_t>(y1)*w+static_cast<std::size_t>(x0))*4u;
                const std::size_t p11=(static_cast<std::size_t>(y1)*w+static_cast<std::size_t>(x1))*4u;
                const std::size_t dst=(static_cast<std::size_t>(y)*targetW+static_cast<std::size_t>(x))*4u;
                for (int channel=0;channel<4;++channel) {
                    const float top=decoded[p00+channel]*(1.0f-fx)+decoded[p10+channel]*fx;
                    const float bottom=decoded[p01+channel]*(1.0f-fx)+decoded[p11+channel]*fx;
                    resized[dst+static_cast<std::size_t>(channel)]=static_cast<std::uint8_t>(
                        std::clamp(std::lround(top*(1.0f-fy)+bottom*fy),0L,255L));
                }
            }
        }
        output->width=targetWidth;
        output->height=targetHeight;
        output->rgba=std::move(resized);
    } else {
        output->width=width;
        output->height=height;
        output->rgba.assign(decoded,decoded+w*h*4);
    }
    stbi_image_free(decoded);
    return true;
}
}
