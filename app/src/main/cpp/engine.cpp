#include <jni.h>
#include <GLES3/gl3.h>
#include <android/log.h>
#include <android/asset_manager.h>
#include <android/asset_manager_jni.h>
#include <cstdint>
#include <string>
#include <algorithm>
#include <array>
#include <limits>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <mutex>
#include <vector>
#include <utility>

#include "vehicle_physics.h"
#include "track_world.h"
#include "race_session.h"
#include "gltf_asset.h"
#include "gltf_texture.h"
#include "player_controller.h"
#include "traffic_signal.h"
#include "weapon_system.h"

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, "NEXUS", __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "NEXUS", __VA_ARGS__)

namespace {
constexpr float kPi = 3.14159265358979323846f;
struct Vec3 { float x, y, z; };
struct Mat4 { float v[16]; };
struct Vertex { float x, y, z, r, g, b; };
struct ImportedVertex { float x,y,z,r,g,b,u,v,nx,ny,nz; };
struct ScreenVertex { float x,y,z,r,g,b,u,v; };
struct ImportedGpuMesh {
    GLuint vao=0,vbo=0,ebo=0,texture=0;
    GLsizei indexCount=0;
    int wheelIndex=-1;
    float wheelPivot[3]{};
    float metallic=0.0f;
    float roughness=0.82f;
};

GLuint program = 0;
constexpr int kWorldChunkSlots = 10;
struct WorldChunk { GLuint vao = 0; GLuint vbo = 0; GLsizei vertexCount = 0; int segmentIndex = std::numeric_limits<int>::min(); };
std::array<WorldChunk, kWorldChunkSlots> worldChunks{};
GLuint carVao = 0, carVbo = 0;
GLuint wheelVao = 0, wheelVbo = 0;
GLuint smokeVao = 0, smokeVbo = 0;
GLuint garagePlatformVao = 0, garagePlatformVbo = 0;
GLuint sceneFramebuffer = 0, sceneColorTexture = 0, sceneDepthBuffer = 0;
GLuint screenQuadVao = 0, screenQuadVbo = 0;
int sceneRenderWidth = 0, sceneRenderHeight = 0;
int graphicsQuality = 2; // 0 low, 1 medium, 2 high, 3 extreme
GLint mvpLocation = -1;
GLint useTextureLocation = -1;
GLint baseColorSamplerLocation = -1;
GLint graphicsQualityLocation = -1;
GLint presentPassLocation = -1;
GLint modelLocation = -1;
GLint metallicLocation = -1;
GLint roughnessLocation = -1;
GLint cameraPositionLocation = -1;
GLint sunDirectionLocation = -1;
GLint ambientStrengthLocation = -1;
GLint nightFactorLocation = -1;
GLint fogColorLocation = -1;
GLint fogDensityLocation = -1;
AAssetManager* androidAssetManager = nullptr;
nexus::assets::GltfAsset importedCarAsset;
bool importedCarCpuReady = false;
int importedCarVehicleId = -1;
int importedCarAttemptedVehicleId = -1;
std::vector<ImportedGpuMesh> importedCarGpuMeshes;
std::vector<GLuint> importedImageTextures;
constexpr int kImportedCarCount = 2;
constexpr int kCityAssetCount = 8;
enum CityAssetId {
    kCityApartment=0, kCityHighrise=1, kCityCornerShop=2, kCityTrafficLight=3,
    kCityStreetLight=4, kCityBench=5, kCityTrashBin=6, kCityBusStop=7
};
constexpr const char* kCityAssetPaths[kCityAssetCount] = {
    "models/city/apartment_block.glb","models/city/highrise.glb",
    "models/city/corner_shop.glb","models/city/traffic_light.glb",
    "models/city/street_light.glb","models/city/bench.glb",
    "models/city/trash_bin.glb","models/city/bus_stop.glb"
};
std::array<nexus::assets::GltfAsset,kCityAssetCount> cityAssetSources{};
std::array<std::vector<nexus::assets::DecodedImage>,kCityAssetCount> cityAssetDecodedImages{};
std::array<bool,kCityAssetCount> cityAssetReady{};
constexpr int kWeaponShowcaseCount = 3;
constexpr int kImportedAssetCount = kImportedCarCount + kWeaponShowcaseCount;
constexpr const char* kImportedAssetPaths[kImportedAssetCount] = {
    "models/lamborghini_centenario_lp-770_interior_sdc.glb",
    "models/fictional_supercar_-_v12_goblin.glb",
    "models/arsenal/bren_mk_2.glb",
    "models/arsenal/gewehr_43.glb",
    "models/arsenal/low_poly_mp40-gun_for_mobile__indie_games.glb"
};
int surfaceWidth = 1;
int surfaceHeight = 1;
int selectedMap = 0;
int selectedVehicle = 0;
int completedLaps = 0;
int cameraMode = 0; // 0: close chase, 1: long chase, 2: cockpit
bool cameraReady = false;
bool garagePreview = false;
int garageShowcaseAssetId = -1; // -1 = selected car; 0..2 = static weapon showcase
float garageOrbitAngle = kPi;
Vec3 smoothedCameraEye{};
Vec3 smoothedCameraTarget{};
float wheelRotationAngle = 0.0f;
float worldDayNightTimeSeconds = 0.0f;
float worldNightFactor = 0.0f;
float cityWalkerPhase = 0.0f;
float worldAmbientStrength = 0.30f;
Vec3 worldSunDirection{0.0f,1.0f,0.28f};
struct CityTrafficAgent { float progress=0.0f; float speed=0.0f; float lane=0.0f; int direction=1; };
struct CityPedestrianAgent { float progress=0.0f; float speed=0.0f; float lateral=0.0f; int direction=1; };
constexpr int kCityTrafficCount=8;
constexpr int kCityPedestrianCount=8;
constexpr int kTrainingTargetCount=6;
struct TrainingTarget { float x=0.0f; float z=0.0f; float yaw=0.0f; int health=100; bool active=true; };
std::array<CityTrafficAgent,kCityTrafficCount> cityTraffic{};
std::array<CityPedestrianAgent,kCityPedestrianCount> cityPedestrians{};
std::array<TrainingTarget,kTrainingTargetCount> trainingTargets{};
bool cityAgentsInitialized=false;
nexus::WeaponState weaponState{};
int trainingTargetsHit=0;
bool paused = true;
std::mutex stateMutex;
nexus::VehicleState vehicleState;
nexus::DriveInput driveInput;
nexus::RaceSession raceSession;
nexus::PlayerState playerState;
nexus::PlayerInput playerInput;
bool playerOnFoot=false;
std::vector<Vertex> playerVertices;
std::vector<Vertex> trainingTargetVertices;
std::vector<Vertex> weaponVertices;
GLuint playerVao=0, playerVbo=0;
GLuint trainingTargetVao=0, trainingTargetVbo=0;
GLuint weaponVao=0, weaponVbo=0;
std::vector<Vertex> carVertices;
std::vector<Vertex> wheelVertices;
std::vector<Vertex> garageFloorVertices;
std::chrono::steady_clock::time_point previousFrame;

void destroyImportedCarGpu();
void destroySceneFramebuffer();
void cylinderX(std::vector<Vertex>& out,Vec3 center,float radius,float width,float r,float g,float blue);
void recreateSceneFramebuffer();
void setMvp(const Mat4& mvp);
void setMvpWithModel(const Mat4& mvp,const Mat4& model);
bool appendCityAssetInstance(std::vector<Vertex>& out,int assetId,float progress,
                             float lateral,float side,float maxWidth,float maxDepth,
                             float maxHeight,bool faceRoad) {
    if (assetId<0 || assetId>=kCityAssetCount ||
        !cityAssetReady[static_cast<std::size_t>(assetId)]) return false;
    const auto& asset=cityAssetSources[static_cast<std::size_t>(assetId)];
    const auto& decodedImages=cityAssetDecodedImages[static_cast<std::size_t>(assetId)];
    if (!asset.hasBounds || asset.primitives.empty()) return false;

    const float minX=asset.boundsMin[0], minY=asset.boundsMin[1], minZ=asset.boundsMin[2];
    const float sizeX=std::max(0.0001f,asset.boundsMax[0]-minX);
    const float sizeY=std::max(0.0001f,asset.boundsMax[1]-minY);
    const float sizeZ=std::max(0.0001f,asset.boundsMax[2]-minZ);
    const float fit=std::min({maxWidth/sizeX,maxDepth/sizeZ,maxHeight/sizeY});
    if (!std::isfinite(fit) || fit<=0.0f) return false;

    const float centerX=(minX+asset.boundsMax[0])*0.5f;
    const float centerZ=(minZ+asset.boundsMax[2])*0.5f;
    const float yaw=faceRoad?-side*kPi*0.5f:0.0f;
    const float cs=std::cos(yaw), sn=std::sin(yaw);
    const Vec3 origin=trackPoint(0,progress,lateral,0.0f);

    for (const auto& primitive:asset.primitives) {
        if (primitive.vertices.empty() || primitive.indices.size()<3) continue;
        float baseColor[4]={0.62f,0.64f,0.67f,1.0f};
        const nexus::assets::DecodedImage* textureImage=nullptr;
        if (primitive.materialIndex<asset.materials.size()) {
            const auto& material=asset.materials[primitive.materialIndex];
            std::copy(material.baseColor,material.baseColor+4,baseColor);
            if (material.baseColorTexture>=0 &&
                static_cast<std::size_t>(material.baseColorTexture)<asset.textures.size()) {
                const int imageIndex=asset.textures[
                    static_cast<std::size_t>(material.baseColorTexture)].imageIndex;
                if (imageIndex>=0 &&
                    static_cast<std::size_t>(imageIndex)<decodedImages.size()) {
                    const auto& candidate=decodedImages[static_cast<std::size_t>(imageIndex)];
                    if (candidate.width>0 && candidate.height>0 &&
                        candidate.rgba.size()>=static_cast<std::size_t>(candidate.width)*
                                                   static_cast<std::size_t>(candidate.height)*4u)
                        textureImage=&candidate;
                }
            }
        }
        auto sampleColor=[&](const nexus::assets::GltfVertex& vertex,float color[3]) {
            color[0]=baseColor[0]; color[1]=baseColor[1]; color[2]=baseColor[2];
            if (!textureImage) return;
            const float wrappedU=vertex.uv0[0]-std::floor(vertex.uv0[0]);
            const float wrappedV=vertex.uv0[1]-std::floor(vertex.uv0[1]);
            const int px=std::clamp(static_cast<int>(wrappedU*textureImage->width),
                                    0,textureImage->width-1);
            const int py=std::clamp(static_cast<int>((1.0f-wrappedV)*textureImage->height),
                                    0,textureImage->height-1);
            const std::size_t offset=(static_cast<std::size_t>(py)*
                static_cast<std::size_t>(textureImage->width)+static_cast<std::size_t>(px))*4u;
            color[0]*=static_cast<float>(textureImage->rgba[offset])/255.0f;
            color[1]*=static_cast<float>(textureImage->rgba[offset+1])/255.0f;
            color[2]*=static_cast<float>(textureImage->rgba[offset+2])/255.0f;
        };
        for (std::size_t index=0;index+2<primitive.indices.size();index+=3) {
            const std::uint32_t ia=primitive.indices[index];
            const std::uint32_t ib=primitive.indices[index+1];
            const std::uint32_t ic=primitive.indices[index+2];
            if (ia>=primitive.vertices.size() || ib>=primitive.vertices.size() ||
                ic>=primitive.vertices.size()) continue;
            auto transform=[&](const nexus::assets::GltfVertex& vertex) {
                const float lx=(vertex.position[0]-centerX)*fit;
                const float ly=(vertex.position[1]-minY)*fit;
                const float lz=(vertex.position[2]-centerZ)*fit;
                const float wx=cs*lx-sn*lz;
                const float wz=sn*lx+cs*lz;
                return Vec3{origin.x+wx,origin.y+ly,origin.z+wz};
            };
            float colorA[3],colorB[3],colorC[3];
            sampleColor(primitive.vertices[ia],colorA);
            sampleColor(primitive.vertices[ib],colorB);
            sampleColor(primitive.vertices[ic],colorC);
            triangleVertexColors(out,transform(primitive.vertices[ia]),
                transform(primitive.vertices[ib]),transform(primitive.vertices[ic]),
                colorA,colorB,colorC);
        }
    }
    return true;
}

void loadImportedCarCpu(int vehicleId) {
    if (vehicleId<0 || vehicleId>=kImportedAssetCount) {
        if (importedCarVehicleId!=vehicleId) {
            destroyImportedCarGpu();
            importedCarAsset=nexus::assets::GltfAsset{};
            importedCarCpuReady=false;
            importedCarVehicleId=vehicleId;
        }
        importedCarAttemptedVehicleId=vehicleId;
        return;
    }
    if (importedCarCpuReady && importedCarVehicleId==vehicleId) return;
    if (importedCarAttemptedVehicleId==vehicleId) return;

    destroyImportedCarGpu();
    importedCarAsset=nexus::assets::GltfAsset{};
    importedCarCpuReady=false;
    importedCarVehicleId=vehicleId;
    importedCarAttemptedVehicleId=vehicleId;

    std::vector<std::uint8_t> bytes;
    const char* assetPath=kImportedAssetPaths[vehicleId];
    if (!readAndroidAsset(assetPath,&bytes)) {
        LOGI("Optional GLB asset not packaged: %s; using fallback",assetPath);
        return;
    }
    std::string error;
    if (!nexus::assets::LoadGlbFromMemory(bytes.data(),bytes.size(),&importedCarAsset,&error)) {
        LOGE("Detailed vehicle GLB rejected (%s): %s",assetPath,error.c_str());
        importedCarAsset=nexus::assets::GltfAsset{};
        return;
    }
    importedCarCpuReady=true;
    LOGI("Detailed vehicle GLB parsed (%d): %zu primitives, %zu materials, %zu embedded images",
         vehicleId,importedCarAsset.primitives.size(),importedCarAsset.materials.size(),
         importedCarAsset.images.size());
}

void destroyImportedCarGpu() {
    for (ImportedGpuMesh& mesh:importedCarGpuMeshes) {
        if (mesh.vao) glDeleteVertexArrays(1,&mesh.vao);
        if (mesh.vbo) glDeleteBuffers(1,&mesh.vbo);
        if (mesh.ebo) glDeleteBuffers(1,&mesh.ebo);
    }
    importedCarGpuMeshes.clear();
    for (GLuint& texture:importedImageTextures) {
        if (texture) glDeleteTextures(1,&texture);
        texture=0;
    }
    importedImageTextures.clear();
}

bool uploadImportedCarGpu() {
    if (!importedCarCpuReady) return false;
    if (!importedCarGpuMeshes.empty()) return true;
    if (importedCarAsset.primitives.empty()) {
        LOGE("Detailed car GLB contains no renderable triangle primitives");
        return false;
    }
    std::vector<bool> requiredImages(importedCarAsset.images.size(),false);
    for (const auto& material:importedCarAsset.materials) {
        if (material.baseColorTexture<0 ||
            static_cast<std::size_t>(material.baseColorTexture)>=importedCarAsset.textures.size()) continue;
        const int imageIndex=importedCarAsset.textures[
            static_cast<std::size_t>(material.baseColorTexture)].imageIndex;
        if (imageIndex>=0 && static_cast<std::size_t>(imageIndex)<requiredImages.size())
            requiredImages[static_cast<std::size_t>(imageIndex)]=true;
    }
    importedImageTextures.assign(importedCarAsset.images.size(),0);
    for (std::size_t i=0;i<importedCarAsset.images.size();++i) {
        if (!requiredImages[i]) continue;
        const auto& image=importedCarAsset.images[i];
        if (image.bytes.empty()) continue;
        nexus::assets::DecodedImage decoded;
        std::string error;
        if (!nexus::assets::DecodeImageRgba(image.bytes.data(),image.bytes.size(),&decoded,&error)) {
            LOGE("Skipping unsupported car texture %zu: %s",i,error.c_str());
            continue;
        }
        GLuint texture=0;
        glGenTextures(1,&texture);
        if (!texture) continue;
        glBindTexture(GL_TEXTURE_2D,texture);
        glPixelStorei(GL_UNPACK_ALIGNMENT,1);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,decoded.width,decoded.height,0,
                     GL_RGBA,GL_UNSIGNED_BYTE,decoded.rgba.data());
        glGenerateMipmap(GL_TEXTURE_2D);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_REPEAT);
        if (glGetError()!=GL_NO_ERROR) {
            glDeleteTextures(1,&texture);
            continue;
        }
        importedImageTextures[i]=texture;
    }
    for (const auto& primitive:importedCarAsset.primitives) {
        if (primitive.vertices.empty() || primitive.indices.empty() ||
            primitive.indices.size()>static_cast<std::size_t>(std::numeric_limits<GLsizei>::max())) {
            destroyImportedCarGpu();
            LOGE("Skipping detailed car: invalid primitive buffers");
            return false;
        }
        float color[4]={0.72f,0.74f,0.78f,1.0f};
        float metallic=0.0f, roughness=0.82f;
        GLuint texture=0;
        if (primitive.materialIndex<importedCarAsset.materials.size()) {
            const auto& material=importedCarAsset.materials[primitive.materialIndex];
            color[0]=material.baseColor[0];
            color[1]=material.baseColor[1];
            color[2]=material.baseColor[2];
            color[3]=material.baseColor[3];
            metallic=material.metallic;
            roughness=material.roughness;
            if (material.baseColorTexture>=0 &&
                static_cast<std::size_t>(material.baseColorTexture)<importedCarAsset.textures.size()) {
                const int imageIndex=importedCarAsset.textures[static_cast<std::size_t>(material.baseColorTexture)].imageIndex;
                if (imageIndex>=0 && static_cast<std::size_t>(imageIndex)<importedImageTextures.size())
                    texture=importedImageTextures[static_cast<std::size_t>(imageIndex)];
            }
        }
        std::vector<ImportedVertex> vertices;
        vertices.reserve(primitive.vertices.size());
        for (const auto& source:primitive.vertices) {
            vertices.push_back({source.position[0],source.position[1],source.position[2],
                                color[0],color[1],color[2],source.uv0[0],source.uv0[1],
                                source.normal[0],source.normal[1],source.normal[2]});
        }
        ImportedGpuMesh mesh;
        mesh.texture=texture;
        mesh.metallic=std::clamp(metallic,0.0f,1.0f);
        mesh.roughness=std::clamp(roughness,0.045f,1.0f);
        mesh.indexCount=static_cast<GLsizei>(primitive.indices.size());
        const char* wheelNodeNames[4] = {
            "car_wheel_FL","car_wheel_FR","car_wheel_BL","car_wheel_BR"
        };
        for (int wheel=0;wheel<4;++wheel) {
            if (primitive.nodeName.find(wheelNodeNames[wheel])==std::string::npos) continue;
            const auto pivot=std::find_if(importedCarAsset.nodes.begin(),importedCarAsset.nodes.end(),
                [&](const nexus::assets::GltfNodeInfo& node) {
                    return node.name==wheelNodeNames[wheel];
                });
            if (pivot!=importedCarAsset.nodes.end()) {
                mesh.wheelIndex=wheel;
                mesh.wheelPivot[0]=pivot->worldMatrix[12];
                mesh.wheelPivot[1]=pivot->worldMatrix[13];
                mesh.wheelPivot[2]=pivot->worldMatrix[14];
            }
            break;
        }
        glGenVertexArrays(1,&mesh.vao);
        glGenBuffers(1,&mesh.vbo);
        glGenBuffers(1,&mesh.ebo);
        if (!mesh.vao || !mesh.vbo || !mesh.ebo) {
            if (mesh.vao) glDeleteVertexArrays(1,&mesh.vao);
            if (mesh.vbo) glDeleteBuffers(1,&mesh.vbo);
            if (mesh.ebo) glDeleteBuffers(1,&mesh.ebo);
            destroyImportedCarGpu();
            return false;
        }
        glBindVertexArray(mesh.vao);
        glBindBuffer(GL_ARRAY_BUFFER,mesh.vbo);
        glBufferData(GL_ARRAY_BUFFER,static_cast<GLsizeiptr>(vertices.size()*sizeof(ImportedVertex)),
                     vertices.data(),GL_STATIC_DRAW);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,mesh.ebo);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER,static_cast<GLsizeiptr>(primitive.indices.size()*sizeof(std::uint32_t)),
                     primitive.indices.data(),GL_STATIC_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(ImportedVertex),reinterpret_cast<void*>(0));
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,sizeof(ImportedVertex),reinterpret_cast<void*>(3*sizeof(float)));
        glEnableVertexAttribArray(2);
        glVertexAttribPointer(2,2,GL_FLOAT,GL_FALSE,sizeof(ImportedVertex),reinterpret_cast<void*>(6*sizeof(float)));
        glEnableVertexAttribArray(3);
        glVertexAttribPointer(3,3,GL_FLOAT,GL_FALSE,sizeof(ImportedVertex),reinterpret_cast<void*>(8*sizeof(float)));
        glBindVertexArray(0);
        if (glGetError()!=GL_NO_ERROR) {
            glDeleteVertexArrays(1,&mesh.vao);
            glDeleteBuffers(1,&mesh.vbo);
            glDeleteBuffers(1,&mesh.ebo);
            destroyImportedCarGpu();
            LOGE("GPU upload failed for detailed car primitive");
            return false;
        }
        importedCarGpuMeshes.push_back(mesh);
    }
    LOGI("Detailed car GPU upload complete: %zu mesh primitives",importedCarGpuMeshes.size());
    return !importedCarGpuMeshes.empty();
}

