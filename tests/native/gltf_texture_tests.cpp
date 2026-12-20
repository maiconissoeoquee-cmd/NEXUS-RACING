#include "gltf_texture.h"
#include <cassert>
#include <cstdint>
#include <iostream>
#include <string>
int main() {
 const std::uint8_t png[]={137, 80, 78, 71, 13, 10, 26, 10, 0, 0, 0, 13, 73, 72, 68, 82, 0, 0, 0, 1, 0, 0, 0, 1, 8, 6, 0, 0, 0, 31, 21, 196, 137, 0, 0, 0, 13, 73, 68, 65, 84, 120, 156, 99, 248, 175, 32, 240, 31, 0, 5, 128, 2, 47, 26, 225, 3, 79, 0, 0, 0, 0, 73, 69, 78, 68, 174, 66, 96, 130};
 nexus::assets::DecodedImage image; std::string error;
 assert(nexus::assets::DecodeImageRgba(png,sizeof(png),&image,&error));
 assert(error.empty() && image.width==1 && image.height==1 && image.rgba.size()==4);
 assert(image.rgba[0]==255 && image.rgba[1]==32 && image.rgba[2]==16 && image.rgba[3]==255);
 const std::uint8_t invalid[]={1,2,3,4};
 assert(!nexus::assets::DecodeImageRgba(invalid,sizeof(invalid),&image,&error));
 assert(!error.empty() && image.rgba.empty());
 std::cout<<"GLB image decoder tests passed\n";
}
