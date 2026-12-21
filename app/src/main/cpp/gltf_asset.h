#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace nexus::assets {
struct GltfVertex {
    float position[3]{};
    float normal[3]{};
    float uv0[2]{};
};
struct GltfImage {
    std::string mimeType;
    std::vector<std::uint8_t> bytes;
};
struct GltfTexture {
    int imageIndex = -1;
};
struct GltfMaterial {
    float baseColor[4]{1.0f, 1.0f, 1.0f, 1.0f};
    float specularColor[3]{0.04f, 0.04f, 0.04f};
    float metallic = 0.0f;
    float roughness = 0.82f;
    int baseColorTexture = -1;
    bool useSpecularColor = false;
    bool doubleSided = false;
};
struct GltfPrimitive {
    std::string nodeName;
    std::string meshName;
    std::vector<GltfVertex> vertices;
    std::vector<std::uint32_t> indices;
    std::uint32_t materialIndex = UINT32_MAX;
};
struct GltfNodeInfo {
    std::string name;
    float worldMatrix[16]{};
    bool hasMesh = false;
};
struct GltfAsset {
    std::vector<GltfPrimitive> primitives;
    std::vector<GltfMaterial> materials;
    std::vector<GltfImage> images;
    std::vector<GltfTexture> textures;
    std::vector<GltfNodeInfo> nodes;
    float boundsMin[3]{};
    float boundsMax[3]{};
    bool hasBounds = false;
};
bool LoadGlbFromMemory(const void* bytes, std::size_t size,
                       GltfAsset* output, std::string* error);
}  // namespace nexus::assets