Mat4 importedCarNormalizationMatrix() {
    if (!importedCarAsset.hasBounds) return identity();
    const float minX=importedCarAsset.boundsMin[0];
    const float minY=importedCarAsset.boundsMin[1];
    const float minZ=importedCarAsset.boundsMin[2];
    const float sizeX=importedCarAsset.boundsMax[0]-minX;
    const float sizeY=importedCarAsset.boundsMax[1]-minY;
    const float sizeZ=importedCarAsset.boundsMax[2]-minZ;
    if (!std::isfinite(sizeX) || !std::isfinite(sizeY) || !std::isfinite(sizeZ) ||
        sizeX<0.001f || sizeY<0.001f || sizeZ<0.001f) {
        LOGE("Detailed car has invalid bounds; using unscaled model coordinates");
        return identity();
    }
    // GLB is Y-up. Compensate for each vehicle's profile scale so the composed
    // model matrix still fits inside the same 2.05 x 1.55 x 4.65 m envelope.
    const bool isVehicleModel=importedCarVehicleId>=0 && importedCarVehicleId<kImportedCarCount;
    const float profileWidth=isVehicleModel?(selectedVehicle==1?0.98f:(selectedVehicle==2?1.04f:1.0f)):1.0f;
    const float profileHeight=isVehicleModel?(selectedVehicle==1?0.91f:(selectedVehicle==2?0.96f:1.0f)):1.0f;
    const float profileLength=isVehicleModel?(selectedVehicle==1?1.08f:(selectedVehicle==2?1.02f:1.0f)):1.0f;
    const float fitX=2.05f/(sizeX*profileWidth);
    const float fitY=1.55f/(sizeY*profileHeight);
    const float fitZ=4.65f/(sizeZ*profileLength);
    const float fit=std::min(fitX,std::min(fitY,fitZ));
    if (!std::isfinite(fit) || fit<=0.0f) return identity();
    Mat4 uniformScale=identity();
    uniformScale.v[0]=uniformScale.v[5]=uniformScale.v[10]=fit;
    return multiply(translation(-(minX+sizeX*0.5f)*fit,-minY*fit,
                                 -(minZ+sizeZ*0.5f)*fit),uniformScale);
}

