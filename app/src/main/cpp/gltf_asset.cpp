#define CGLTF_IMPLEMENTATION
#include "third_party/cgltf.h"
#include "gltf_asset.h"
#include "asset_uri.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <string>
#include <utility>
#include <vector>

namespace nexus::assets {
namespace {

std::string ResultMessage(cgltf_result result) {
    switch (result) {
        case cgltf_result_success: return "success";
        case cgltf_result_data_too_short: return "GLB data is truncated";
        case cgltf_result_unknown_format: return "unknown glTF/GLB format";
        case cgltf_result_invalid_json: return "invalid glTF JSON";
        case cgltf_result_invalid_gltf: return "invalid glTF structure";
        case cgltf_result_invalid_options: return "invalid parser options";
        case cgltf_result_file_not_found: return "referenced file not found";
        case cgltf_result_io_error: return "I/O error";
        case cgltf_result_out_of_memory: return "out of memory";
        case cgltf_result_legacy_gltf: return "legacy glTF version is unsupported";
        default: return "unknown cgltf error";
    }
}
float Dot3(const float a[3], const float b[3]) {
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}
void Normalize3(float value[3]) {
    const float lengthSquared = Dot3(value, value);
    if (lengthSquared > 1.0e-16f) {
        const float inverseLength = 1.0f / std::sqrt(lengthSquared);
        value[0] *= inverseLength;
        value[1] *= inverseLength;
        value[2] *= inverseLength;
    } else {
        value[0] = 0.0f; value[1] = 1.0f; value[2] = 0.0f;
    }
}
void TransformPosition(const float matrix[16], const float input[3], float output[3]) {
    output[0] = matrix[0]*input[0] + matrix[4]*input[1] + matrix[8]*input[2] + matrix[12];
    output[1] = matrix[1]*input[0] + matrix[5]*input[1] + matrix[9]*input[2] + matrix[13];
    output[2] = matrix[2]*input[0] + matrix[6]*input[1] + matrix[10]*input[2] + matrix[14];
}
void TransformNormal(const float m[16], const float in[3], float out[3]) {
    const float a00=m[0], a01=m[4], a02=m[8];
    const float a10=m[1], a11=m[5], a12=m[9];
    const float a20=m[2], a21=m[6], a22=m[10];
    const float c00=a11*a22-a12*a21;
    const float c01=a12*a20-a10*a22;
    const float c02=a10*a21-a11*a20;
    const float c10=a02*a21-a01*a22;
    const float c11=a00*a22-a02*a20;
    const float c12=a01*a20-a00*a21;
    const float c20=a01*a12-a02*a11;
    const float c21=a02*a10-a00*a12;
    const float c22=a00*a11-a01*a10;
    const float determinant=a00*c00+a01*c01+a02*c02;
    if (std::fabs(determinant)>1.0e-10f) {
        const float inv=1.0f/determinant;
        out[0]=(c00*in[0]+c01*in[1]+c02*in[2])*inv;
        out[1]=(c10*in[0]+c11*in[1]+c12*in[2])*inv;
        out[2]=(c20*in[0]+c21*in[1]+c22*in[2])*inv;
    } else {
        out[0]=a00*in[0]+a01*in[1]+a02*in[2];
        out[1]=a10*in[0]+a11*in[1]+a12*in[2];
        out[2]=a20*in[0]+a21*in[1]+a22*in[2];
    }
    Normalize3(out);
}
void UpdateBounds(GltfAsset* asset, const float p[3]) {
    if (!asset->hasBounds) {
        for (int i=0;i<3;++i) asset->boundsMin[i]=asset->boundsMax[i]=p[i];
        asset->hasBounds=true;
        return;
    }
    for (int i=0;i<3;++i) {
        asset->boundsMin[i]=std::min(asset->boundsMin[i],p[i]);
        asset->boundsMax[i]=std::max(asset->boundsMax[i],p[i]);
    }
}
bool UnpackFloats(const cgltf_accessor* accessor, std::vector<float>* values) {
    if (!accessor || !values) return false;
    const cgltf_size components=cgltf_num_components(accessor->type);
    if (components==0 || accessor->count>std::numeric_limits<std::size_t>::max()/components) return false;
    const std::size_t count=static_cast<std::size_t>(accessor->count*components);
    values->resize(count);
    return cgltf_accessor_unpack_floats(accessor,values->data(),count)==count;
}
bool AppendPrimitive(const cgltf_data* data, const cgltf_node* node,
                     const float world[16], const cgltf_primitive& source,
                     GltfAsset* output, std::string* error) {
    if (source.type!=cgltf_primitive_type_triangles) {
        if (error) *error="Only triangle-list GLB primitives are supported.";
        return false;
    }
    const cgltf_accessor* pos=cgltf_find_accessor(&source,cgltf_attribute_type_position,0);
    if (!pos || pos->type!=cgltf_type_vec3 || pos->count==0) {
        if (error) *error="Triangle primitive is missing a valid POSITION VEC3 accessor.";
        return false;
    }
    std::vector<float> positions,normals,uvs;
    if (!UnpackFloats(pos,&positions)) {
        if (error) *error="Could not unpack POSITION accessor.";
        return false;
    }
    const cgltf_accessor* normal=cgltf_find_accessor(&source,cgltf_attribute_type_normal,0);
    const cgltf_accessor* uv=cgltf_find_accessor(&source,cgltf_attribute_type_texcoord,0);
    if (normal && (normal->type!=cgltf_type_vec3 || !UnpackFloats(normal,&normals))) {
        if (error) *error="Could not unpack NORMAL accessor.";
        return false;
    }
    if (uv && (uv->type!=cgltf_type_vec2 || !UnpackFloats(uv,&uvs))) {
        if (error) *error="Could not unpack TEXCOORD_0 accessor.";
        return false;
    }
    GltfPrimitive primitive;
    if (node && node->name) primitive.nodeName=node->name;
    if (node && node->mesh && node->mesh->name) primitive.meshName=node->mesh->name;
    primitive.vertices.resize(static_cast<std::size_t>(pos->count));
    for (std::size_t i=0;i<primitive.vertices.size();++i) {
        auto& vertex=primitive.vertices[i];
        TransformPosition(world,positions.data()+i*3,vertex.position);
        UpdateBounds(output,vertex.position);
        if (!normals.empty()) TransformNormal(world,normals.data()+i*3,vertex.normal);
        if (!uvs.empty()) {
            vertex.uv0[0]=uvs[i*2]; vertex.uv0[1]=uvs[i*2+1];
        }
    }
    if (source.indices) {
        primitive.indices.reserve(static_cast<std::size_t>(source.indices->count));
        for (cgltf_size i=0;i<source.indices->count;++i) {
            const cgltf_size idx=cgltf_accessor_read_index(source.indices,i);
            if (idx>=primitive.vertices.size()) {
                if (error) *error="Index accessor references a vertex outside the primitive.";
                return false;
            }
            primitive.indices.push_back(static_cast<std::uint32_t>(idx));
        }
    } else {
        primitive.indices.reserve(primitive.vertices.size());
        for (std::size_t i=0;i<primitive.vertices.size();++i)
            primitive.indices.push_back(static_cast<std::uint32_t>(i));
    }
    if (primitive.indices.empty() || primitive.indices.size()%3!=0) {
        if (error) *error="Triangle index count must be a non-zero multiple of three.";
        return false;
    }
    if (normals.empty()) {
        for (std::size_t i=0;i<primitive.indices.size();i+=3) {
            auto& a=primitive.vertices[primitive.indices[i]];
            auto& b=primitive.vertices[primitive.indices[i+1]];
            auto& c=primitive.vertices[primitive.indices[i+2]];
            const float ab[3]={b.position[0]-a.position[0],b.position[1]-a.position[1],b.position[2]-a.position[2]};
            const float ac[3]={c.position[0]-a.position[0],c.position[1]-a.position[1],c.position[2]-a.position[2]};
            const float face[3]={ab[1]*ac[2]-ab[2]*ac[1],ab[2]*ac[0]-ab[0]*ac[2],ab[0]*ac[1]-ab[1]*ac[0]};
            for (std::uint32_t idx : {primitive.indices[i],primitive.indices[i+1],primitive.indices[i+2]})
                for (int axis=0;axis<3;++axis) primitive.vertices[idx].normal[axis]+=face[axis];
        }
        for (auto& vertex:primitive.vertices) Normalize3(vertex.normal);
    }
    if (source.material) {
        const cgltf_size index=cgltf_material_index(data,source.material);
        if (index<data->materials_count) primitive.materialIndex=static_cast<std::uint32_t>(index);
    }
    output->primitives.push_back(std::move(primitive));
    return true;
}
bool VisitNode(const cgltf_data* data, const cgltf_node* node,
               GltfAsset* output, std::string* error, unsigned depth) {
    if (!node || depth>256) {
        if (error) *error="Invalid or excessively deep GLB node hierarchy.";
        return false;
    }
    float world[16];
    cgltf_node_transform_world(node,world);
    GltfNodeInfo info;
    if (node->name) info.name=node->name;
    std::memcpy(info.worldMatrix,world,sizeof(world));
    info.hasMesh=node->mesh!=nullptr;
    output->nodes.push_back(std::move(info));
    // Ignore helper shadow planes: they are not part of the car and can dwarf the body bounds.
    const bool helperShadow=node->name &&
        (std::strstr(node->name,"shadow")!=nullptr || std::strstr(node->name,"Shadow")!=nullptr);
    if (node->mesh && !helperShadow) {
        for (cgltf_size i=0;i<node->mesh->primitives_count;++i)
            if (!AppendPrimitive(data,node,world,node->mesh->primitives[i],output,error)) return false;
    }
    for (cgltf_size i=0;i<node->children_count;++i)
        if (!VisitNode(data,node->children[i],output,error,depth+1)) return false;
    return true;
}
void ReadImagesAndTextures(const cgltf_data* data, GltfAsset* output) {
    output->images.reserve(static_cast<std::size_t>(data->images_count));
    for (cgltf_size i=0;i<data->images_count;++i) {
        const cgltf_image& source=data->images[i];
        GltfImage image;
        if (source.mime_type) image.mimeType=source.mime_type;
        if (source.buffer_view) {
            const std::uint8_t* bytes=static_cast<const std::uint8_t*>(
                cgltf_buffer_view_data(source.buffer_view));
            if (bytes && source.buffer_view->size>0)
                image.bytes.assign(bytes,bytes+source.buffer_view->size);
        } else if (source.uri && std::strncmp(source.uri,"data:",5)==0) {
            std::string error;
            std::string decodedMime;
            if (!DecodeBase64DataUri(source.uri,&decodedMime,&image.bytes,&error)) {
                image.bytes.clear();
            } else if (image.mimeType.empty()) {
                image.mimeType=decodedMime;
            }
        }
        output->images.push_back(std::move(image));
    }
    output->textures.reserve(static_cast<std::size_t>(data->textures_count));
    for (cgltf_size i=0;i<data->textures_count;++i) {
        GltfTexture texture;
        if (data->textures[i].image) {
            const cgltf_size index=cgltf_image_index(data,data->textures[i].image);
            if (index<data->images_count && index<=static_cast<cgltf_size>(std::numeric_limits<int>::max()))
                texture.imageIndex=static_cast<int>(index);
        }
        output->textures.push_back(texture);
    }
}

void ReadMaterials(const cgltf_data* data, GltfAsset* output) {
    output->materials.reserve(static_cast<std::size_t>(data->materials_count));
    for (cgltf_size i=0;i<data->materials_count;++i) {
        const auto& source=data->materials[i];
        GltfMaterial material;
        material.doubleSided=source.double_sided;
        const cgltf_texture_view* baseColorTexture=nullptr;
        if (source.has_pbr_metallic_roughness) {
            const auto& pbr=source.pbr_metallic_roughness;
            std::copy(pbr.base_color_factor,pbr.base_color_factor+4,material.baseColor);
            material.metallic=pbr.metallic_factor;
            material.roughness=pbr.roughness_factor;
            baseColorTexture=&pbr.base_color_texture;
        } else if (source.has_pbr_specular_glossiness) {
            const auto& pbr=source.pbr_specular_glossiness;
            std::copy(pbr.diffuse_factor,pbr.diffuse_factor+4,material.baseColor);
            std::copy(pbr.specular_factor,pbr.specular_factor+3,material.specularColor);
            material.metallic=0.0f;
            material.roughness=std::clamp(1.0f-pbr.glossiness_factor,0.08f,1.0f);
            material.useSpecularColor=true;
            baseColorTexture=&pbr.diffuse_texture;
        }
        if (baseColorTexture && baseColorTexture->texture) {
            const cgltf_size index=cgltf_texture_index(data,baseColorTexture->texture);
            if (index<data->textures_count && index<=static_cast<cgltf_size>(std::numeric_limits<int>::max()))
                material.baseColorTexture=static_cast<int>(index);
        }
        output->materials.push_back(material);
    }
}
}  // namespace

bool LoadGlbFromMemory(const void* bytes,std::size_t size,GltfAsset* output,std::string* error) {
    if (error) error->clear();
    if (!bytes || size<20 || !output) {
        if (error) *error="Input must contain a complete GLB and valid output object.";
        return false;
    }
    if (std::memcmp(bytes,"glTF",4)!=0) {
        if (error) *error="Expected a binary glTF 2.0 GLB file.";
        return false;
    }
    *output=GltfAsset{};
    cgltf_options options{};
    cgltf_data* parsed=nullptr;
    const cgltf_result parseResult=cgltf_parse(&options,bytes,static_cast<cgltf_size>(size),&parsed);
    if (parseResult!=cgltf_result_success) {
        if (error) *error="GLB parse failed: "+ResultMessage(parseResult);
        return false;
    }
    const cgltf_result bufferResult=cgltf_load_buffers(&options,parsed,nullptr);
    if (bufferResult!=cgltf_result_success) {
        if (error) *error="GLB buffer load failed: "+ResultMessage(bufferResult);
        cgltf_free(parsed);
        return false;
    }
    const cgltf_result validationResult=cgltf_validate(parsed);
    if (validationResult!=cgltf_result_success) {
        if (error) *error="GLB validation failed: "+ResultMessage(validationResult);
        cgltf_free(parsed);
        return false;
    }
    ReadImagesAndTextures(parsed,output);
    ReadMaterials(parsed,output);
    const cgltf_scene* scene=parsed->scene;
    if (!scene && parsed->scenes_count>0) scene=&parsed->scenes[0];
    bool success=true;
    if (scene) {
        for (cgltf_size i=0;i<scene->nodes_count && success;++i)
            success=VisitNode(parsed,scene->nodes[i],output,error,0);
    } else {
        for (cgltf_size i=0;i<parsed->nodes_count && success;++i)
            if (!parsed->nodes[i].parent) success=VisitNode(parsed,&parsed->nodes[i],output,error,0);
    }
    if (success && output->primitives.empty()) {
        if (error) *error="GLB parsed but active scene contains no triangle meshes.";
        success=false;
    }
    cgltf_free(parsed);
    if (!success) *output=GltfAsset{};
    return success;
}
}  // namespace nexus::assets
