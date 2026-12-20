#include "gltf_asset.h"
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <string>
#include <vector>

namespace {
void AppendU32(std::vector<std::uint8_t>& out,std::uint32_t value) {
    for (int i=0;i<4;++i) out.push_back(static_cast<std::uint8_t>((value>>(8*i))&0xff));
}
void AppendChunk(std::vector<std::uint8_t>& out,const char type[4],const std::vector<std::uint8_t>& payload) {
    AppendU32(out,static_cast<std::uint32_t>(payload.size()));
    out.insert(out.end(),type,type+4);
    out.insert(out.end(),payload.begin(),payload.end());
}
std::vector<std::uint8_t> MakeTriangleGlb() {
    const std::string json=
        "{\"asset\":{\"version\":\"2.0\"},\"scene\":0,"
        "\"scenes\":[{\"nodes\":[0]}],"
        "\"nodes\":[{\"name\":\"TestCarRoot\",\"translation\":[1,2,3],\"mesh\":0}],"
        "\"meshes\":[{\"name\":\"Body\",\"primitives\":[{\"attributes\":{\"POSITION\":0},\"indices\":1,\"material\":0}]}],"
        "\"materials\":[{\"pbrMetallicRoughness\":{\"baseColorFactor\":[0.5,0.25,0.75,1.0],\"metallicFactor\":0.2,\"roughnessFactor\":0.7}}],"
        "\"buffers\":[{\"byteLength\":42}],"
        "\"bufferViews\":[{\"buffer\":0,\"byteOffset\":0,\"byteLength\":36},{\"buffer\":0,\"byteOffset\":36,\"byteLength\":6}],"
        "\"accessors\":[{\"bufferView\":0,\"componentType\":5126,\"count\":3,\"type\":\"VEC3\"},{\"bufferView\":1,\"componentType\":5123,\"count\":3,\"type\":\"SCALAR\"}]}";
    std::vector<std::uint8_t> jsonBytes(json.begin(),json.end());
    while (jsonBytes.size()%4) jsonBytes.push_back(' ');
    std::vector<std::uint8_t> binary;
    const float positions[9]={0,0,0,1,0,0,0,1,0};
    for (float value:positions) {
        std::uint32_t bits=0; std::memcpy(&bits,&value,sizeof(bits)); AppendU32(binary,bits);
    }
    const std::uint16_t indices[3]={0,1,2};
    for (std::uint16_t value:indices) {
        binary.push_back(static_cast<std::uint8_t>(value&0xff));
        binary.push_back(static_cast<std::uint8_t>((value>>8)&0xff));
    }
    while (binary.size()%4) binary.push_back(0);
    std::vector<std::uint8_t> out={'g','l','T','F'};
    AppendU32(out,2);
    AppendU32(out,static_cast<std::uint32_t>(12+8+jsonBytes.size()+8+binary.size()));
    AppendChunk(out,"JSON",jsonBytes);
    AppendChunk(out,"BIN",binary);
    return out;
}
}
int main() {
    const auto bytes=MakeTriangleGlb();
    nexus::assets::GltfAsset asset;
    std::string error;
    assert(nexus::assets::LoadGlbFromMemory(bytes.data(),bytes.size(),&asset,&error));
    assert(error.empty());
    assert(asset.primitives.size()==1 && asset.materials.size()==1 && asset.nodes.size()==1);
    const auto& primitive=asset.primitives.front();
    assert(primitive.nodeName=="TestCarRoot" && primitive.meshName=="Body");
    assert(primitive.vertices.size()==3 && primitive.indices.size()==3);
    assert(primitive.indices[0]==0 && primitive.indices[1]==1 && primitive.indices[2]==2);
    assert(primitive.materialIndex==0);
    assert(std::fabs(primitive.vertices[0].position[0]-1.0f)<1.0e-5f);
    assert(std::fabs(primitive.vertices[0].position[1]-2.0f)<1.0e-5f);
    assert(std::fabs(primitive.vertices[0].position[2]-3.0f)<1.0e-5f);
    assert(std::fabs(asset.materials[0].baseColor[0]-0.5f)<1.0e-5f);
    assert(std::fabs(asset.materials[0].metallic-0.2f)<1.0e-5f);
    assert(std::fabs(asset.boundsMin[0]-1.0f)<1.0e-5f);
    assert(std::fabs(asset.boundsMax[0]-2.0f)<1.0e-5f);
    assert(std::fabs(primitive.vertices[0].normal[2]-1.0f)<1.0e-5f);
    nexus::assets::GltfAsset invalid;
    const char broken[]="not-glb";
    assert(!nexus::assets::LoadGlbFromMemory(broken,sizeof(broken),&invalid,&error));
    assert(!error.empty());
    std::cout<<"GLB importer tests passed\n";
}