void drawImportedMeshes(const Mat4& vp,const Mat4& baseModel,float steering) {
    glUniform1i(useTextureLocation,0);
    for (const ImportedGpuMesh& mesh:importedCarGpuMeshes) {
        if (!mesh.vao) continue;
        if (mesh.texture) {
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D,mesh.texture);
            glUniform1i(useTextureLocation,1);
        } else {
            glUniform1i(useTextureLocation,0);
        }
        Mat4 meshModel=baseModel;
        if (mesh.wheelIndex>=0) {
            const Vec3 pivot{mesh.wheelPivot[0],mesh.wheelPivot[1],mesh.wheelPivot[2]};
            const float steerAngle=mesh.wheelIndex<2?steering*0.39f:0.0f;
            const Mat4 pivotTransform=multiply(translation(pivot.x,pivot.y,pivot.z),
                multiply(rotationY(steerAngle),
                    multiply(rotationX(wheelRotationAngle),
                             translation(-pivot.x,-pivot.y,-pivot.z))));
            meshModel=multiply(baseModel,pivotTransform);
        }
        setMvpWithModel(multiply(vp,meshModel),meshModel);
        if (metallicLocation>=0) glUniform1f(metallicLocation,mesh.metallic);
        if (roughnessLocation>=0) glUniform1f(roughnessLocation,mesh.roughness);
        glBindVertexArray(mesh.vao);
        glDrawElements(GL_TRIANGLES,mesh.indexCount,GL_UNSIGNED_INT,nullptr);
    }
    glUniform1i(useTextureLocation,0);
    glBindVertexArray(0);
}

void drawImportedCar(const Mat4& vp,const nexus::VehicleState& state,float steering) {
    const Mat4 baseModel=multiply(carModelMatrix(state),importedCarNormalizationMatrix());
    drawImportedMeshes(vp,baseModel,steering);
}

Mat4 importedShowcaseModelMatrix() {
    const float sx=importedCarAsset.boundsMax[0]-importedCarAsset.boundsMin[0];
    const float sy=importedCarAsset.boundsMax[1]-importedCarAsset.boundsMin[1];
    const float sz=importedCarAsset.boundsMax[2]-importedCarAsset.boundsMin[2];
    Mat4 orientation=identity();
    if (sy>=sx && sy>=sz) {
        // Most rifle GLBs are authored upright along local Y; lay them on their side for display.
        const float c=0.0f, s=-1.0f;
        orientation.v[0]=c; orientation.v[1]=s;
        orientation.v[4]=-s; orientation.v[5]=c;
    } else if (sz>=sx && sz>=sy) {
        // Other weapon GLBs use local Z as their long axis.
        orientation=rotationY(-kPi*0.5f);
    }
    const float minX=importedCarAsset.boundsMin[0];
    const float minY=importedCarAsset.boundsMin[1];
    const float minZ=importedCarAsset.boundsMin[2];
    const float maxExtent=std::max(0.001f,std::max(sx,std::max(sy,sz)));
    const float fit=1.35f/maxExtent;
    Mat4 uniformScale=identity();
    uniformScale.v[0]=uniformScale.v[5]=uniformScale.v[10]=fit;
    const Mat4 center=multiply(translation(
        -(minX+sx*0.5f)*fit,-(minY+sy*0.5f)*fit,-(minZ+sz*0.5f)*fit),uniformScale);
    return multiply(translation(0.0f,0.20f,0.0f),multiply(orientation,center));
}

void drawImportedShowcaseAsset(const Mat4& vp) {
    drawImportedMeshes(vp,importedShowcaseModelMatrix(),0.0f);
}

void setMvp(const Mat4& mvp) {
    glUniformMatrix4fv(mvpLocation,1,GL_FALSE,mvp.v);
    const Mat4 model=identity();
    if (modelLocation>=0) glUniformMatrix4fv(modelLocation,1,GL_FALSE,model.v);
    if (metallicLocation>=0) glUniform1f(metallicLocation,0.0f);
    if (roughnessLocation>=0) glUniform1f(roughnessLocation,0.82f);
    if (cameraPositionLocation>=0)
        glUniform3f(cameraPositionLocation,smoothedCameraEye.x,smoothedCameraEye.y,smoothedCameraEye.z);
}
void setMvpWithModel(const Mat4& mvp,const Mat4& model) {
    setMvp(mvp);
    if (modelLocation>=0) glUniformMatrix4fv(modelLocation,1,GL_FALSE,model.v);
}
void updateCamera(const nexus::VehicleState& state, float dt) {
    const Vec3 position{state.x,0.0f,state.z};
    const Vec3 forward=forwardVector(state.yaw);
    const Vec3 right=rightVector(state.yaw);
    Vec3 desiredEye, desiredTarget;
    if (playerOnFoot) {
        desiredEye=add(position,add(scale(forward,-5.4f),{0.0f,2.65f,0.0f}));
        desiredTarget=add(position,add(scale(forward,3.2f),{0.0f,1.15f,0.0f}));
    } else if (cameraMode==2) {
        desiredEye=add(position,add(scale(forward,0.38f),{0.0f,1.30f,0.0f}));
        desiredTarget=add(desiredEye,add(scale(forward,26.0f),{0.0f,-0.03f,0.0f}));
    } else {
        const float distance=(cameraMode==1?14.5f:8.5f)
            +std::min(2.5f,state.speed*0.035f);
        const float height=cameraMode==1?6.2f:4.2f;
        const float targetDistance=cameraMode==1?13.0f:8.0f;
        const Vec3 followOffset=add(scale(forward,-distance),
            add({0.0f,height,0.0f},scale(right,-state.lateralSpeed*0.018f)));
        desiredEye=add(position,followOffset);
        desiredTarget=add(position,add(scale(forward,targetDistance),
            add({0.0f,0.95f,0.0f},scale(right,state.yawRate*0.75f))));
    }
    if (!cameraReady) {
        smoothedCameraEye=desiredEye;
        smoothedCameraTarget=desiredTarget;
        cameraReady=true;
        return;
    }
    const float alpha=1.0f-std::exp(-std::max(0.0f,dt)*5.5f);
    smoothedCameraEye=add(smoothedCameraEye,scale(sub(desiredEye,smoothedCameraEye),alpha));
    smoothedCameraTarget=add(smoothedCameraTarget,
        scale(sub(desiredTarget,smoothedCameraTarget),alpha));
}

void updateGarageCamera(float dt) {
    garageOrbitAngle=std::remainder(garageOrbitAngle+std::max(0.0f,dt)*0.22f,
                                   2.0f*kPi);
    const float radius=garageShowcaseAssetId>=0?3.8f:8.8f;
    const float height=garageShowcaseAssetId>=0?1.55f:3.15f;
    const float targetHeight=garageShowcaseAssetId>=0?0.20f:0.78f;
    const Vec3 desiredEye{std::sin(garageOrbitAngle)*radius,height,
                          std::cos(garageOrbitAngle)*radius};
    const Vec3 desiredTarget{0.0f,targetHeight,0.0f};
    if (!cameraReady) {
        smoothedCameraEye=desiredEye;
        smoothedCameraTarget=desiredTarget;
        cameraReady=true;
        return;
    }
    const float alpha=1.0f-std::exp(-std::max(0.0f,dt)*3.0f);
    smoothedCameraEye=add(smoothedCameraEye,scale(sub(desiredEye,smoothedCameraEye),alpha));
    smoothedCameraTarget=add(smoothedCameraTarget,
        scale(sub(desiredTarget,smoothedCameraTarget),alpha));
}

Mat4 viewProjection(const nexus::VehicleState&) {
    const float farPlaneByQuality[4]={700.0f,1000.0f,1450.0f,1800.0f};
    const float farPlane=farPlaneByQuality[std::clamp(graphicsQuality,0,3)];
    const Mat4 projection=perspective(65.0f*kPi/180.0f,
        static_cast<float>(surfaceWidth)/static_cast<float>(std::max(1,surfaceHeight)),
        0.1f,farPlane);
    return multiply(projection,lookAt(smoothedCameraEye,smoothedCameraTarget,
                                      {0.0f,1.0f,0.0f}));
}
void drawDriftSmoke(const Mat4& vp, const nexus::VehicleState& state) {
    if (!state.drifting) return;
    static std::vector<Vertex> smoke;
    smoke.clear();
    const int smokeCountByQuality[4]={0,3,5,8};
    const int smokeCount=smokeCountByQuality[std::clamp(graphicsQuality,0,3)];
    if (smokeCount==0) return;
    if (smoke.capacity() < 48) smoke.reserve(48);
    const Vec3 forward=forwardVector(state.yaw);
    const Vec3 right=rightVector(state.yaw);
    const Vec3 rear=add(Vec3{state.x,0.02f,state.z},scale(forward,2.05f));
    for (int i=0;i<smokeCount;++i) {
        const float spread=static_cast<float>(i)*0.38f;
        const Vec3 center=add(rear,add(scale(right,(i%2==0?1.0f:-1.0f)*(0.8f+spread)),
                                       scale(forward,spread)));
        const float size=0.35f+spread*0.30f;
        quad(smoke,{center.x-size,center.y,center.z-size},
             {center.x+size,center.y,center.z-size},
             {center.x+size,center.y,center.z+size},
             {center.x-size,center.y,center.z+size},0.52f,0.55f,0.57f);
    }
    glBindVertexArray(smokeVao);
    uploadVertices(smokeVbo, smoke, GL_DYNAMIC_DRAW);
    setMvp(vp);
    glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(smoke.size()));
    glBindVertexArray(0);
}
void drawPlayer(const Mat4& vp,const nexus::PlayerState& player) {
    Mat4 model=rotationY(player.yaw);
    model.v[12]=player.x; model.v[13]=0.0f; model.v[14]=player.z;
    glUniform1i(useTextureLocation,0);
    setMvpWithModel(multiply(vp,model),model);
    glBindVertexArray(playerVao);
    glDrawArrays(GL_TRIANGLES,0,static_cast<GLsizei>(playerVertices.size()));
    glBindVertexArray(0);
}

void drawScene(const nexus::VehicleState& state,float steering,
               const nexus::VehicleState& parkedCar) {
    const Mat4 vp=viewProjection(state);
    if (garagePreview) {
        glUniform1i(useTextureLocation,0);
        setMvp(vp);
        glBindVertexArray(garagePlatformVao);
        glDrawArrays(GL_TRIANGLES,0,static_cast<GLsizei>(garageFloorVertices.size()));
        if (garageShowcaseAssetId>=0 &&
            importedCarVehicleId==kImportedCarCount+garageShowcaseAssetId &&
            !importedCarGpuMeshes.empty()) {
            drawImportedShowcaseAsset(vp);
        } else if (garageShowcaseAssetId<0 && selectedVehicle<kImportedCarCount &&
                   importedCarVehicleId==selectedVehicle && !importedCarGpuMeshes.empty()) {
            drawImportedCar(vp,state,0.0f);
        } else {
            glBindVertexArray(carVao);
            const Mat4 carModel=carModelMatrix(state);
            setMvpWithModel(multiply(vp,carModel),carModel);
            glDrawArrays(GL_TRIANGLES,0,static_cast<GLsizei>(carVertices.size()));
            glBindVertexArray(wheelVao);
            for (int wheel=0;wheel<4;++wheel) {
                const Mat4 wheelModel=wheelModelMatrix(state,wheel,0.0f);
                setMvpWithModel(multiply(vp,wheelModel),wheelModel);
                glDrawArrays(GL_TRIANGLES,0,static_cast<GLsizei>(wheelVertices.size()));
            }
        }
        glUniform1i(useTextureLocation,0);
        glBindVertexArray(0);
        return;
    }
    setMvp(vp);
    const float progress=nexus::TrackProgressFromZ(state.z);
    const int centerChunk=static_cast<int>(std::floor(progress/nexus::kWorldChunkLengthMeters));
    const int aheadByQuality[4]={2,4,6,8};
    const int maxAhead=aheadByQuality[std::clamp(graphicsQuality,0,3)];
    for (const WorldChunk& chunk : worldChunks) {
        if (chunk.vao==0 || chunk.segmentIndex==std::numeric_limits<int>::min()) continue;
        const int relative=chunk.segmentIndex-centerChunk;
        if (relative < -1 || relative > maxAhead) continue;
        glBindVertexArray(chunk.vao);
        glDrawArrays(GL_TRIANGLES,0,chunk.vertexCount);
    }

    const nexus::VehicleState& visibleCar=playerOnFoot?parkedCar:state;
    const float visibleSteering=playerOnFoot?0.0f:steering;
    if (cameraMode!=2) {
        if (selectedVehicle<kImportedCarCount &&
            importedCarVehicleId==selectedVehicle && !importedCarGpuMeshes.empty()) {
            drawImportedCar(vp,visibleCar,visibleSteering);
        } else {
            glUniform1i(useTextureLocation,0);
            glBindVertexArray(carVao);
            const Mat4 carModel=carModelMatrix(visibleCar);
            setMvpWithModel(multiply(vp,carModel),carModel);
            glDrawArrays(GL_TRIANGLES,0,static_cast<GLsizei>(carVertices.size()));
            glBindVertexArray(wheelVao);
            for (int wheel=0;wheel<4;++wheel) {
                const Mat4 wheelModel=wheelModelMatrix(visibleCar,wheel,visibleSteering*0.39f);
                setMvpWithModel(multiply(vp,wheelModel),wheelModel);
                glDrawArrays(GL_TRIANGLES,0,static_cast<GLsizei>(wheelVertices.size()));
            }
        }
    }
    if (selectedMap==0 && raceSession.phase==nexus::RacePhase::FreeDrive) {
        // Eight low-poly AI cars share the vehicle mesh and follow both boulevard lanes.
        glBindVertexArray(carVao);
        for (const CityTrafficAgent& agent:cityTraffic) {
            const Vec3 position=cityAgentPosition(agent.progress,agent.lane);
            nexus::VehicleState trafficState;
            trafficState.x=position.x;
            trafficState.z=position.z;
            trafficState.yaw=cityAgentYaw(agent.progress,agent.direction);
            trafficState.speed=agent.speed;
            const Mat4 trafficModel=carModelMatrix(trafficState);
            setMvpWithModel(multiply(vp,trafficModel),trafficModel);
            glDrawArrays(GL_TRIANGLES,0,static_cast<GLsizei>(carVertices.size()));
            glBindVertexArray(wheelVao);
            for (int wheel=0;wheel<4;++wheel) {
                const Mat4 wheelModel=wheelModelMatrix(trafficState,wheel,0.0f);
                setMvpWithModel(multiply(vp,wheelModel),wheelModel);
                glDrawArrays(GL_TRIANGLES,0,static_cast<GLsizei>(wheelVertices.size()));
            }
            glBindVertexArray(carVao);
        }

        // Pedestrians walk along both sidewalks in short deterministic routes.
        for (const CityPedestrianAgent& agent:cityPedestrians) {
            const Vec3 position=cityAgentPosition(agent.progress,agent.lateral);
            nexus::PlayerState pedestrian;
            pedestrian.x=position.x;
            pedestrian.z=position.z;
            pedestrian.yaw=cityAgentYaw(agent.progress,agent.direction);
            drawPlayer(vp,pedestrian);
        }
    }
    drawTrainingTargets(vp);
    if(playerOnFoot) {
        drawPlayer(vp,playerState);
        drawWeapon(vp,playerState);
    }
    glUniform1i(useTextureLocation,0);
    glBindVertexArray(0);
    drawDriftSmoke(vp,state);
}
Vec3 worldSkyColor() {
    Vec3 day;
    Vec3 night;
    if (selectedMap==0) {
        day={0.30f,0.50f,0.72f};
        night={0.008f,0.014f,0.040f};
    } else if (selectedMap==1) {
        day={0.82f,0.54f,0.36f};
        night={0.035f,0.025f,0.070f};
    } else {
        day={0.47f,0.66f,0.80f};
        night={0.012f,0.026f,0.052f};
    }
    return add(scale(day,1.0f-worldNightFactor),scale(night,worldNightFactor));
}

void updateWorldLighting(float dt) {
    worldDayNightTimeSeconds=std::fmod(worldDayNightTimeSeconds+std::max(0.0f,dt),600.0f);
    const float phase=worldDayNightTimeSeconds*(2.0f*kPi/600.0f)+0.5f*kPi;
    const float sunHeight=std::max(0.035f,std::sin(phase));
    const float daylight=std::clamp((sunHeight-0.035f)/0.66f,0.0f,1.0f);
    worldNightFactor=1.0f-daylight;
    worldAmbientStrength=0.105f+0.205f*daylight;
    worldSunDirection=normalize({std::cos(phase),sunHeight,0.28f});
}

void applyMapSky() {
    const Vec3 sky=worldSkyColor();
    glClearColor(sky.x,sky.y,sky.z,1.0f);
}

void applyWorldLightingUniforms() {
    if (sunDirectionLocation>=0)
        glUniform3f(sunDirectionLocation,worldSunDirection.x,worldSunDirection.y,worldSunDirection.z);
    if (ambientStrengthLocation>=0) glUniform1f(ambientStrengthLocation,worldAmbientStrength);
    if (nightFactorLocation>=0) glUniform1f(nightFactorLocation,worldNightFactor);
    if (fogColorLocation>=0) {
        const Vec3 fog=worldSkyColor();
        glUniform3f(fogColorLocation,fog.x,fog.y,fog.z);
    }
    if (fogDensityLocation>=0) {
        const float densityByQuality[4]={0.00055f,0.00034f,0.00021f,0.00014f};
        glUniform1f(fogDensityLocation,garagePreview?0.0f:
                    densityByQuality[std::clamp(graphicsQuality,0,3)]);
    }
}

void resetVehicleAtTrackStart() {
    const nexus::TrackSample start=nexus::SampleTrack(selectedMap,0.0f);
    vehicleState=nexus::VehicleState{};
    vehicleState.x=start.centerX;
    vehicleState.yaw=std::atan(start.centerSlopePerProgress);
    driveInput=nexus::DriveInput{};
    wheelRotationAngle=0.0f;
    cameraReady=false;
}
}

extern "C" JNIEXPORT void JNICALL
Java_com_nexus_racing_NativeRenderer_nativeSetAssetManager(JNIEnv* env,jclass,jobject manager) {
    androidAssetManager=manager ? AAssetManager_fromJava(env,manager) : nullptr;
    if (!androidAssetManager) LOGE("Android AssetManager bridge unavailable");
}
extern "C" JNIEXPORT void JNICALL
Java_com_nexus_racing_NativeRenderer_nativeInit(JNIEnv*,jclass) {
    // onSurfaceCreated can run again after EGL context loss; rebuild all GL objects.
    destroyGpuResources();
    const GLuint vertex=compileShader(GL_VERTEX_SHADER,vertexShaderSource);
    const GLuint fragment=compileShader(GL_FRAGMENT_SHADER,fragmentShaderSource);
    if (!vertex || !fragment) {
        if (vertex) glDeleteShader(vertex);
        if (fragment) glDeleteShader(fragment);
        return;
    }
    program=glCreateProgram();
    if (program == 0) {
        glDeleteShader(vertex);
        glDeleteShader(fragment);
        LOGE("Unable to create OpenGL program");
        return;
    }
    glAttachShader(program,vertex);
    glAttachShader(program,fragment);
    glLinkProgram(program);
    glDeleteShader(vertex);
    glDeleteShader(fragment);
    GLint linked=GL_FALSE;
    glGetProgramiv(program,GL_LINK_STATUS,&linked);
    if (linked!=GL_TRUE) {
        char log[1024]={0};
        glGetProgramInfoLog(program,sizeof(log),nullptr,log);
        LOGE("Program link failed: %s",log);
        glDeleteProgram(program);
        program=0;
        return;
    }
    mvpLocation=glGetUniformLocation(program,"uMvp");
    modelLocation=glGetUniformLocation(program,"uModel");
    useTextureLocation=glGetUniformLocation(program,"uUseBaseColorTexture");
    baseColorSamplerLocation=glGetUniformLocation(program,"uBaseColorTexture");
    graphicsQualityLocation=glGetUniformLocation(program,"uGraphicsQuality");
    presentPassLocation=glGetUniformLocation(program,"uPresentPass");
    metallicLocation=glGetUniformLocation(program,"uMetallic");
    roughnessLocation=glGetUniformLocation(program,"uRoughness");
    cameraPositionLocation=glGetUniformLocation(program,"uCameraPosition");
    sunDirectionLocation=glGetUniformLocation(program,"uSunDirection");
    ambientStrengthLocation=glGetUniformLocation(program,"uAmbientStrength");
    nightFactorLocation=glGetUniformLocation(program,"uNightFactor");
    fogColorLocation=glGetUniformLocation(program,"uFogColor");
    fogDensityLocation=glGetUniformLocation(program,"uFogDensity");
    if (mvpLocation < 0) {
        LOGE("Required uMvp shader uniform was not found");
        destroyGpuResources();
        return;
    }
    glUseProgram(program);
    if (useTextureLocation>=0) glUniform1i(useTextureLocation,0);
    if (baseColorSamplerLocation>=0) glUniform1i(baseColorSamplerLocation,0);
    if (graphicsQualityLocation>=0) glUniform1i(graphicsQualityLocation,graphicsQuality);
    if (metallicLocation>=0) glUniform1f(metallicLocation,0.0f);
    if (roughnessLocation>=0) glUniform1f(roughnessLocation,0.82f);
    if (sunDirectionLocation>=0) glUniform3f(sunDirectionLocation,0.0f,1.0f,0.28f);
    if (ambientStrengthLocation>=0) glUniform1f(ambientStrengthLocation,0.30f);
    if (nightFactorLocation>=0) glUniform1f(nightFactorLocation,0.0f);
    if (fogDensityLocation>=0) glUniform1f(fogDensityLocation,0.0f);
    glEnable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    {
        std::lock_guard<std::mutex> lock(stateMutex);
        resetVehicleAtTrackStart();
        completedLaps=0;
        raceSession=nexus::RaceSession{};
        playerOnFoot=false; playerState=nexus::PlayerState{}; playerInput=nexus::PlayerInput{};
    }
    loadImportedCarCpu(selectedVehicle);
    loadCityAssetsCpu();
    resetCityAgents();
    resetTrainingTargets();
    nexus::ResetWeapon(weaponState);
    buildCar();
    buildWheelMesh();
    buildPlayerMesh(playerVertices,0.0f);
    buildTrainingTargetMesh(trainingTargetVertices);
    buildWeaponMesh(weaponVertices);
    buildGaragePlatform(garageFloorVertices);
    if (!createMesh(carVao,carVbo,carVertices,GL_STATIC_DRAW) ||
        !createMesh(playerVao,playerVbo,playerVertices,GL_DYNAMIC_DRAW) ||
        !createMesh(trainingTargetVao,trainingTargetVbo,trainingTargetVertices,GL_STATIC_DRAW) ||
        !createMesh(weaponVao,weaponVbo,weaponVertices,GL_STATIC_DRAW) ||
        !createMesh(wheelVao,wheelVbo,wheelVertices,GL_STATIC_DRAW) ||
        !createMesh(smokeVao,smokeVbo,{},GL_DYNAMIC_DRAW) ||
        !createMesh(garagePlatformVao,garagePlatformVbo,garageFloorVertices,GL_STATIC_DRAW) ||
        !syncWorldChunks(0.0f)) {
        LOGE("Unable to initialize scene mesh buffers");
        destroyGpuResources();
        return;
    }
    if (importedCarCpuReady && importedCarVehicleId==selectedVehicle)
        uploadImportedCarGpu();
    applyMapSky();
    previousFrame=std::chrono::steady_clock::now();
    LOGI("NEXUS Racing 3D scene initialized");
}
extern "C" JNIEXPORT void JNICALL
Java_com_nexus_racing_NativeRenderer_nativeResize(JNIEnv*,jclass,jint w,jint h) {
    surfaceWidth=std::max(1,static_cast<int>(w));
    surfaceHeight=std::max(1,static_cast<int>(h));
    glViewport(0,0,surfaceWidth,surfaceHeight);
    recreateSceneFramebuffer();
}
extern "C" JNIEXPORT void JNICALL
Java_com_nexus_racing_NativeRenderer_nativeFrame(JNIEnv*,jclass) {
    if (!program) return;
    const auto now=std::chrono::steady_clock::now();
    float dt=std::chrono::duration<float>(now-previousFrame).count();
    previousFrame=now;
    dt=std::clamp(dt,0.0f,0.05f);
    updateWorldLighting(dt);
    nexus::VehicleState stateSnapshot;
    nexus::VehicleState parkedCarSnapshot;
    float steeringSnapshot=0.0f;
    {
        std::lock_guard<std::mutex> lock(stateMutex);
        if (!paused) {
            if (raceSession.phase==nexus::RacePhase::Countdown) {
                nexus::UpdateRaceSession(raceSession,dt,false);
            } else if (raceSession.phase==nexus::RacePhase::Running ||
                       raceSession.phase==nexus::RacePhase::FreeDrive) {
                if (playerOnFoot && raceSession.phase==nexus::RacePhase::FreeDrive) {
                    nexus::TickWeapon(weaponState,dt);
                    nexus::StepPlayer(playerState,playerInput,dt,selectedMap);
                    playerInput.lookDelta=0.0f;
                    buildPlayerMesh(playerVertices,playerState.walkPhase);
                    uploadVertices(playerVbo,playerVertices,GL_DYNAMIC_DRAW);
                    updateCityAgents(dt);
                    resolveCityPedestrianCollision(playerState);
                    resolveCityTrafficCollision(playerState);
                } else if (!playerOnFoot) {
                nexus::TrackBounds trackBounds;
                const bool cityFreeRoam=selectedMap==0 &&
                    raceSession.phase==nexus::RacePhase::FreeDrive;
                trackBounds.trackId=selectedMap;
                if (cityFreeRoam) {
                    trackBounds.followTrackCenterline=false;
                    trackBounds.minX=-96.0f; trackBounds.maxX=96.0f;
                    trackBounds.minZ=-nexus::kTrackLengthMeters; trackBounds.maxZ=0.0f;
                    trackBounds.restitution=0.08f;
                    trackBounds.tangentialDamping=0.62f;
                    trackBounds.cityBuildingCollision=true;
                } else {
                    trackBounds.followTrackCenterline=true;
                    trackBounds.roadHalfWidthMeters=
                        nexus::GetTrackDefinition(selectedMap).roadHalfWidthMeters;
                }
                nexus::StepVehicle(vehicleState,driveInput,selectedVehicle,dt,trackBounds);
                if (cityFreeRoam) {
                    updateCityAgents(dt);
                    buildPlayerMesh(playerVertices,cityWalkerPhase);
                    uploadVertices(playerVbo,playerVertices,GL_DYNAMIC_DRAW);
                    resolveCityTrafficCollision(vehicleState);
                }
                bool lapCompleted=false;
                if (!cityFreeRoam && vehicleState.z <= -nexus::kTrackLengthMeters) {
                    const nexus::TrackSample start=nexus::SampleTrack(selectedMap,0.0f);
                    vehicleState.z=0.0f;
                    vehicleState.x=start.centerX;
                    vehicleState.yaw=std::atan(start.centerSlopePerProgress);
                    vehicleState.lateralSpeed=0.0f;
                    cameraReady=false;
                    lapCompleted=true;
                }
                wheelRotationAngle=std::remainder(
                    wheelRotationAngle+vehicleState.speed*dt/0.43f,2.0f*kPi);
                nexus::UpdateRaceSession(raceSession,dt,lapCompleted);
                completedLaps=raceSession.completedLaps;
                if (lapCompleted) LOGI("Track lap completed: %d",completedLaps);
                if (raceSession.phase==nexus::RacePhase::Finished) {
                    paused=true;
                    driveInput=nexus::DriveInput{};
                }
                }
            }
        }
        parkedCarSnapshot=vehicleState;
        stateSnapshot=vehicleState;
        if(playerOnFoot) {
            stateSnapshot=nexus::VehicleState{};
            stateSnapshot.x=playerState.x; stateSnapshot.z=playerState.z; stateSnapshot.yaw=playerState.yaw;
        }
        steeringSnapshot=playerOnFoot?0.0f:driveInput.steering;
    }
    if (garagePreview) updateGarageCamera(dt);
    else updateCamera(stateSnapshot,dt);
    if (!garagePreview) syncWorldChunks(stateSnapshot.z);
    if (garagePreview) glClearColor(0.018f,0.025f,0.038f,1.0f);
    else applyMapSky();
    const bool offscreen=sceneFramebuffer!=0;
    if (offscreen) {
        glBindFramebuffer(GL_FRAMEBUFFER,sceneFramebuffer);
        glViewport(0,0,sceneRenderWidth,sceneRenderHeight);
    } else {
        glBindFramebuffer(GL_FRAMEBUFFER,0);
        glViewport(0,0,surfaceWidth,surfaceHeight);
    }
    glEnable(GL_DEPTH_TEST);
    glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    glUseProgram(program);
    if (graphicsQualityLocation>=0) glUniform1i(graphicsQualityLocation,graphicsQuality);
    if (presentPassLocation>=0) glUniform1i(presentPassLocation,0);
    applyWorldLightingUniforms();
    drawScene(stateSnapshot,steeringSnapshot,parkedCarSnapshot);
    if (offscreen && screenQuadVao!=0 && sceneColorTexture!=0) {
        glBindFramebuffer(GL_FRAMEBUFFER,0);
        glViewport(0,0,surfaceWidth,surfaceHeight);
        glDisable(GL_DEPTH_TEST);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D,sceneColorTexture);
        if (useTextureLocation>=0) glUniform1i(useTextureLocation,1);
        if (presentPassLocation>=0) glUniform1i(presentPassLocation,1);
        setMvp(identity());
        glBindVertexArray(screenQuadVao);
        glDrawArrays(GL_TRIANGLES,0,6);
        glBindVertexArray(0);
        glBindTexture(GL_TEXTURE_2D,0);
        if (useTextureLocation>=0) glUniform1i(useTextureLocation,0);
        if (presentPassLocation>=0) glUniform1i(presentPassLocation,0);
        glEnable(GL_DEPTH_TEST);
    }
}
extern "C" JNIEXPORT void JNICALL
Java_com_nexus_racing_NativeRenderer_nativeSetInput(JNIEnv*,jclass,jfloat steering,
                                                    jfloat throttle,jfloat brake,jfloat handbrake) {
    std::lock_guard<std::mutex> lock(stateMutex);
    driveInput.steering=std::clamp(steering,-1.0f,1.0f);
    driveInput.throttle=std::clamp(throttle,0.0f,1.0f);
    driveInput.brake=std::clamp(brake,0.0f,1.0f);
    driveInput.handbrake=std::clamp(handbrake,0.0f,1.0f);
}
extern "C" JNIEXPORT void JNICALL
Java_com_nexus_racing_NativeRenderer_nativeSetPlayerInput(JNIEnv*,jclass,jfloat forward,jfloat strafe,jfloat lookDelta) {
    std::lock_guard<std::mutex> lock(stateMutex);
    if(!playerOnFoot) return;
    playerInput.forward=std::clamp(std::isfinite(forward)?forward:0.0f,-1.0f,1.0f);
    playerInput.strafe=std::clamp(std::isfinite(strafe)?strafe:0.0f,-1.0f,1.0f);
    playerInput.lookDelta=std::clamp(playerInput.lookDelta+(std::isfinite(lookDelta)?lookDelta:0.0f),-0.65f,0.65f);
}
extern "C" JNIEXPORT void JNICALL
Java_com_nexus_racing_NativeRenderer_nativeFireWeapon(JNIEnv*,jclass) {
    std::lock_guard<std::mutex> lock(stateMutex);
    fireTrainingRifle();
}
extern "C" JNIEXPORT void JNICALL
Java_com_nexus_racing_NativeRenderer_nativeReloadWeapon(JNIEnv*,jclass) {
    std::lock_guard<std::mutex> lock(stateMutex);
    if(playerOnFoot && selectedMap==0 && raceSession.phase==nexus::RacePhase::FreeDrive)
        nexus::BeginWeaponReload(weaponState);
}
extern "C" JNIEXPORT void JNICALL
Java_com_nexus_racing_NativeRenderer_nativeExitVehicle(JNIEnv*,jclass) {
    std::lock_guard<std::mutex> lock(stateMutex);
    if(paused||playerOnFoot||raceSession.phase!=nexus::RacePhase::FreeDrive) return;
    const Vec3 right=rightVector(vehicleState.yaw);
    nexus::ResetPlayer(playerState,vehicleState.x+right.x*2.25f,vehicleState.z+right.z*2.25f,vehicleState.yaw);
    playerInput=nexus::PlayerInput{}; driveInput=nexus::DriveInput{};
    playerOnFoot=true; cameraMode=0; cameraReady=false; LOGI("Player exited vehicle");
}
extern "C" JNIEXPORT void JNICALL
Java_com_nexus_racing_NativeRenderer_nativeEnterVehicle(JNIEnv*,jclass) {
    std::lock_guard<std::mutex> lock(stateMutex);
    if(!playerOnFoot) return;
    const float dx=playerState.x-vehicleState.x, dz=playerState.z-vehicleState.z;
    if(dx*dx+dz*dz>16.0f) return;
    playerOnFoot=false; playerInput=nexus::PlayerInput{}; driveInput=nexus::DriveInput{};
    cameraReady=false; LOGI("Player entered vehicle");
}
extern "C" JNIEXPORT void JNICALL
Java_com_nexus_racing_NativeRenderer_nativeToggleCamera(JNIEnv*,jclass) {
    std::lock_guard<std::mutex> lock(stateMutex);
    cameraMode=playerOnFoot?(cameraMode+1)%2:(cameraMode+1)%3;
    LOGI("Camera mode: %d",cameraMode);
}
extern "C" JNIEXPORT void JNICALL
Java_com_nexus_racing_NativeRenderer_nativeSelectMap(JNIEnv*,jclass,jint mapId) {
    const int safeMap=std::clamp(static_cast<int>(mapId),0,2);
    {
        std::lock_guard<std::mutex> lock(stateMutex);
        selectedMap=safeMap;
        completedLaps=0;
        raceSession=nexus::RaceSession{};
        playerOnFoot=false; playerInput=nexus::PlayerInput{};
        resetVehicleAtTrackStart();
    }
    invalidateWorldChunks();
    if (!syncWorldChunks(0.0f)) {
        LOGE("Unable to initialize selected track chunks");
    }
    applyMapSky();
    LOGI("Selected region: %d",safeMap);
}
extern "C" JNIEXPORT void JNICALL
Java_com_nexus_racing_NativeRenderer_nativeSelectVehicle(JNIEnv*,jclass,jint vehicleId) {
    const int safeVehicle=std::clamp(static_cast<int>(vehicleId),0,2);
    {
        std::lock_guard<std::mutex> lock(stateMutex);
        selectedVehicle=safeVehicle;
        vehicleState.speed=0.0f;
        vehicleState.lateralSpeed=0.0f;
        vehicleState.yawRate=0.0f;
        vehicleState.drifting=false;
        vehicleState.driftAngle=0.0f;
        vehicleState.bodyPitch=0.0f;
        vehicleState.bodyPitchRate=0.0f;
        vehicleState.bodyRoll=0.0f;
        vehicleState.bodyRollRate=0.0f;
        vehicleState.suspensionCompression.fill(0.12f);
        vehicleState.suspensionVelocity.fill(0.0f);
        vehicleState.frontSlipAngle=0.0f;
        vehicleState.rearSlipAngle=0.0f;
        vehicleState.frontLateralAcceleration=0.0f;
        vehicleState.rearLateralAcceleration=0.0f;
        vehicleState.collisionImpulse=0.0f;
        vehicleState.collided=false;
    }
    const int carAsset=safeVehicle<kImportedCarCount?safeVehicle:-1;
    loadImportedCarCpu(carAsset);
    buildCar();
    buildWheelMesh();
    if (carVao!=0 && wheelVao!=0) {
        if (!updateMesh(carVao,carVbo,carVertices,GL_STATIC_DRAW) ||
            !updateMesh(wheelVao,wheelVbo,wheelVertices,GL_STATIC_DRAW)) {
            LOGE("Unable to upload selected vehicle meshes");
        }
        if (carAsset>=0 && importedCarCpuReady && importedCarVehicleId==carAsset)
            uploadImportedCarGpu();
    }
    LOGI("Selected vehicle: %d",safeVehicle);
}
extern "C" JNIEXPORT void JNICALL
Java_com_nexus_racing_NativeRenderer_nativeSetGraphicsQuality(JNIEnv*,jclass,jint quality) {
    graphicsQuality=std::clamp(static_cast<int>(quality),0,3);
    if (program!=0) recreateSceneFramebuffer();
    LOGI("Graphics preset selected: %d",graphicsQuality);
}
extern "C" JNIEXPORT void JNICALL
Java_com_nexus_racing_NativeRenderer_nativeSetGaragePreview(JNIEnv*,jclass,jboolean enabled) {
    garagePreview=enabled==JNI_TRUE;
    cameraReady=false;
    garageShowcaseAssetId=-1;
    if (garagePreview) {
        {
            std::lock_guard<std::mutex> lock(stateMutex);
            paused=true;
            driveInput=nexus::DriveInput{};
            vehicleState=nexus::VehicleState{};
            playerOnFoot=false; playerInput=nexus::PlayerInput{};
            vehicleState.x=0.0f;
            vehicleState.z=0.0f;
            vehicleState.yaw=0.0f;
        }
        const int carAsset=selectedVehicle<kImportedCarCount?selectedVehicle:-1;
        loadImportedCarCpu(carAsset);
        if (carAsset>=0 && importedCarCpuReady && importedCarVehicleId==carAsset)
            uploadImportedCarGpu();
    }
}

extern "C" JNIEXPORT void JNICALL
Java_com_nexus_racing_NativeRenderer_nativeSetGarageShowcaseAsset(JNIEnv*,jclass,jint assetId) {
    if (!garagePreview) return;
    const int safeAsset=std::clamp(static_cast<int>(assetId),-1,kWeaponShowcaseCount-1);
    garageShowcaseAssetId=safeAsset;
    cameraReady=false;
    const int importedAsset=safeAsset<0
        ?(selectedVehicle<kImportedCarCount?selectedVehicle:-1)
        :kImportedCarCount+safeAsset;
    loadImportedCarCpu(importedAsset);
    if (importedAsset>=0 && importedCarCpuReady && importedCarVehicleId==importedAsset)
        uploadImportedCarGpu();
    LOGI("Garage showcase asset: %d",safeAsset);
}

extern "C" JNIEXPORT void JNICALL
Java_com_nexus_racing_NativeRenderer_nativeStartRace(JNIEnv*,jclass) {
    std::lock_guard<std::mutex> lock(stateMutex);
    resetVehicleAtTrackStart();
    playerOnFoot=false; playerInput=nexus::PlayerInput{};
    completedLaps=0;
    nexus::StartRace(raceSession,3);
    paused=false;
}
extern "C" JNIEXPORT void JNICALL
Java_com_nexus_racing_NativeRenderer_nativeStartFreeDrive(JNIEnv*,jclass) {
    std::lock_guard<std::mutex> lock(stateMutex);
    resetVehicleAtTrackStart();
    playerOnFoot=false; playerInput=nexus::PlayerInput{};
    nexus::ResetWeapon(weaponState);
    resetTrainingTargets();
    completedLaps=0;
    nexus::StartFreeDrive(raceSession);
    paused=false;
}
extern "C" JNIEXPORT void JNICALL
Java_com_nexus_racing_NativeRenderer_nativeSetPaused(JNIEnv*,jclass,jboolean value) {
    std::lock_guard<std::mutex> lock(stateMutex);
    paused=value==JNI_TRUE;
    driveInput=nexus::DriveInput{};
    playerInput=nexus::PlayerInput{};
}
extern "C" JNIEXPORT jfloatArray JNICALL
Java_com_nexus_racing_NativeRenderer_nativeGetTelemetry(JNIEnv* env,jclass) {
    float values[20]{};
    {
        std::lock_guard<std::mutex> lock(stateMutex);
        values[0]=playerOnFoot?0.0f:vehicleState.speed*3.6f;
        values[1]=vehicleState.driftAngle;
        values[2]=static_cast<float>(vehicleState.gear);
        values[3]=vehicleState.drifting?1.0f:0.0f;
        values[4]=vehicleState.lateralSpeed;
        values[5]=nexus::TrackProgressFromZ(playerOnFoot?playerState.z:vehicleState.z);
        values[6]=nexus::kTrackLengthMeters;
        values[7]=static_cast<float>(selectedMap);
        values[8]=static_cast<float>(completedLaps);
        values[9]=static_cast<float>(raceSession.phase);
        values[10]=raceSession.countdownSeconds;
        values[11]=raceSession.elapsedSeconds;
        values[12]=raceSession.lastLapSeconds;
        values[13]=raceSession.bestLapSeconds;
        values[14]=raceSession.lapElapsedSeconds;
        values[15]=static_cast<float>(cameraMode);
        values[16]=playerOnFoot?1.0f:0.0f;
        values[17]=static_cast<float>(weaponState.magazine);
        values[18]=static_cast<float>(weaponState.reserveAmmo);
        values[19]=static_cast<float>(activeTrainingTargets());
    }
    jfloatArray result=env->NewFloatArray(20);
    if (result) env->SetFloatArrayRegion(result,0,20,values);
    return result;
}
