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
#include "upgrade_system.h"
#include "ramp_system.h"

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, "NEXUS", __VA_ARGS__)
#define LOGW(...) __android_log_print(ANDROID_LOG_WARN, "NEXUS", __VA_ARGS__)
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
    float specularColor[3]{0.04f,0.04f,0.04f};
    int useSpecularColor=0;
    int bodyPart=0;            // 0 normal, 1 perna esquerda, 2 perna direita (soldado)
};
struct ModelSlot {
    nexus::assets::GltfAsset asset;
    bool cpuReady=false;
    bool attempted=false;
    bool uploadFailed=false;
    std::vector<ImportedGpuMesh> meshes;
    std::vector<GLuint> textures;
};

GLuint program = 0;
constexpr int kWorldChunkSlots = 24;
struct WorldChunk { GLuint vao = 0; GLuint vbo = 0; GLsizei vertexCount = 0; int segmentIndex = std::numeric_limits<int>::min(); };
std::array<WorldChunk, kWorldChunkSlots> worldChunks{};
GLuint carVao = 0, carVbo = 0;
GLuint wheelVao = 0, wheelVbo = 0;
GLuint smokeVao = 0, smokeVbo = 0;
GLuint garagePlatformVao = 0, garagePlatformVbo = 0;
GLuint sceneFramebuffer = 0, sceneColorTexture = 0, sceneDepthBuffer = 0;
GLuint screenQuadVao = 0, screenQuadVbo = 0;
int sceneRenderWidth = 0, sceneRenderHeight = 0;
int graphicsQuality = 0; // Conservative first-run profile for mid-range Android devices.
GLint mvpLocation = -1;
GLint useTextureLocation = -1;
GLint baseColorSamplerLocation = -1;
GLint graphicsQualityLocation = -1;
GLint presentPassLocation = -1;
GLint modelLocation = -1;
GLint metallicLocation = -1;
GLint roughnessLocation = -1;
GLint specularColorLocation = -1;
GLint useSpecularColorLocation = -1;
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
constexpr int kTrafficCarCount=6;
constexpr int kCityAssetCount=8+kTrafficCarCount;
enum CityAssetId {
    kCityApartment=0, kCityHighrise=1, kCityCornerShop=2, kCityTrafficLight=3,
    kCityStreetLight=4, kCityBench=5, kCityTrashBin=6, kCityBusStop=7,
    kTrafficHatchback=8, kTrafficElectric=9, kTrafficTaxi=10,
    kTrafficAmbulance=11, kTrafficBus=12, kTrafficTruck=13
};
constexpr int kTrafficAssetIds[kTrafficCarCount] = {
    kTrafficHatchback,kTrafficElectric,kTrafficTaxi,
    kTrafficAmbulance,kTrafficBus,kTrafficTruck
};
constexpr const char* kCityAssetPaths[kCityAssetCount] = {
    "models/city/apartment_block.glb","models/city/highrise.glb",
    "models/city/corner_shop.glb","models/city/traffic_light.glb",
    "models/city/street_light.glb","models/city/bench.glb",
    "models/city/trash_bin.glb","models/city/bus_stop.glb",
    "models/traffic/car.glb","models/traffic/electric_car.glb",
    "models/traffic/taxi.glb","models/traffic/ambulance.glb",
    "models/traffic/bus.glb","models/traffic/truck.glb"
};
struct TrafficVehicleGpuMesh { GLuint vao=0; GLuint vbo=0; GLsizei vertexCount=0; };
std::array<TrafficVehicleGpuMesh,kTrafficCarCount> trafficVehicleMeshes{};
std::array<nexus::assets::GltfAsset,kCityAssetCount> cityAssetSources{};
std::array<std::vector<nexus::assets::DecodedImage>,kCityAssetCount> cityAssetDecodedImages{};
std::array<bool,kCityAssetCount> cityAssetReady{};
bool cpuAssetsPrepared = false;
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
struct CityTrafficAgent { float progress=0.0f; float speed=0.0f; float lane=0.0f; int direction=1; int vehicleModel=0; };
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

// ---- Soldado, armas, upgrades e rampas ----
ModelSlot soldierSlot;
ModelSlot weaponSlot;
int weaponSlotType=-1;
int selectedWeapon=0;
nexus::WeaponProfile weaponProfile{};
std::array<nexus::WeaponState,nexus::kWeaponTypeCount> weaponBank{};
nexus::UpgradeState upgradeState{};
int upgradeVersion=0;
float animClock=0.0f;
float soldierRecoil=0.0f;
nexus::RampField rampField{};
nexus::AirborneState airState{};
std::vector<Vertex> rampVertices;
GLuint rampVao=0, rampVbo=0;
int rampDrawCount=0;
bool rampMeshDirty=true;
float jumpTimer=0.0f;
float carLiftY=0.0f;
float carLiftPitch=0.0f;
const nexus::VehicleState* carLiftTarget=nullptr;
constexpr const char* kWeaponModelPaths[nexus::kWeaponTypeCount]={
    "models/arsenal/bren_mk_2.glb","models/arsenal/gewehr_43.glb",
    "models/arsenal/low_poly_mp40-gun_for_mobile__indie_games.glb"
};
// Direcao do cano no espaco do modelo -> yaw para apontar para -Z (frente do jogador).
constexpr float kWeaponBarrelYaw[nexus::kWeaponTypeCount]={kPi,kPi*0.5f,kPi};
constexpr float kWeaponHoldLength[nexus::kWeaponTypeCount]={1.05f,1.08f,0.62f};
void destroySlotGpu(ModelSlot& slot);

void destroyImportedCarGpu();
void destroySceneFramebuffer();
void cylinderX(std::vector<Vertex>& out,Vec3 center,float radius,float width,float r,float g,float blue);
void recreateSceneFramebuffer();
void setMvp(const Mat4& mvp);
void setMvpWithModel(const Mat4& mvp,const Mat4& model);
bool appendCityAssetInstance(std::vector<Vertex>& out,int assetId,float progress,
                             float lateral,float side,float maxWidth,float maxDepth,
                             float maxHeight,bool faceRoad);

Vec3 add(Vec3 a, Vec3 b) { return {a.x+b.x, a.y+b.y, a.z+b.z}; }
Vec3 sub(Vec3 a, Vec3 b) { return {a.x-b.x, a.y-b.y, a.z-b.z}; }
Vec3 scale(Vec3 a, float s) { return {a.x*s, a.y*s, a.z*s}; }
float dot(Vec3 a, Vec3 b) { return a.x*b.x + a.y*b.y + a.z*b.z; }
Vec3 cross(Vec3 a, Vec3 b) {
    return {a.y*b.z-a.z*b.y, a.z*b.x-a.x*b.z, a.x*b.y-a.y*b.x};
}
Vec3 normalize(Vec3 a) {
    const float length = std::sqrt(std::max(0.000001f, dot(a,a)));
    return scale(a, 1.0f/length);
}
Mat4 identity() {
    Mat4 m{};
    m.v[0]=m.v[5]=m.v[10]=m.v[15]=1.0f;
    return m;
}
Mat4 translation(float x, float y, float z) {
    Mat4 m=identity();
    m.v[12]=x; m.v[13]=y; m.v[14]=z;
    return m;
}
Mat4 rotationX(float angle) {
    Mat4 m=identity();
    const float c=std::cos(angle), s=std::sin(angle);
    m.v[5]=c; m.v[6]=s; m.v[9]=-s; m.v[10]=c;
    return m;
}
Mat4 rotationY(float angle) {
    Mat4 m=identity();
    const float c=std::cos(angle), s=std::sin(angle);
    m.v[0]=c; m.v[2]=s; m.v[8]=-s; m.v[10]=c;
    return m;
}
Mat4 rotationZ(float angle) {
    Mat4 m=identity();
    const float c=std::cos(angle), s=std::sin(angle);
    m.v[0]=c; m.v[1]=s; m.v[4]=-s; m.v[5]=c;
    return m;
}
Mat4 multiply(const Mat4& a, const Mat4& b) {
    Mat4 out{};
    for (int column=0; column<4; ++column)
        for (int row=0; row<4; ++row)
            for (int k=0; k<4; ++k)
                out.v[column*4+row] += a.v[k*4+row] * b.v[column*4+k];
    return out;
}
Mat4 perspective(float fovRadians, float aspect, float nearPlane, float farPlane) {
    Mat4 m{};
    const float f = 1.0f/std::tan(fovRadians*0.5f);
    m.v[0]=f/std::max(0.1f,aspect);
    m.v[5]=f;
    m.v[10]=(farPlane+nearPlane)/(nearPlane-farPlane);
    m.v[11]=-1.0f;
    m.v[14]=(2.0f*farPlane*nearPlane)/(nearPlane-farPlane);
    return m;
}
Mat4 lookAt(Vec3 eye, Vec3 target, Vec3 up) {
    const Vec3 forward=normalize(sub(target,eye));
    const Vec3 right=normalize(cross(forward,up));
    const Vec3 correctedUp=cross(right,forward);
    Mat4 m=identity();
    m.v[0]=right.x;       m.v[4]=right.y;       m.v[8]=right.z;
    m.v[1]=correctedUp.x; m.v[5]=correctedUp.y; m.v[9]=correctedUp.z;
    m.v[2]=-forward.x;    m.v[6]=-forward.y;    m.v[10]=-forward.z;
    m.v[12]=-dot(right,eye);
    m.v[13]=-dot(correctedUp,eye);
    m.v[14]=dot(forward,eye);
    return m;
}
Vec3 forwardVector(float yaw) { return {std::sin(yaw),0.0f,-std::cos(yaw)}; }
Vec3 rightVector(float yaw) { return {std::cos(yaw),0.0f,std::sin(yaw)}; }
Mat4 carModelMatrix(const nexus::VehicleState& state) {
    float width=1.0f, height=1.0f, length=1.0f;
    if (selectedVehicle == 1) { width=0.98f; height=0.91f; length=1.08f; }
    if (selectedVehicle == 2) { width=1.04f; height=0.96f; length=1.02f; }

    Mat4 yaw=identity();
    const float cy=std::cos(state.yaw), sy=std::sin(state.yaw);
    yaw.v[0]=cy; yaw.v[2]=sy;
    yaw.v[8]=-sy; yaw.v[10]=cy;

    // Apply suspension-derived body roll and pitch in local vehicle space.
    Mat4 roll=identity();
    const float cr=std::cos(state.bodyRoll), sr=std::sin(state.bodyRoll);
    roll.v[0]=cr; roll.v[1]=sr;
    roll.v[4]=-sr; roll.v[5]=cr;

    Mat4 pitch=identity();
    const bool lifted=(&state==carLiftTarget);
    const float pitchAngle=state.bodyPitch+(lifted?carLiftPitch:0.0f);
    const float cp=std::cos(pitchAngle), sp=std::sin(pitchAngle);
    pitch.v[5]=cp; pitch.v[6]=sp;
    pitch.v[9]=-sp; pitch.v[10]=cp;

    Mat4 vehicleScale=identity();
    vehicleScale.v[0]=width;
    vehicleScale.v[5]=height;
    vehicleScale.v[10]=length;

    Mat4 m=multiply(multiply(multiply(yaw,roll),pitch),vehicleScale);
    m.v[12]=state.x;
    m.v[13]=lifted?carLiftY:0.0f;
    m.v[14]=state.z;
    return m;
}

void triangle(std::vector<Vertex>& out, Vec3 a, Vec3 b, Vec3 c,
              float r, float g, float blue) {
    out.push_back({a.x,a.y,a.z,r,g,blue});
    out.push_back({b.x,b.y,b.z,r,g,blue});
    out.push_back({c.x,c.y,c.z,r,g,blue});
}
void triangleVertexColors(std::vector<Vertex>& out,Vec3 a,Vec3 b,Vec3 c,
                          const float colorA[3],const float colorB[3],
                          const float colorC[3]) {
    out.push_back({a.x,a.y,a.z,colorA[0],colorA[1],colorA[2]});
    out.push_back({b.x,b.y,b.z,colorB[0],colorB[1],colorB[2]});
    out.push_back({c.x,c.y,c.z,colorC[0],colorC[1],colorC[2]});
}
void quad(std::vector<Vertex>& out, Vec3 a, Vec3 b, Vec3 c, Vec3 d,
          float r, float g, float blue) {
    triangle(out,a,b,c,r,g,blue);
    triangle(out,a,c,d,r,g,blue);
}
void box(std::vector<Vertex>& out, Vec3 center, Vec3 size,
         float r, float g, float blue) {
    const float x=size.x*0.5f, y=size.y*0.5f, z=size.z*0.5f;
    const Vec3 p[8] = {
        {center.x-x,center.y-y,center.z-z},{center.x+x,center.y-y,center.z-z},
        {center.x+x,center.y+y,center.z-z},{center.x-x,center.y+y,center.z-z},
        {center.x-x,center.y-y,center.z+z},{center.x+x,center.y-y,center.z+z},
        {center.x+x,center.y+y,center.z+z},{center.x-x,center.y+y,center.z+z}
    };
    quad(out,p[0],p[1],p[2],p[3],r,g,blue);
    quad(out,p[5],p[4],p[7],p[6],r,g,blue);
    quad(out,p[4],p[0],p[3],p[7],r,g,blue);
    quad(out,p[1],p[5],p[6],p[2],r,g,blue);
    quad(out,p[3],p[2],p[6],p[7],r,g,blue);
    quad(out,p[4],p[5],p[1],p[0],r,g,blue);
}
void buildLimbSegment(std::vector<Vertex>& out,Vec3 a,Vec3 b,float radius,
                       float r,float g,float blue) {
    const Vec3 direction=normalize(sub(b,a));
    const Vec3 reference=std::fabs(direction.y)<0.86f?Vec3{0.0f,1.0f,0.0f}:Vec3{1.0f,0.0f,0.0f};
    const Vec3 axisA=normalize(cross(direction,reference));
    const Vec3 axisB=normalize(cross(direction,axisA));
    constexpr int sides=8;
    for(int side=0;side<sides;++side) {
        const float a0=2.0f*kPi*static_cast<float>(side)/sides;
        const float a1=2.0f*kPi*static_cast<float>(side+1)/sides;
        const Vec3 radial0=add(scale(axisA,std::cos(a0)*radius),scale(axisB,std::sin(a0)*radius));
        const Vec3 radial1=add(scale(axisA,std::cos(a1)*radius),scale(axisB,std::sin(a1)*radius));
        quad(out,add(a,radial0),add(a,radial1),add(b,radial1),add(b,radial0),r,g,blue);
        triangle(out,a,add(a,radial1),add(a,radial0),r*0.78f,g*0.78f,blue*0.78f);
        triangle(out,b,add(b,radial0),add(b,radial1),r*0.88f,g*0.88f,blue*0.88f);
    }
}
void buildEllipsoid(std::vector<Vertex>& out,Vec3 center,Vec3 radii,
                    float r,float g,float blue) {
    constexpr int sides=8;
    constexpr int rings=4;
    Vec3 points[rings][sides];
    for(int ring=0;ring<rings;++ring) {
        const float phi=kPi*static_cast<float>(ring+1)/(rings+1);
        const float y=std::cos(phi);
        const float radial=std::sin(phi);
        for(int side=0;side<sides;++side) {
            const float theta=2.0f*kPi*static_cast<float>(side)/sides;
            points[ring][side]={center.x+std::cos(theta)*radial*radii.x,
                                center.y+y*radii.y,
                                center.z+std::sin(theta)*radial*radii.z};
        }
    }
    const Vec3 top{center.x,center.y+radii.y,center.z};
    const Vec3 bottom{center.x,center.y-radii.y,center.z};
    for(int side=0;side<sides;++side) {
        const int next=(side+1)%sides;
        triangle(out,top,points[0][side],points[0][next],r,g,blue);
        for(int ring=0;ring<rings-1;++ring)
            quad(out,points[ring][side],points[ring+1][side],
                 points[ring+1][next],points[ring][next],r,g,blue);
        triangle(out,bottom,points[rings-1][next],points[rings-1][side],
                 r*0.82f,g*0.82f,blue*0.82f);
    }
}
void buildPlayerMesh(std::vector<Vertex>& out,float phase) {
    out.clear();
    const float gait=std::sin(phase);
    const float opposite=-gait;
    const float stride=0.25f;
    const Vec3 leftHip{-0.145f,0.91f,-gait*stride};
    const Vec3 rightHip{0.145f,0.91f,-opposite*stride};
    const Vec3 leftKnee{-0.15f,0.52f,-gait*stride*0.45f+0.06f};
    const Vec3 rightKnee{0.15f,0.52f,-opposite*stride*0.45f+0.06f};
    const Vec3 leftAnkle{-0.15f,0.13f,-gait*stride*0.45f};
    const Vec3 rightAnkle{0.15f,0.13f,-opposite*stride*0.45f};
    const Vec3 leftShoulder{-0.255f,1.40f,0.0f};
    const Vec3 rightShoulder{0.255f,1.40f,0.0f};
    const Vec3 leftElbow{-0.34f,1.08f,opposite*stride*0.72f};
    const Vec3 rightElbow{0.34f,1.08f,gait*stride*0.72f};
    const Vec3 leftWrist{-0.36f,0.83f,opposite*stride};
    const Vec3 rightWrist{0.36f,0.83f,gait*stride};

    // Stylized low-poly human proportions with articulated limbs and gait swing.
    buildEllipsoid(out,{0.0f,1.16f,0.0f},{0.27f,0.34f,0.16f},0.055f,0.19f,0.58f);
    buildEllipsoid(out,{0.0f,1.48f,0.0f},{0.23f,0.15f,0.15f},0.055f,0.16f,0.50f);
    buildLimbSegment(out,{0.0f,1.43f,0.0f},{0.0f,1.59f,0.0f},0.095f,0.68f,0.43f,0.29f);
    buildEllipsoid(out,{0.0f,1.76f,0.0f},{0.155f,0.19f,0.145f},0.70f,0.49f,0.35f);

    buildLimbSegment(out,leftHip,leftKnee,0.105f,0.10f,0.13f,0.19f);
    buildLimbSegment(out,leftKnee,leftAnkle,0.078f,0.09f,0.12f,0.18f);
    buildLimbSegment(out,rightHip,rightKnee,0.105f,0.10f,0.13f,0.19f);
    buildLimbSegment(out,rightKnee,rightAnkle,0.078f,0.09f,0.12f,0.18f);
    buildEllipsoid(out,{leftAnkle.x,leftAnkle.y-0.045f,leftAnkle.z-0.055f},
                   {0.105f,0.085f,0.19f},0.045f,0.055f,0.070f);
    buildEllipsoid(out,{rightAnkle.x,rightAnkle.y-0.045f,rightAnkle.z-0.055f},
                   {0.105f,0.085f,0.19f},0.045f,0.055f,0.070f);

    buildLimbSegment(out,leftShoulder,leftElbow,0.085f,0.055f,0.18f,0.53f);
    buildLimbSegment(out,leftElbow,leftWrist,0.068f,0.67f,0.45f,0.31f);
    buildLimbSegment(out,rightShoulder,rightElbow,0.085f,0.055f,0.18f,0.53f);
    buildLimbSegment(out,rightElbow,rightWrist,0.068f,0.67f,0.45f,0.31f);
    buildEllipsoid(out,{leftWrist.x,leftWrist.y-0.04f,leftWrist.z},
                   {0.075f,0.085f,0.075f},0.70f,0.49f,0.35f);
    buildEllipsoid(out,{rightWrist.x,rightWrist.y-0.04f,rightWrist.z},
                   {0.075f,0.085f,0.075f},0.70f,0.49f,0.35f);
}

void buildTrainingTargetMesh(std::vector<Vertex>& out) {
    out.clear();
    box(out,{0.0f,0.92f,0.0f},{0.62f,0.95f,0.40f},0.52f,0.055f,0.065f);
    buildEllipsoid(out,{0.0f,1.62f,0.0f},{0.22f,0.24f,0.22f},0.22f,0.24f,0.27f);
    box(out,{0.0f,1.18f,-0.23f},{0.34f,0.19f,0.045f},0.96f,0.62f,0.12f);
    buildLimbSegment(out,{-0.38f,1.25f,0.0f},{-0.46f,0.64f,0.0f},0.085f,0.28f,0.30f,0.34f);
    buildLimbSegment(out,{0.38f,1.25f,0.0f},{0.46f,0.64f,0.0f},0.085f,0.28f,0.30f,0.34f);
    buildLimbSegment(out,{-0.17f,0.48f,0.0f},{-0.17f,0.12f,0.0f},0.10f,0.16f,0.18f,0.21f);
    buildLimbSegment(out,{0.17f,0.48f,0.0f},{0.17f,0.12f,0.0f},0.10f,0.16f,0.18f,0.21f);
    box(out,{-0.17f,0.07f,-0.08f},{0.26f,0.12f,0.36f},0.075f,0.085f,0.10f);
    box(out,{0.17f,0.07f,-0.08f},{0.26f,0.12f,0.36f},0.075f,0.085f,0.10f);
}
void buildWeaponMesh(std::vector<Vertex>& out) {
    out.clear();
    // Temporary low-poly carbine; replace with Bren/Gewehr GLB when supplied.
    box(out,{0.41f,1.03f,-0.47f},{0.18f,0.17f,0.70f},0.10f,0.12f,0.14f);
    box(out,{0.41f,1.06f,-0.93f},{0.075f,0.075f,0.40f},0.055f,0.065f,0.075f);
    box(out,{0.41f,0.91f,-0.29f},{0.105f,0.23f,0.16f},0.13f,0.145f,0.16f);
    box(out,{0.41f,1.16f,-0.38f},{0.09f,0.08f,0.23f},0.18f,0.19f,0.20f);
    box(out,{0.41f,1.18f,-0.57f},{0.06f,0.055f,0.12f},0.08f,0.09f,0.10f);
}
void drawWeapon(const Mat4& vp,const nexus::PlayerState& player) {
    Mat4 model=rotationY(player.yaw);
    model.v[12]=player.x; model.v[13]=0.0f; model.v[14]=player.z;
    setMvpWithModel(multiply(vp,model),model);
    glBindVertexArray(weaponVao);
    glDrawArrays(GL_TRIANGLES,0,static_cast<GLsizei>(weaponVertices.size()));
    glBindVertexArray(0);
}
void drawTrainingTargets(const Mat4& vp) {
    if(selectedMap!=0 || raceSession.phase!=nexus::RacePhase::FreeDrive) return;
    glBindVertexArray(trainingTargetVao);
    for(const TrainingTarget& target:trainingTargets) {
        if(!target.active) continue;
        Mat4 model=rotationY(target.yaw);
        model.v[12]=target.x; model.v[13]=0.0f; model.v[14]=target.z;
        setMvpWithModel(multiply(vp,model),model);
        glDrawArrays(GL_TRIANGLES,0,static_cast<GLsizei>(trainingTargetVertices.size()));
    }
    glBindVertexArray(0);
}
void buildGaragePlatform(std::vector<Vertex>& out) {
    out.clear();
    box(out,{0.0f,-0.18f,0.0f},{18.0f,0.30f,18.0f},0.055f,0.070f,0.090f);
    box(out,{0.0f,-0.015f,0.0f},{8.6f,0.035f,7.2f},0.19f,0.035f,0.045f);
    box(out,{0.0f,0.012f,0.0f},{8.2f,0.035f,6.8f},0.10f,0.12f,0.15f);
}

void pyramid(std::vector<Vertex>& out, Vec3 center, float width, float height,
             float depth, float r, float g, float blue) {
    const Vec3 a{center.x-width*0.5f,center.y,center.z-depth*0.5f};
    const Vec3 b{center.x+width*0.5f,center.y,center.z-depth*0.5f};
    const Vec3 c{center.x+width*0.5f,center.y,center.z+depth*0.5f};
    const Vec3 d{center.x-width*0.5f,center.y,center.z+depth*0.5f};
    const Vec3 top{center.x,center.y+height,center.z};
    quad(out,a,d,c,b,r*0.75f,g*0.75f,blue*0.75f);
    triangle(out,a,b,top,r,g,blue);
    triangle(out,b,c,top,r*0.9f,g*0.9f,blue*0.9f);
    triangle(out,c,d,top,r*0.8f,g*0.8f,blue*0.8f);
    triangle(out,d,a,top,r*0.95f,g*0.95f,blue*0.95f);
}
void palmTree(std::vector<Vertex>& out, float x, float z, float size) {
    box(out,{x,size*2.0f,z},{0.38f,size*4.0f,0.38f},0.35f,0.22f,0.10f);
    const float crownY=size*4.0f;
    for (int i=0;i<7;++i) {
        const float angle=(2.0f*kPi*static_cast<float>(i))/7.0f;
        const float dx=std::cos(angle), dz=std::sin(angle);
        Vec3 root{x,crownY,z};
        Vec3 tip{x+dx*size*2.2f,crownY-size*0.25f,z+dz*size*2.2f};
        Vec3 side{x-dz*size*0.45f,crownY-size*0.15f,z+dx*size*0.45f};
        Vec3 side2{x+dz*size*0.45f,crownY-size*0.15f,z-dx*size*0.45f};
        triangle(out,root,side,tip,0.08f,0.34f,0.16f);
        triangle(out,root,tip,side2,0.10f,0.42f,0.19f);
    }
}

Vec3 trackRight(int trackId, float progress) {
    float routeProgress=std::fmod(std::max(0.0f,progress),nexus::kTrackLengthMeters);
    const nexus::TrackSample sample=nexus::SampleTrack(trackId,routeProgress);
    const float norm=std::sqrt(1.0f+sample.centerSlopePerProgress*sample.centerSlopePerProgress);
    return {1.0f/norm,0.0f,-sample.centerSlopePerProgress/norm};
}
Vec3 trackPoint(int trackId, float progress, float lateral, float y) {
    float routeProgress=std::fmod(std::max(0.0f,progress),nexus::kTrackLengthMeters);
    const nexus::TrackSample sample=nexus::SampleTrack(trackId,routeProgress);
    const Vec3 right=trackRight(trackId,routeProgress);
    return {sample.centerX+right.x*lateral,y,-progress+right.z*lateral};
}

void pushRampTri(std::vector<Vertex>& out,Vec3 a,Vec3 b,Vec3 c,float r,float g,float bl) {
    out.push_back({a.x,a.y,a.z,r,g,bl});
    out.push_back({b.x,b.y,b.z,r,g,bl});
    out.push_back({c.x,c.y,c.z,r,g,bl});
}
void appendRampMesh(std::vector<Vertex>& out,const nexus::Ramp& ramp) {
    const float fx=std::sin(ramp.yaw), fz=-std::cos(ramp.yaw);
    const float rx=std::cos(ramp.yaw), rz=std::sin(ramp.yaw);
    auto P=[&](float u,float v,float y)->Vec3 {
        return {ramp.x+fx*u+rx*v, y, ramp.z+fz*u+rz*v};
    };
    const float hw=ramp.width*0.5f, L=ramp.length, H=ramp.height;
    const int strips=6;
    for(int i=0;i<strips;++i) {
        const float u0=L*static_cast<float>(i)/strips, u1=L*static_cast<float>(i+1)/strips;
        const float h0=H*u0/L+0.02f, h1=H*u1/L+0.02f;
        const bool yellow=(i%2)==0;
        const float r=yellow?1.0f:0.10f, g=yellow?0.78f:0.10f, b=yellow?0.08f:0.12f;
        pushRampTri(out,P(u0,-hw,h0),P(u0,hw,h0),P(u1,hw,h1),r,g,b);
        pushRampTri(out,P(u0,-hw,h0),P(u1,hw,h1),P(u1,-hw,h1),r,g,b);
    }
    // laterais
    pushRampTri(out,P(0,-hw,0),P(L,-hw,0),P(L,-hw,H),0.32f,0.33f,0.36f);
    pushRampTri(out,P(0,hw,0),P(L,hw,0),P(L,hw,H),0.32f,0.33f,0.36f);
    // parede traseira
    pushRampTri(out,P(L,-hw,0),P(L,hw,0),P(L,hw,H),0.14f,0.14f,0.16f);
    pushRampTri(out,P(L,-hw,0),P(L,hw,H),P(L,-hw,H),0.14f,0.14f,0.16f);
    // faixa neon no labio
    pushRampTri(out,P(L-0.35f,-hw,H+0.03f),P(L-0.35f,hw,H+0.03f),P(L,hw,H+0.03f),0.10f,0.95f,1.0f);
    pushRampTri(out,P(L-0.35f,-hw,H+0.03f),P(L,hw,H+0.03f),P(L,-hw,H+0.03f),0.10f,0.95f,1.0f);
}
// Monta (apenas CPU) as rampas do mapa/modo atual; o envio para a GPU ocorre no thread GL.
void layoutRamps() {
    rampField=nexus::RampField{};
    const bool freeCity=selectedMap==0 && raceSession.phase==nexus::RacePhase::FreeDrive;
    const float cityProgress[4]={140.0f,300.0f,460.0f,620.0f};
    const float cityLateral[4]={-6.0f,6.0f,-6.0f,6.0f};
    const float circuitProgress[5]={900.0f,1800.0f,2700.0f,3600.0f,4500.0f};
    const float circuitLateral[5]={-5.5f,5.5f,-5.5f,5.5f,-5.5f};
    const int n=freeCity?4:5;
    for(int i=0;i<n;++i) {
        const float progress=freeCity?cityProgress[i]:circuitProgress[i];
        const float lateral=freeCity?cityLateral[i]:circuitLateral[i];
        const nexus::TrackSample sample=nexus::SampleTrack(selectedMap,progress);
        const Vec3 base=trackPoint(selectedMap,progress,lateral,0.0f);
        nexus::Ramp ramp;
        ramp.x=base.x; ramp.z=base.z;
        ramp.yaw=std::atan(sample.centerSlopePerProgress);
        ramp.length=10.0f; ramp.width=4.6f; ramp.height=1.9f;
        nexus::RampAdd(rampField,ramp);
    }
    rampVertices.clear();
    for(int i=0;i<rampField.count;++i) appendRampMesh(rampVertices,rampField.ramps[i]);
    rampMeshDirty=true;
}
void resetCityAgents() {
    for (int i=0;i<kCityTrafficCount;++i) {
        CityTrafficAgent& agent=cityTraffic[static_cast<std::size_t>(i)];
        agent.progress=55.0f+static_cast<float>(i)*73.0f;
        agent.direction=(i%2==0)?1:-1;
        agent.lane=(agent.direction>0)?-3.8f:3.8f;
        agent.speed=7.0f+static_cast<float>((i*3)%5)*1.35f;
        agent.vehicleModel=i%kTrafficCarCount;
    }
    for (int i=0;i<kCityPedestrianCount;++i) {
        CityPedestrianAgent& agent=cityPedestrians[static_cast<std::size_t>(i)];
        agent.progress=30.0f+static_cast<float>(i)*62.0f;
        agent.direction=((i/2)%2==0)?1:-1;
        agent.lateral=(i%2==0)?-45.0f:45.0f;
        agent.speed=0.65f+static_cast<float>(i%4)*0.12f;
    }
    cityAgentsInitialized=true;
}

void updateCityAgents(float dt) {
    if (!cityAgentsInitialized) resetCityAgents();
    cityWalkerPhase=std::remainder(cityWalkerPhase+dt*5.0f,2.0f*kPi);
    for (CityTrafficAgent& agent:cityTraffic) {
        float distanceToSignal=0.0f;
        if(agent.direction>0) {
            const float nextSignal=(std::floor(agent.progress/126.0f)+1.0f)*126.0f;
            distanceToSignal=nextSignal-agent.progress;
        } else {
            const float nextSignal=(std::ceil(agent.progress/126.0f)-1.0f)*126.0f;
            distanceToSignal=agent.progress-nextSignal;
        }
        const float approachSpeed=nexus::TrafficApproachSpeed(
            distanceToSignal,agent.direction,worldDayNightTimeSeconds,agent.speed);
        agent.progress+=static_cast<float>(agent.direction)*approachSpeed*dt;
        if(agent.progress<0.0f)agent.progress+=nexus::kTrackLengthMeters;
        if(agent.progress>=nexus::kTrackLengthMeters)agent.progress-=nexus::kTrackLengthMeters;
    }
    for (CityPedestrianAgent& agent:cityPedestrians) {
        agent.progress+=static_cast<float>(agent.direction)*agent.speed*dt;
        if (agent.progress<0.0f) agent.progress+=nexus::kTrackLengthMeters;
        if (agent.progress>=nexus::kTrackLengthMeters) agent.progress-=nexus::kTrackLengthMeters;
    }
}

void resetTrainingTargets() {
    const float progress[kTrainingTargetCount]={78.0f,162.0f,252.0f,342.0f,432.0f,522.0f};
    const float lateral[kTrainingTargetCount]={-24.0f,25.0f,-31.0f,31.0f,-24.0f,25.0f};
    for(int i=0;i<kTrainingTargetCount;++i) {
        const nexus::TrackSample sample=nexus::SampleTrack(0,progress[i]);
        const Vec3 position=trackPoint(0,progress[i],lateral[i],0.0f);
        TrainingTarget& target=trainingTargets[static_cast<std::size_t>(i)];
        target.x=position.x;
        target.z=position.z;
        target.yaw=std::atan(sample.centerSlopePerProgress);
        target.health=100;
        target.active=true;
    }
    trainingTargetsHit=0;
}
int activeTrainingTargets() {
    int count=0;
    for(const TrainingTarget& target:trainingTargets) if(target.active) ++count;
    return count;
}
void refreshWeaponProfile() {
    nexus::WeaponUpgradeLevels levels;
    levels.damage=nexus::UpgradeLevel(upgradeState,nexus::kUpgradeWeaponDamage);
    levels.magazine=nexus::UpgradeLevel(upgradeState,nexus::kUpgradeWeaponMagazine);
    levels.reload=nexus::UpgradeLevel(upgradeState,nexus::kUpgradeWeaponReload);
    weaponProfile=nexus::MakeWeaponProfile(selectedWeapon,levels);
}
void applyUpgradeScale() {
    const nexus::CarUpgradeScale scale=nexus::CarScaleFor(upgradeState);
    nexus::SetVehicleUpgradeScale({scale.acceleration,scale.maxSpeed,scale.grip,scale.brake});
}
void resetWeaponBank() {
    selectedWeapon=std::clamp(selectedWeapon,0,nexus::kWeaponTypeCount-1);
    for(int i=0;i<nexus::kWeaponTypeCount;++i) {
        nexus::WeaponUpgradeLevels levels;
        levels.damage=nexus::UpgradeLevel(upgradeState,nexus::kUpgradeWeaponDamage);
        levels.magazine=nexus::UpgradeLevel(upgradeState,nexus::kUpgradeWeaponMagazine);
        levels.reload=nexus::UpgradeLevel(upgradeState,nexus::kUpgradeWeaponReload);
        nexus::ResetWeaponWithProfile(weaponBank[static_cast<std::size_t>(i)],
            nexus::MakeWeaponProfile(i,levels),nexus::WeaponStartingReserve(i));
    }
    refreshWeaponProfile();
    weaponState=weaponBank[static_cast<std::size_t>(selectedWeapon)];
}
void awardCredits(int amount) {
    nexus::AddCredits(upgradeState,amount);
    ++upgradeVersion;
}
void fireTrainingRifle() {
    if(!playerOnFoot || selectedMap!=0 ||
       raceSession.phase!=nexus::RacePhase::FreeDrive || paused) return;
    if(!nexus::TryFireWeaponEx(weaponState,weaponProfile)) return;
    soldierRecoil=std::max(0.25f,weaponProfile.recoil);
    const Vec3 forward=forwardVector(playerState.yaw);
    TrainingTarget* best=nullptr;
    float bestAlong=std::numeric_limits<float>::max();
    for(TrainingTarget& target:trainingTargets) {
        if(!target.active) continue;
        const float dx=target.x-playerState.x;
        const float dz=target.z-playerState.z;
        const float along=dx*forward.x+dz*forward.z;
        const float side=std::fabs(dx*forward.z-dz*forward.x);
        if(along<=0.0f || along>weaponProfile.range || side>1.45f || along>=bestAlong) continue;
        bestAlong=along;
        best=&target;
    }
    if(best) {
        best->health-=weaponProfile.damage;
        if(best->health<=0) {
            best->health=0;
            best->active=false;
            ++trainingTargetsHit;
            awardCredits(100);
        }
    }
}

Vec3 cityAgentPosition(float progress,float lateral) {
    return trackPoint(0,progress,lateral,0.04f);
}
float cityAgentYaw(float progress,int direction) {
    const nexus::TrackSample sample=nexus::SampleTrack(0,progress);
    const float forwardYaw=std::atan(sample.centerSlopePerProgress);
    return forwardYaw+(direction<0?kPi:0.0f);
}
void resolveCityTrafficCollision(nexus::VehicleState& state) {
    for (const CityTrafficAgent& agent:cityTraffic) {
        const Vec3 position=cityAgentPosition(agent.progress,agent.lane);
        float dx=state.x-position.x;
        float dz=state.z-position.z;
        const float distanceSquared=dx*dx+dz*dz;
        if (distanceSquared>=7.0f) continue;
        const float distance=std::sqrt(std::max(0.0001f,distanceSquared));
        dx/=distance; dz/=distance;
        state.x+=dx*0.12f;
        state.z+=dz*0.12f;
        state.speed*=0.58f;
        state.lateralSpeed*=0.42f;
        state.collisionImpulse=std::max(state.collisionImpulse,4.0f);
        state.collided=true;
    }
}
void resolveCityTrafficCollision(nexus::PlayerState& state) {
    for (const CityTrafficAgent& agent:cityTraffic) {
        const Vec3 position=cityAgentPosition(agent.progress,agent.lane);
        float dx=state.x-position.x;
        float dz=state.z-position.z;
        const float distanceSquared=dx*dx+dz*dz;
        if (distanceSquared>=3.6f) continue;
        const float distance=std::sqrt(std::max(0.0001f,distanceSquared));
        state.x+=(dx/distance)*0.16f;
        state.z+=(dz/distance)*0.16f;
        state.speed*=0.28f;
    }
}
void resolveCityPedestrianCollision(nexus::PlayerState& state) {
    for (const CityPedestrianAgent& agent:cityPedestrians) {
        const Vec3 position=cityAgentPosition(agent.progress,agent.lateral);
        float dx=state.x-position.x;
        float dz=state.z-position.z;
        const float distanceSquared=dx*dx+dz*dz;
        if (distanceSquared>=1.45f) continue;
        const float distance=std::sqrt(std::max(0.0001f,distanceSquared));
        dx/=distance; dz/=distance;
        state.x+=dx*0.14f;
        state.z+=dz*0.14f;
        state.speed*=0.35f;
    }
}
float terrainHeight(int trackId, float progress, float lateral) {
    const float distance=std::fabs(lateral);
    if (trackId==1) {
        if (lateral < -34.0f) return -0.34f;
        if (lateral < -14.0f) return -0.11f;
        return -0.19f+0.07f*std::sin(progress*0.025f+lateral*0.06f);
    }
    if (trackId==2) {
        if (distance < 14.0f) return -0.19f;
        const float rise=std::min(24.0f,(distance-14.0f)*0.20f);
        const float rough=1.6f*std::sin(progress*0.018f+lateral*0.075f)
                         +0.9f*std::sin(progress*0.041f-lateral*0.033f);
        return -0.20f+rise+rough;
    }
    return -0.18f+0.025f*std::sin(progress*0.021f+lateral*0.12f);
}
void buildTerrainChunk(std::vector<Vertex>& out, int trackId,
                       float startProgress, float endProgress) {
    constexpr float progressStep=20.0f;
    constexpr float lateralStep=20.0f;
    for (float p=startProgress;p<endProgress;p+=progressStep) {
        const float nextP=std::min(endProgress,p+progressStep);
        for (float lateral=-100.0f;lateral<100.0f;lateral+=lateralStep) {
            const float nextLateral=lateral+lateralStep;
            const Vec3 a=trackPoint(trackId,p,lateral,terrainHeight(trackId,p,lateral));
            const Vec3 b=trackPoint(trackId,p,nextLateral,terrainHeight(trackId,p,nextLateral));
            const Vec3 c=trackPoint(trackId,nextP,nextLateral,terrainHeight(trackId,nextP,nextLateral));
            const Vec3 d=trackPoint(trackId,nextP,lateral,terrainHeight(trackId,nextP,lateral));
            const float mid=(lateral+nextLateral)*0.5f;
            if (trackId==1 && mid < -34.0f) {
                quad(out,a,b,c,d,0.035f,0.27f,0.43f);
            } else if (trackId==1 && mid < -14.0f) {
                quad(out,a,b,c,d,0.76f,0.64f,0.40f);
            } else if (trackId==2) {
                const float shade=0.17f+0.025f*std::sin(p*0.015f+mid*0.08f);
                quad(out,a,b,c,d,shade,shade+0.09f,shade+0.035f);
            } else if (trackId==0) {
                quad(out,a,b,c,d,0.105f,0.12f,0.145f);
            } else {
                quad(out,a,b,c,d,0.20f,0.38f,0.22f);
            }
        }
    }
}
void buildRoadChunk(std::vector<Vertex>& out, int trackId,
                    float startProgress, float endProgress) {
    const float halfWidth=nexus::GetTrackDefinition(trackId).roadHalfWidthMeters;
    for (float p=startProgress;p<endProgress;p+=10.0f) {
        const float nextP=std::min(endProgress,p+10.0f);
        const float stripeIndex=std::floor(p/10.0f);
        const Vec3 left0=trackPoint(trackId,p,-halfWidth,0.012f);
        const Vec3 right0=trackPoint(trackId,p,halfWidth,0.012f);
        const Vec3 left1=trackPoint(trackId,nextP,-halfWidth,0.012f);
        const Vec3 right1=trackPoint(trackId,nextP,halfWidth,0.012f);
        quad(out,left0,right0,right1,left1,0.115f,0.125f,0.145f);

        const Vec3 leftShoulder0=trackPoint(trackId,p,-halfWidth-2.4f,0.0f);
        const Vec3 leftShoulder1=trackPoint(trackId,nextP,-halfWidth-2.4f,0.0f);
        const Vec3 rightShoulder0=trackPoint(trackId,p,halfWidth+2.4f,0.0f);
        const Vec3 rightShoulder1=trackPoint(trackId,nextP,halfWidth+2.4f,0.0f);
        const bool redStripe=static_cast<int>(stripeIndex)%2==0;
        const float curbR=redStripe?0.76f:0.88f;
        const float curbG=redStripe?0.07f:0.88f;
        const float curbB=redStripe?0.09f:0.88f;
        quad(out,leftShoulder0,left0,left1,leftShoulder1,curbR,curbG,curbB);
        quad(out,right0,rightShoulder0,rightShoulder1,right1,curbR,curbG,curbB);

        if (static_cast<int>(stripeIndex)%4==0) {
            const Vec3 centerA=trackPoint(trackId,p,-0.18f,0.026f);
            const Vec3 centerB=trackPoint(trackId,p,0.18f,0.026f);
            const Vec3 centerC=trackPoint(trackId,std::min(nextP,p+5.0f),0.18f,0.026f);
            const Vec3 centerD=trackPoint(trackId,std::min(nextP,p+5.0f),-0.18f,0.026f);
            quad(out,centerA,centerB,centerC,centerD,0.92f,0.83f,0.62f);
        }
        const Vec3 edgeL0=trackPoint(trackId,p,-halfWidth+0.35f,0.028f);
        const Vec3 edgeL1=trackPoint(trackId,nextP,-halfWidth+0.35f,0.028f);
        const Vec3 edgeR0=trackPoint(trackId,p,halfWidth-0.35f,0.028f);
        const Vec3 edgeR1=trackPoint(trackId,nextP,halfWidth-0.35f,0.028f);
        quad(out,edgeL0,trackPoint(trackId,p,-halfWidth+0.52f,0.028f),
             trackPoint(trackId,nextP,-halfWidth+0.52f,0.028f),edgeL1,0.88f,0.88f,0.82f);
        quad(out,trackPoint(trackId,p,halfWidth-0.52f,0.028f),edgeR0,edgeR1,
             trackPoint(trackId,nextP,halfWidth-0.52f,0.028f),0.88f,0.88f,0.82f);
    }

    // Low roadside safety rails: short posts are independently generated per segment.
    for (float p=std::ceil(startProgress/24.0f)*24.0f;p<endProgress;p+=24.0f) {
        for (float side : {-1.0f,1.0f}) {
            const Vec3 post=trackPoint(trackId,p,side*(halfWidth+2.65f),0.72f);
            box(out,post,{0.24f,1.35f,0.30f},0.48f,0.53f,0.57f);
            const Vec3 rail=trackPoint(trackId,p,side*(halfWidth+2.65f),1.25f);
            box(out,rail,{0.18f,0.20f,4.0f},0.68f,0.70f,0.72f);
        }
    }
}
void buildCityTree(std::vector<Vertex>& out,Vec3 base,float size,int variant) {
    const float trunkHeight=size*1.65f;
    box(out,{base.x,base.y+trunkHeight*0.5f,base.z},
        {size*0.18f,trunkHeight,size*0.18f},0.28f,0.16f,0.075f);
    const float green=0.20f+static_cast<float>(variant%3)*0.045f;
    pyramid(out,{base.x,base.y+trunkHeight+size*0.38f,base.z},
            size*1.35f,size*1.05f,size*1.35f,0.08f,green,0.13f);
    pyramid(out,{base.x,base.y+trunkHeight+size*0.88f,base.z},
            size*0.92f,size*0.82f,size*0.92f,0.07f,green+0.04f,0.12f);
}
void buildCityParkedCar(std::vector<Vertex>& out,Vec3 base,int variant) {
    const float colors[5][3]={{0.70f,0.045f,0.055f},{0.07f,0.22f,0.62f},
        {0.76f,0.72f,0.62f},{0.12f,0.14f,0.17f},{0.78f,0.48f,0.055f}};
    const float* paint=colors[variant%5];
    box(out,{base.x,base.y+0.67f,base.z},{1.88f,0.76f,4.25f},paint[0],paint[1],paint[2]);
    box(out,{base.x,base.y+1.12f,base.z+0.18f},{1.54f,0.62f,2.12f},
        paint[0]*0.82f,paint[1]*0.82f,paint[2]*0.82f);
    box(out,{base.x,base.y+1.18f,base.z-0.44f},{1.34f,0.40f,0.07f},0.055f,0.16f,0.22f);
    box(out,{base.x,base.y+1.18f,base.z+0.88f},{1.28f,0.40f,0.07f},0.055f,0.16f,0.22f);
    for(float side:{-1.0f,1.0f}) {
        box(out,{base.x+side*0.79f,base.y+1.16f,base.z+0.18f},
            {0.06f,0.36f,1.45f},0.045f,0.13f,0.18f);
        for(float axle:{-1.32f,1.34f}) {
            cylinderX(out,{base.x+side*0.91f,base.y+0.43f,base.z+axle},
                      0.36f,0.18f,0.035f,0.04f,0.045f);
            cylinderX(out,{base.x+side*1.01f,base.y+0.43f,base.z+axle},
                      0.17f,0.035f,0.42f,0.44f,0.46f);
        }
        box(out,{base.x+side*0.79f,base.y+0.54f,base.z-1.90f},
            {0.10f,0.16f,0.10f},0.88f,0.90f,0.82f);
        box(out,{base.x+side*0.79f,base.y+0.54f,base.z+1.90f},
            {0.10f,0.16f,0.10f},0.88f,0.045f,0.025f);
    }
}
void buildCityProps(std::vector<Vertex>& out,float startProgress,float endProgress) {
    const float half=nexus::GetTrackDefinition(0).roadHalfWidthMeters;

    // Two connected side avenues run parallel to the central boulevard.
    for(float side:{-1.0f,1.0f}) {
        for(float p=startProgress;p<endProgress;p+=18.0f) {
            const float nextP=std::min(endProgress,p+18.0f);
            const float center=side*58.0f;
            quad(out,trackPoint(0,p,center-4.5f,0.035f),
                 trackPoint(0,p,center+4.5f,0.035f),
                 trackPoint(0,nextP,center+4.5f,0.035f),
                 trackPoint(0,nextP,center-4.5f,0.035f),0.105f,0.115f,0.13f);
            // Lane divider and curb-side parking bay marking.
            quad(out,trackPoint(0,p,center-0.08f,0.052f),
                 trackPoint(0,p,center+0.08f,0.052f),
                 trackPoint(0,std::min(nextP,p+8.0f),center+0.08f,0.052f),
                 trackPoint(0,std::min(nextP,p+8.0f),center-0.08f,0.052f),
                 0.80f,0.79f,0.70f);
        }
    }

    // Cross streets, zebra crossings, stop lines, turn arrows and signal heads.
    const int firstCross=static_cast<int>(std::ceil(startProgress/126.0f));
    for(int crossIndex=firstCross;;++crossIndex) {
        const float p=static_cast<float>(crossIndex)*126.0f;
        if(p>=endProgress) break;
        if(p<startProgress+8.0f||p>nexus::kTrackLengthMeters-8.0f) continue;
        quad(out,trackPoint(0,p-4.2f,-88.0f,0.045f),
             trackPoint(0,p-4.2f,88.0f,0.045f),
             trackPoint(0,p+4.2f,88.0f,0.045f),
             trackPoint(0,p+4.2f,-88.0f,0.045f),0.10f,0.11f,0.13f);
        for(int stripe=0;stripe<9;++stripe) {
            const float lateral=-10.0f+static_cast<float>(stripe)*2.5f;
            quad(out,trackPoint(0,p-3.2f,lateral,0.07f),
                 trackPoint(0,p-3.2f,lateral+1.25f,0.07f),
                 trackPoint(0,p-2.0f,lateral+1.25f,0.07f),
                 trackPoint(0,p-2.0f,lateral,0.07f),0.88f,0.86f,0.78f);
        }
        for(float side:{-1.0f,1.0f}) {
            quad(out,trackPoint(0,p-6.0f,side*16.0f,0.07f),
                 trackPoint(0,p-6.0f,side*24.0f,0.07f),
                 trackPoint(0,p-5.5f,side*24.0f,0.07f),
                 trackPoint(0,p-5.5f,side*16.0f,0.07f),0.87f,0.86f,0.77f);
            const Vec3 signal=trackPoint(0,p-7.5f,side*12.5f,0.0f);
            if (!appendCityAssetInstance(out,kCityTrafficLight,p-7.5f,side*12.5f,
                                         side,1.6f,1.6f,6.0f,false)) {
                box(out,{signal.x,signal.y+2.6f,signal.z},{0.18f,5.2f,0.18f},0.16f,0.17f,0.18f);
                box(out,{signal.x,signal.y+5.25f,signal.z},{0.52f,1.38f,0.46f},0.055f,0.065f,0.075f);
                for(int light=0;light<3;++light) {
                    const float y=signal.y+5.68f-static_cast<float>(light)*0.40f;
                    const float red=light==0?0.96f:0.16f;
                    const float amber=light==1?0.94f:0.17f;
                    const float green=light==2?0.68f:0.10f;
                    box(out,{signal.x,y,signal.z+0.24f},{0.24f,0.23f,0.035f},red,amber,green);
                }
            }
        }
    }

    // Global facade grid: consistent alignment prevents buildings shifting at chunk joins.
    const int firstBuilding=std::max(0,static_cast<int>(std::ceil((startProgress-18.0f)/42.0f)));
    for(int index=firstBuilding;;++index) {
        const float p=18.0f+static_cast<float>(index)*42.0f;
        if(p>=endProgress) break;
        if(p<startProgress) continue;
        for(float side:{-1.0f,1.0f}) {
            const float lateral=side*(half+15.0f+static_cast<float>((index*7)%5)*4.0f);
            const float height=22.0f+static_cast<float>((index*11+(side>0?3:0))%6)*7.0f;
            const int buildingAsset=(index%7==0)?kCityCornerShop:
                                    ((index%3==0)?kCityHighrise:kCityApartment);
            const int importedBuildingStrideByQuality[4]={4,3,2,1};
            const int importedBuildingStride=importedBuildingStrideByQuality[
                std::clamp(graphicsQuality,0,3)];
            const bool useDetailedCityAsset=(index%importedBuildingStride)==0;
            if (useDetailedCityAsset &&
                appendCityAssetInstance(out,buildingAsset,p,lateral,side,
                                        42.0f,34.0f,height+12.0f,true)) continue;
            const int floors=std::max(2,static_cast<int>(height/5.2f));
            const float shade=0.16f+static_cast<float>(index%4)*0.035f;
            const float facadeX=lateral-side*5.07f;
            box(out,trackPoint(0,p,lateral,height*0.5f),{10.0f,height,14.0f},
                shade,shade+0.028f,shade+0.060f);
            // Foundation, roof parapet and floor separation.
            box(out,trackPoint(0,p,lateral,0.32f),{10.15f,0.64f,14.12f},
                0.095f,0.105f,0.12f);
            for(int floor=1;floor<floors;++floor) {
                const float y=height*static_cast<float>(floor)/floors;
                box(out,trackPoint(0,p,lateral-side*5.09f,y),
                    {0.12f,0.13f,14.05f},shade*0.66f,shade*0.69f,shade*0.73f);
            }
            box(out,trackPoint(0,p,lateral,height-0.18f),{10.25f,0.36f,14.2f},
                0.12f,0.13f,0.15f);

            // Recessed street-facing windows, frames and small balconies.
            for(int floor=0;floor<floors;++floor) {
                const float y=(static_cast<float>(floor)+0.54f)*height/floors;
                const float windowH=std::min(1.65f,height/floors*0.54f);
                for(int bay=0;bay<3;++bay) {
                    const float z=-4.35f+static_cast<float>(bay)*4.35f;
                    const float tint=0.10f+static_cast<float>((index+floor+bay)%3)*0.025f;
                    box(out,trackPoint(0,p-z,lateral-side*5.14f,y+windowH*0.5f),
                        {0.08f,windowH,2.15f},tint,0.32f+tint,0.45f+tint);
                    box(out,trackPoint(0,p-z,lateral-side*5.22f,y+windowH*0.5f),
                        {0.045f,windowH+0.16f,0.075f},0.31f,0.33f,0.36f);
                    box(out,trackPoint(0,p-z,lateral-side*5.22f,y+windowH*0.5f),
                        {0.045f,0.075f,2.30f},0.31f,0.33f,0.36f);
                    box(out,trackPoint(0,p-z,lateral-side*5.36f,y-0.18f),
                        {0.62f,0.10f,2.36f},0.20f,0.22f,0.25f);
                }
            }

            // Ground-floor shopfronts, lit awning panels and a recessed entrance.
            const float shopY=2.15f;
            box(out,trackPoint(0,p,lateral-side*5.16f,shopY),
                {0.08f,2.30f,7.8f},0.045f,0.15f,0.20f);
            box(out,trackPoint(0,p,lateral-side*5.25f,3.55f),
                {0.18f,0.68f,8.7f},0.72f,0.17f,0.075f);
            box(out,trackPoint(0,p,lateral-side*5.37f,3.56f),
                {0.05f,0.12f,7.6f},0.96f,0.70f,0.42f);
            box(out,trackPoint(0,p,lateral-side*5.23f,1.25f),
                {0.12f,2.35f,1.25f},0.15f,0.20f,0.23f);
            box(out,trackPoint(0,p,lateral-side*5.31f,1.25f),
                {0.04f,1.95f,0.82f},0.08f,0.27f,0.33f);

            // Rooftop HVAC boxes and a small antenna silhouette.
            for(int unit=0;unit<2;++unit) {
                const float z=-3.0f+static_cast<float>(unit)*6.0f;
                const Vec3 hvac=trackPoint(0,p,lateral+side*1.8f,height+0.62f);
                box(out,{hvac.x,hvac.y,hvac.z+z},{2.0f,1.0f,1.5f},
                    0.25f,0.27f,0.29f);
                box(out,{hvac.x,hvac.y+0.52f,hvac.z+z},{1.5f,0.10f,1.1f},
                    0.12f,0.14f,0.16f);
            }
            box(out,trackPoint(0,p,lateral+side*1.8f,height+2.8f),
                {0.12f,4.0f,0.12f},0.22f,0.23f,0.24f);
        }
    }

    // Sidewalks, curbs, mature trees, benches and street furniture.
    for(float p=startProgress;p<endProgress;p+=42.0f) {
        for(float side:{-1.0f,1.0f}) {
            box(out,trackPoint(0,p,side*52.5f,0.16f),
                {0.35f,0.32f,5.0f},0.39f,0.41f,0.43f);
            if (!appendCityAssetInstance(out,kCityStreetLight,p,side*50.5f,side,
                                         1.8f,1.8f,8.5f,false)) {
                box(out,trackPoint(0,p,side*50.5f,4.1f),
                    {0.20f,8.2f,0.20f},0.16f,0.18f,0.21f);
                box(out,trackPoint(0,p,side*49.8f,8.12f),
                    {1.5f,0.14f,0.18f},0.20f,0.22f,0.24f);
                box(out,trackPoint(0,p,side*49.1f,7.98f),
                    {0.72f,0.16f,0.55f},0.98f,0.78f,0.48f);
            }
            if(static_cast<int>(std::floor(p/42.0f))%2==0) {
                const float treeLateral=side*45.0f;
                buildCityTree(out,trackPoint(0,p,treeLateral,0.0f),2.2f,
                    static_cast<int>(std::floor(p/42.0f)));
                const Vec3 bench=trackPoint(0,p+11.0f,side*45.8f,0.0f);
                if (!appendCityAssetInstance(out,kCityBench,p+11.0f,side*45.8f,
                                             side,2.0f,1.0f,1.3f,false)) {
                    box(out,{bench.x,bench.y+0.42f,bench.z},{1.75f,0.16f,0.55f},0.30f,0.17f,0.08f);
                    box(out,{bench.x,bench.y+0.76f,bench.z+0.23f},
                        {1.75f,0.54f,0.12f},0.31f,0.18f,0.09f);
                }
                if (!appendCityAssetInstance(out,kCityTrashBin,p+15.0f,side*44.4f,
                                             side,0.75f,0.75f,1.35f,false))
                    box(out,trackPoint(0,p+15.0f,side*44.4f,0.55f),
                        {0.42f,1.10f,0.42f},0.11f,0.12f,0.13f);
            }
        }
    }

    // Bus shelters are placed beside the avenues, away from the main carriageway.
    for(float p=startProgress;p<endProgress;p+=252.0f) {
        for(float side:{-1.0f,1.0f}) {
            if (!appendCityAssetInstance(out,kCityBusStop,p+21.0f,side*54.5f,
                                         side,5.2f,2.5f,3.8f,false)) {
                const Vec3 stop=trackPoint(0,p+21.0f,side*54.5f,1.55f);
                box(out,stop,{4.0f,0.20f,1.8f},0.12f,0.25f,0.18f);
                box(out,{stop.x,stop.y+0.9f,stop.z},{0.10f,1.8f,1.6f},0.18f,0.36f,0.42f);
            }
        }
    }

    // A few parked cars make the side avenues feel occupied without introducing AI traffic.
    for(float p=startProgress;p<endProgress;p+=126.0f) {
        for(float side:{-1.0f,1.0f}) {
            const Vec3 parked=trackPoint(0,p+34.0f,side*72.0f,0.0f);
            buildCityParkedCar(out,parked,static_cast<int>(std::floor(p/126.0f))+
                               (side>0.0f?2:0));
        }
    }

    const float landmark=std::floor(std::max(0.0f,startProgress)/nexus::kTrackLengthMeters)*
                         nexus::kTrackLengthMeters+540.0f;
    if(landmark>=startProgress&&landmark<endProgress) {
        const Vec3 left=trackPoint(0,landmark,-12.6f,3.2f);
        const Vec3 right=trackPoint(0,landmark,12.6f,3.2f);
        box(out,left,{1.0f,6.4f,1.2f},0.12f,0.17f,0.24f);
        box(out,right,{1.0f,6.4f,1.2f},0.12f,0.17f,0.24f);
        box(out,trackPoint(0,landmark,0.0f,6.0f),{26.0f,1.0f,1.4f},0.78f,0.045f,0.075f);
        box(out,trackPoint(0,landmark,0.0f,6.75f),{18.0f,0.12f,1.45f},0.95f,0.20f,0.22f);
    }
}
void buildCoastProps(std::vector<Vertex>& out, float startProgress, float endProgress) {
    const float half=nexus::GetTrackDefinition(1).roadHalfWidthMeters;
    for (float p=startProgress+16.0f;p<endProgress;p+=46.0f) {
        const int index=static_cast<int>(p/46.0f);
        palmTree(out,trackPoint(1,p,half+13.0f+static_cast<float>(index%3)*3.0f,0.0f).x,
                 trackPoint(1,p,half+13.0f+static_cast<float>(index%3)*3.0f,0.0f).z,1.25f);
        if (index%2==0) {
            palmTree(out,trackPoint(1,p,-half-18.0f,0.0f).x,
                     trackPoint(1,p,-half-18.0f,0.0f).z,1.0f);
        }
        if (index%3==0) {
            const Vec3 hut=trackPoint(1,p,half+34.0f,2.2f);
            box(out,hut,{7.0f,4.4f,8.0f},0.55f,0.33f,0.17f);
            pyramid(out,trackPoint(1,p,half+34.0f,4.4f),8.2f,2.8f,9.2f,
                    0.40f,0.12f,0.10f);
        }
        if (index%2==0) {
            const float beachSide=half+24.0f;
            box(out,trackPoint(1,p,beachSide,1.0f),{0.12f,2.0f,0.12f},
                0.34f,0.22f,0.12f);
            pyramid(out,trackPoint(1,p,beachSide,2.1f),3.0f,0.65f,3.0f,
                    index%4==0?0.88f:0.12f,index%4==0?0.27f:0.42f,0.16f);
            box(out,trackPoint(1,p,-half-8.0f,0.65f),{0.22f,1.3f,0.22f},
                0.78f,0.72f,0.57f);
        }
    }
    const float landmark=std::floor(std::max(0.0f,startProgress)/nexus::kTrackLengthMeters)*nexus::kTrackLengthMeters+720.0f;
    if (landmark>=startProgress && landmark<endProgress) {
        const Vec3 base=trackPoint(1,landmark,-58.0f,8.0f);
        box(out,base,{5.0f,16.0f,5.0f},0.88f,0.84f,0.72f);
        box(out,{base.x,base.y+8.2f,base.z},{5.5f,2.4f,5.5f},0.78f,0.07f,0.08f);
        pyramid(out,{base.x,base.y+9.6f,base.z},5.6f,3.0f,5.6f,
                0.90f,0.88f,0.79f);
    }
}
void buildMountainProps(std::vector<Vertex>& out, float startProgress, float endProgress) {
    const float half=nexus::GetTrackDefinition(2).roadHalfWidthMeters;
    for (float p=startProgress+14.0f;p<endProgress;p+=38.0f) {
        const int index=static_cast<int>(p/38.0f);
        for (float side : {-1.0f,1.0f}) {
            const float lateral=side*(half+28.0f+static_cast<float>(index%4)*6.0f);
            const float height=27.0f+static_cast<float>((index*7)%5)*10.0f;
            pyramid(out,trackPoint(2,p,lateral,height*0.2f),42.0f, height, 56.0f,
                    0.18f,0.29f,0.22f);
            if (index%2==0) {
                const Vec3 rock=trackPoint(2,p,side*(half+7.0f),0.6f);
                box(out,rock,{2.8f,1.2f,3.5f},0.30f,0.32f,0.29f);
            }
            // High-contrast reflector posts and occasional mountain warning boards.
            const float postLateral=side*(half+5.8f);
            box(out,trackPoint(2,p,postLateral,0.82f),{0.18f,1.64f,0.20f},
                0.75f,0.77f,0.73f);
            box(out,trackPoint(2,p,postLateral,1.38f),{0.24f,0.28f,0.22f},
                0.88f,0.12f,0.10f);
            if (index%3==0) {
                box(out,trackPoint(2,p,side*(half+10.0f),2.8f),
                    {2.1f,1.8f,0.18f},0.12f,0.22f,0.18f);
                box(out,trackPoint(2,p,side*(half+10.0f),2.8f),
                    {1.55f,0.14f,0.20f},0.92f,0.76f,0.27f);
            }
        }
    }
    const float landmark=std::floor(std::max(0.0f,startProgress)/nexus::kTrackLengthMeters)*nexus::kTrackLengthMeters+1080.0f;
    if (landmark>=startProgress && landmark<endProgress) {
        box(out,trackPoint(2,landmark,-12.3f,3.2f),{2.2f,6.4f,16.0f},0.23f,0.25f,0.25f);
        box(out,trackPoint(2,landmark,12.3f,3.2f),{2.2f,6.4f,16.0f},0.23f,0.25f,0.25f);
        box(out,trackPoint(2,landmark,0.0f,6.4f),{25.0f,2.2f,17.0f},0.19f,0.21f,0.22f);
        box(out,trackPoint(2,landmark,0.0f,1.8f),{21.8f,0.25f,0.25f},0.08f,0.09f,0.10f);
    }
}
void buildWorldChunk(int segment, std::vector<Vertex>& out) {
    out.clear();
    const float start=static_cast<float>(segment)*nexus::kWorldChunkLengthMeters;
    const float end=start+nexus::kWorldChunkLengthMeters;
    buildTerrainChunk(out,selectedMap,start,end);
    buildRoadChunk(out,selectedMap,start,end);
    if (selectedMap==0) buildCityProps(out,start,end);
    else if (selectedMap==1) buildCoastProps(out,start,end);
    else buildMountainProps(out,start,end);
    // Start/finish gantry repeats at every lap boundary.
    const int firstLap=std::max(0,static_cast<int>(std::floor(start/nexus::kTrackLengthMeters)));
    for (int lap=firstLap;lap<=firstLap+1;++lap) {
        const float p=static_cast<float>(lap)*nexus::kTrackLengthMeters;
        if (p>=start && p<end) {
            const Vec3 left=trackPoint(selectedMap,p,-12.4f,3.0f);
            const Vec3 right=trackPoint(selectedMap,p,12.4f,3.0f);
            box(out,left,{0.8f,6.0f,0.9f},0.70f,0.07f,0.09f);
            box(out,right,{0.8f,6.0f,0.9f},0.70f,0.07f,0.09f);
            box(out,trackPoint(selectedMap,p,0.0f,5.9f),{25.5f,0.9f,1.0f},
                0.80f,0.07f,0.09f);
        }
    }
}

void cylinderX(std::vector<Vertex>& out, Vec3 center, float radius, float width,
               float r, float g, float blue) {
    constexpr int segments=18;
    for (int i=0;i<segments;++i) {
        const float a0=2.0f*kPi*static_cast<float>(i)/segments;
        const float a1=2.0f*kPi*static_cast<float>(i+1)/segments;
        const float y0=std::cos(a0)*radius, z0=std::sin(a0)*radius;
        const float y1=std::cos(a1)*radius, z1=std::sin(a1)*radius;
        Vec3 l0{center.x-width*0.5f,center.y+y0,center.z+z0};
        Vec3 l1{center.x-width*0.5f,center.y+y1,center.z+z1};
        Vec3 r0{center.x+width*0.5f,center.y+y0,center.z+z0};
        Vec3 r1{center.x+width*0.5f,center.y+y1,center.z+z1};
        quad(out,l0,r0,r1,l1,r,g,blue);
        triangle(out,{center.x-width*0.5f,center.y,center.z},l1,l0,r*0.72f,g*0.72f,blue*0.72f);
        triangle(out,{center.x+width*0.5f,center.y,center.z},r0,r1,r,g,blue);
    }
}
void buildCar() {
    carVertices.clear();
    float bodyR=0.055f, bodyG=0.065f, bodyB=0.075f;
    if (selectedVehicle==1) { bodyR=0.68f; bodyG=0.035f; bodyB=0.045f; }
    if (selectedVehicle==2) { bodyR=0.54f; bodyG=0.58f; bodyB=0.63f; }

    // Distinct proportions keep each selectable fallback recognizable.
    const float width=selectedVehicle==1?2.02f:(selectedVehicle==2?2.18f:2.10f);
    const float length=selectedVehicle==1?4.72f:(selectedVehicle==2?4.58f:4.50f);
    const float bodyY=selectedVehicle==0?0.54f:(selectedVehicle==2?0.63f:0.60f);
    const float bodyHeight=selectedVehicle==0?0.40f:(selectedVehicle==2?0.54f:0.48f);
    box(carVertices,{0.0f,bodyY,0.0f},{width,bodyHeight,length},bodyR,bodyG,bodyB);

    if (selectedVehicle==0) {
        // Centenario-inspired low wedge, long front deck and compact cabin.
        box(carVertices,{0.0f,0.78f,-1.20f},{width*0.96f,0.22f,1.82f},
            bodyR*1.08f,bodyG*1.08f,bodyB*1.08f);
        box(carVertices,{0.0f,1.02f,0.42f},{1.58f,0.55f,1.72f},
            bodyR*0.88f,bodyG*0.88f,bodyB*0.88f);
        box(carVertices,{0.0f,1.30f,0.36f},{1.36f,0.08f,1.12f},
            bodyR*0.72f,bodyG*0.72f,bodyB*0.72f);
    } else if (selectedVehicle==1) {
        // GT-R-style taller coupe cabin and broad rear quarters.
        box(carVertices,{0.0f,0.88f,-1.20f},{width*0.97f,0.34f,1.78f},
            bodyR*1.08f,bodyG*1.08f,bodyB*1.08f);
        box(carVertices,{0.0f,1.13f,0.38f},{1.76f,0.76f,2.08f},
            bodyR*0.92f,bodyG*0.92f,bodyB*0.92f);
        box(carVertices,{0.0f,1.51f,0.28f},{1.50f,0.12f,1.30f},
            bodyR*0.78f,bodyG*0.78f,bodyB*0.78f);
    } else {
        // Classic muscle profile: high beltline, upright roof and a longer hood.
        box(carVertices,{0.0f,0.96f,-1.22f},{width*0.98f,0.40f,1.88f},
            bodyR*1.05f,bodyG*1.05f,bodyB*1.05f);
        box(carVertices,{0.0f,1.21f,0.42f},{1.80f,0.78f,1.92f},
            bodyR*0.90f,bodyG*0.90f,bodyB*0.90f);
        box(carVertices,{0.0f,1.60f,0.38f},{1.62f,0.13f,1.24f},
            bodyR*0.76f,bodyG*0.76f,bodyB*0.76f);
    }

    // Tinted glazing, pillars, mirrors and door seams.
    const float windowY=selectedVehicle==0?1.27f:(selectedVehicle==2?1.53f:1.49f);
    const float windowHeight=selectedVehicle==0?0.22f:0.30f;
    box(carVertices,{0.0f,windowY,-0.28f},{1.58f,windowHeight,0.08f},0.10f,0.25f,0.32f);
    box(carVertices,{0.0f,windowY,1.04f},{1.54f,windowHeight,0.08f},0.09f,0.22f,0.30f);
    for (float side : {-1.0f,1.0f}) {
        const float cabinY=selectedVehicle==0?1.03f:(selectedVehicle==2?1.22f:1.12f);
        const float cabinHeight=selectedVehicle==0?0.40f:(selectedVehicle==2?0.57f:0.52f);
        box(carVertices,{side*0.80f,cabinY,0.36f},{0.04f,cabinHeight,1.78f},
            bodyR*0.70f,bodyG*0.70f,bodyB*0.70f);
        box(carVertices,{side*0.91f,1.30f,0.34f},{0.035f,0.34f,0.72f},
            0.055f,0.16f,0.22f);
        box(carVertices,{side*1.12f,1.17f,-0.72f},{0.34f,0.15f,0.36f},
            bodyR*0.74f,bodyG*0.74f,bodyB*0.74f);
        box(carVertices,{side*1.08f,0.47f,0.12f},{0.12f,0.17f,2.35f},
            0.075f,0.085f,0.095f);
        box(carVertices,{side*0.96f,0.88f,-1.48f},{0.05f,0.08f,0.72f},
            0.17f,0.18f,0.19f);
    }

    // Front fascia, grille, splitter, rear diffuser and lighting.
    box(carVertices,{0.0f,0.45f,-2.29f},{2.10f,0.20f,0.16f},0.07f,0.08f,0.09f);
    box(carVertices,{0.0f,0.56f,-2.31f},{0.88f,0.20f,0.045f},0.015f,0.02f,0.025f);
    box(carVertices,{-0.72f,0.88f,-2.12f},{0.38f,0.14f,0.06f},0.88f,0.93f,1.0f);
    box(carVertices,{0.72f,0.88f,-2.12f},{0.38f,0.14f,0.06f},0.88f,0.93f,1.0f);
    box(carVertices,{-0.72f,0.85f,2.16f},{0.38f,0.14f,0.06f},0.95f,0.025f,0.025f);
    box(carVertices,{0.72f,0.85f,2.16f},{0.38f,0.14f,0.06f},0.95f,0.025f,0.025f);
    box(carVertices,{0.0f,0.48f,2.30f},{1.72f,0.18f,0.16f},0.08f,0.09f,0.10f);
    box(carVertices,{0.0f,0.36f,2.18f},{1.25f,0.12f,0.28f},0.035f,0.04f,0.045f);

    // Hood vents and restrained model-specific accents.
    for (float side : {-1.0f,1.0f}) {
        box(carVertices,{side*0.42f,0.91f,-1.38f},{0.22f,0.025f,0.48f},
            0.025f,0.03f,0.035f);
    }
    if (selectedVehicle==1) {
        box(carVertices,{-0.76f,1.28f,1.95f},{0.12f,0.52f,0.12f},0.10f,0.11f,0.12f);
        box(carVertices,{0.76f,1.28f,1.95f},{0.12f,0.52f,0.12f},0.10f,0.11f,0.12f);
        box(carVertices,{0.0f,1.56f,1.95f},{1.72f,0.12f,0.32f},0.10f,0.11f,0.12f);
    } else if (selectedVehicle==0) {
        box(carVertices,{0.0f,0.38f,-2.25f},{1.82f,0.07f,0.22f},
            0.035f,0.04f,0.045f);
        box(carVertices,{0.0f,0.72f,1.92f},{1.78f,0.10f,0.22f},
            0.08f,0.09f,0.10f);
    } else {
        box(carVertices,{0.0f,0.44f,-2.25f},{1.55f,0.08f,0.16f},
            bodyR*0.70f,bodyG*0.70f,bodyB*0.70f);
        box(carVertices,{0.0f,1.30f,1.96f},{1.85f,0.12f,0.26f},
            bodyR*0.82f,bodyG*0.82f,bodyB*0.82f);
    }
}

void buildWheelMesh() {
    wheelVertices.clear();
    const float radius=selectedVehicle==0?0.37f:(selectedVehicle==1?0.39f:0.45f);
    cylinderX(wheelVertices,{0.0f,0.0f,0.0f},radius,0.28f,0.035f,0.038f,0.042f);
    cylinderX(wheelVertices,{0.0f,0.0f,0.0f},radius*0.62f,0.30f,0.46f,0.49f,0.53f);
    cylinderX(wheelVertices,{0.0f,0.0f,0.0f},radius*0.43f,0.315f,0.12f,0.14f,0.17f);
    cylinderX(wheelVertices,{0.0f,0.0f,0.0f},radius*0.13f,0.325f,0.70f,0.73f,0.77f);
}

Mat4 wheelModelMatrix(const nexus::VehicleState& state, int wheelIndex,
                      float steeringAngle) {
    const bool front=wheelIndex<2;
    const float side=(wheelIndex%2==0)?-1.0f:1.0f;
    const float wheelbase=selectedVehicle==1?1.48f:(selectedVehicle==2?1.39f:1.35f);
    const float z=front?-wheelbase:wheelbase;
    const float y=0.43f-state.suspensionCompression[static_cast<std::size_t>(wheelIndex)]+0.12f;
    Mat4 local=multiply(translation(side*1.06f,y,z),
        multiply(rotationY(front?steeringAngle:0.0f),rotationX(wheelRotationAngle)));
    return multiply(carModelMatrix(state),local);
}

GLuint compileShader(GLenum type, const char* source) {
    GLuint shader=glCreateShader(type);
    glShaderSource(shader,1,&source,nullptr);
    glCompileShader(shader);
    GLint ok=GL_FALSE;
    glGetShaderiv(shader,GL_COMPILE_STATUS,&ok);
    if (ok!=GL_TRUE) {
        char log[1024]={0};
        glGetShaderInfoLog(shader,sizeof(log),nullptr,log);
        LOGE("Shader compilation failed: %s",log);
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}
const char* vertexShaderSource=R"GLSL(#version 300 es
layout(location=0) in vec3 aPosition;
layout(location=1) in vec3 aColor;
layout(location=2) in vec2 aUv;
layout(location=3) in vec3 aNormal;
uniform mat4 uMvp;
uniform mat4 uModel;
out vec3 vColor;
out vec2 vUv;
out vec3 vWorldPosition;
out vec3 vWorldNormal;
void main(){
    vec4 world=uModel*vec4(aPosition,1.0);
    vColor=aColor;
    vUv=aUv;
    vWorldPosition=world.xyz;
    vWorldNormal=mat3(transpose(inverse(uModel)))*aNormal;
    gl_Position=uMvp*vec4(aPosition,1.0);
}
)GLSL";
const char* fragmentShaderSource=R"GLSL(#version 300 es
precision highp float;
in vec3 vColor;
in vec2 vUv;
in vec3 vWorldPosition;
in vec3 vWorldNormal;
uniform sampler2D uBaseColorTexture;
uniform int uUseBaseColorTexture;
uniform int uGraphicsQuality;
uniform int uPresentPass;
uniform float uMetallic;
uniform float uRoughness;
uniform vec3 uSpecularColor;
uniform int uUseSpecularColor;
uniform float uAmbientStrength;
uniform float uNightFactor;
uniform float uFogDensity;
uniform vec3 uSunDirection;
uniform vec3 uCameraPosition;
uniform vec3 uFogColor;
out vec4 outColor;
void main(){
    vec4 base=vec4(vColor,1.0);
    if(uUseBaseColorTexture==1) base*=texture(uBaseColorTexture,vUv);
    if(uPresentPass==0){
        vec3 normal=vWorldNormal;
        if(dot(normal,normal)<0.0001)
            normal=cross(dFdx(vWorldPosition),dFdy(vWorldPosition));
        normal=normalize(normal);
        if(!gl_FrontFacing) normal=-normal;

        vec3 lightDirection=normalize(uSunDirection);
        vec3 viewDirection=normalize(uCameraPosition-vWorldPosition);
        vec3 halfVector=normalize(lightDirection+viewDirection);
        float nDotL=max(dot(normal,lightDirection),0.0);
        float nDotV=max(dot(normal,viewDirection),0.0);
        float metallic=clamp(uMetallic,0.0,1.0);
        float roughness=clamp(uRoughness,0.045,1.0);
        float specularPower=mix(128.0,5.0,roughness*roughness);
        float specularTerm=pow(max(dot(normal,halfVector),0.0),specularPower)
                           *(1.0-roughness*0.55)*nDotL;
        vec3 f0=uUseSpecularColor==1
            ? clamp(uSpecularColor,vec3(0.0),vec3(1.0))
            : mix(vec3(0.04),base.rgb,metallic);
        vec3 specular=f0*specularTerm;
        float diffuseWeight=uUseSpecularColor==1?1.0:(1.0-metallic);
        vec3 diffuse=base.rgb*diffuseWeight*
                     (uAmbientStrength+(1.0-uAmbientStrength)*nDotL);
        float fresnel=pow(1.0-nDotV,5.0);
        float ambientSpecular=uUseSpecularColor==1?0.11:0.035;
        base.rgb=diffuse+specular+f0*fresnel*ambientSpecular;

        float windowMask=step(0.055,base.b-base.r)*step(0.055,base.g-base.r)
                         *step(base.r,0.24);
        base.rgb+=windowMask*uNightFactor*vec3(0.12,0.09,0.045);

        float cameraDistance=length(uCameraPosition-vWorldPosition);
        float fog=1.0-exp(-uFogDensity*uFogDensity*cameraDistance*cameraDistance);
        base.rgb=mix(base.rgb,uFogColor,clamp(fog,0.0,0.92));

        if(uGraphicsQuality>=3){
            float luma=dot(base.rgb,vec3(0.2126,0.7152,0.0722));
            base.rgb=mix(vec3(luma),base.rgb,1.045);
        }
    }
    outColor=base;
}
)GLSL";
void uploadVertices(GLuint buffer, const std::vector<Vertex>& vertices, GLenum usage) {
    glBindBuffer(GL_ARRAY_BUFFER, buffer);
    glBufferData(GL_ARRAY_BUFFER,
                 static_cast<GLsizeiptr>(vertices.size() * sizeof(Vertex)),
                 vertices.empty() ? nullptr : vertices.data(), usage);
}

bool createMesh(GLuint& meshVao, GLuint& meshVbo,
                const std::vector<Vertex>& vertices, GLenum usage) {
    glGenVertexArrays(1, &meshVao);
    glGenBuffers(1, &meshVbo);
    if (meshVao == 0 || meshVbo == 0) {
        LOGE("Unable to allocate mesh objects (vao=%u, vbo=%u)", meshVao, meshVbo);
        return false;
    }

    glBindVertexArray(meshVao);
    uploadVertices(meshVbo, vertices, usage);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                          reinterpret_cast<void*>(0));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                          reinterpret_cast<void*>(3 * sizeof(float)));
    glBindVertexArray(0);

    const GLenum error = glGetError();
    if (error != GL_NO_ERROR) {
        LOGE("Mesh creation failed with OpenGL error 0x%x", error);
        return false;
    }
    return true;
}

bool updateMesh(GLuint meshVao, GLuint meshVbo,
                const std::vector<Vertex>& vertices, GLenum usage) {
    if (meshVao == 0 || meshVbo == 0) return false;
    uploadVertices(meshVbo, vertices, usage);
    const GLenum error = glGetError();
    if (error != GL_NO_ERROR) {
        LOGE("Mesh update failed with OpenGL error 0x%x", error);
        return false;
    }
    return true;
}

void destroySceneFramebuffer() {
    if (sceneFramebuffer) glDeleteFramebuffers(1,&sceneFramebuffer);
    if (sceneColorTexture) glDeleteTextures(1,&sceneColorTexture);
    if (sceneDepthBuffer) glDeleteRenderbuffers(1,&sceneDepthBuffer);
    if (screenQuadVao) glDeleteVertexArrays(1,&screenQuadVao);
    if (screenQuadVbo) glDeleteBuffers(1,&screenQuadVbo);
    sceneFramebuffer=sceneColorTexture=sceneDepthBuffer=0;
    screenQuadVao=screenQuadVbo=0;
    sceneRenderWidth=sceneRenderHeight=0;
}

void recreateSceneFramebuffer() {
    destroySceneFramebuffer();
    if (program==0 || surfaceWidth<1 || surfaceHeight<1) return;
    const float scales[4]={0.56f,0.72f,0.88f,1.0f};
    float scaleFactor=scales[std::clamp(graphicsQuality,0,3)];
    const float requestedPixels=static_cast<float>(surfaceWidth)*
        static_cast<float>(surfaceHeight)*scaleFactor*scaleFactor;
    constexpr float kMaxRenderPixels=4.0e6f;
    if (requestedPixels>kMaxRenderPixels)
        scaleFactor*=std::sqrt(kMaxRenderPixels/requestedPixels);
    const float maxDimension=static_cast<float>(std::max(surfaceWidth,surfaceHeight));
    if (maxDimension*scaleFactor>2560.0f) scaleFactor=2560.0f/maxDimension;
    sceneRenderWidth=std::max(1,static_cast<int>(std::lround(surfaceWidth*scaleFactor)));
    sceneRenderHeight=std::max(1,static_cast<int>(std::lround(surfaceHeight*scaleFactor)));

    glGenFramebuffers(1,&sceneFramebuffer);
    glGenTextures(1,&sceneColorTexture);
    glGenRenderbuffers(1,&sceneDepthBuffer);
    if (!sceneFramebuffer || !sceneColorTexture || !sceneDepthBuffer) {
        LOGE("Could not allocate graphics-quality framebuffer; using native backbuffer");
        destroySceneFramebuffer();
        return;
    }
    glBindTexture(GL_TEXTURE_2D,sceneColorTexture);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,sceneRenderWidth,sceneRenderHeight,
                 0,GL_RGBA,GL_UNSIGNED_BYTE,nullptr);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);

    glBindRenderbuffer(GL_RENDERBUFFER,sceneDepthBuffer);
    glRenderbufferStorage(GL_RENDERBUFFER,GL_DEPTH_COMPONENT24,
                          sceneRenderWidth,sceneRenderHeight);
    glBindFramebuffer(GL_FRAMEBUFFER,sceneFramebuffer);
    glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,
                           sceneColorTexture,0);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,
                              GL_RENDERBUFFER,sceneDepthBuffer);
    const GLenum status=glCheckFramebufferStatus(GL_FRAMEBUFFER);
    glBindFramebuffer(GL_FRAMEBUFFER,0);
    glBindTexture(GL_TEXTURE_2D,0);
    glBindRenderbuffer(GL_RENDERBUFFER,0);
    if (status!=GL_FRAMEBUFFER_COMPLETE) {
        LOGE("Graphics-quality framebuffer incomplete (0x%x); using native backbuffer",status);
        destroySceneFramebuffer();
        return;
    }

    const ScreenVertex quad[6]={
        {-1.0f,-1.0f,0.0f,1.0f,1.0f,1.0f,0.0f,0.0f},
        { 1.0f,-1.0f,0.0f,1.0f,1.0f,1.0f,1.0f,0.0f},
        { 1.0f, 1.0f,0.0f,1.0f,1.0f,1.0f,1.0f,1.0f},
        {-1.0f,-1.0f,0.0f,1.0f,1.0f,1.0f,0.0f,0.0f},
        { 1.0f, 1.0f,0.0f,1.0f,1.0f,1.0f,1.0f,1.0f},
        {-1.0f, 1.0f,0.0f,1.0f,1.0f,1.0f,0.0f,1.0f}
    };
    glGenVertexArrays(1,&screenQuadVao);
    glGenBuffers(1,&screenQuadVbo);
    if (!screenQuadVao || !screenQuadVbo) {
        LOGE("Could not allocate framebuffer presentation mesh; using direct rendering");
        destroySceneFramebuffer();
        return;
    }
    glBindVertexArray(screenQuadVao);
    glBindBuffer(GL_ARRAY_BUFFER,screenQuadVbo);
    glBufferData(GL_ARRAY_BUFFER,sizeof(quad),quad,GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(ScreenVertex),
                          reinterpret_cast<void*>(0));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,sizeof(ScreenVertex),
                          reinterpret_cast<void*>(3*sizeof(float)));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2,2,GL_FLOAT,GL_FALSE,sizeof(ScreenVertex),
                          reinterpret_cast<void*>(6*sizeof(float)));
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER,0);
    LOGI("Graphics quality %d: internal render %dx%d",graphicsQuality,
         sceneRenderWidth,sceneRenderHeight);
}

bool syncWorldChunks(float worldZ) {
    const float progress=nexus::TrackProgressFromZ(worldZ);
    const int center=static_cast<int>(std::floor(progress/nexus::kWorldChunkLengthMeters));
    const int aheadByQuality[4]={6,10,16,22};
    const int maxAhead=aheadByQuality[std::clamp(graphicsQuality,0,3)];
    // Build only chunks that drawScene can display; the old loop generated all
    // 24 chunks even on LOW, where only 8 chunks were rendered.
    for (int offset=-1;offset<=maxAhead;++offset) {
        const int segment=center+offset;
        const int slot=((segment%kWorldChunkSlots)+kWorldChunkSlots)%kWorldChunkSlots;
        WorldChunk& chunk=worldChunks[static_cast<std::size_t>(slot)];
        if (chunk.segmentIndex==segment) continue;

        std::vector<Vertex> vertices;
        buildWorldChunk(segment,vertices);
        bool ok=false;
        if (chunk.vao==0 || chunk.vbo==0) {
            ok=createMesh(chunk.vao,chunk.vbo,vertices,GL_STATIC_DRAW);
        } else {
            ok=updateMesh(chunk.vao,chunk.vbo,vertices,GL_STATIC_DRAW);
        }
        if (!ok) {
            LOGE("Unable to stream world chunk %d",segment);
            return false;
        }
        chunk.vertexCount=static_cast<GLsizei>(vertices.size());
        chunk.segmentIndex=segment;
    }
    // Release chunks that moved outside the selected render-distance window.
    for (WorldChunk& chunk:worldChunks) {
        if (chunk.segmentIndex==std::numeric_limits<int>::min()) continue;
        const int relative=chunk.segmentIndex-center;
        if (relative>=-1 && relative<=maxAhead) continue;
        if (chunk.vao) glDeleteVertexArrays(1,&chunk.vao);
        if (chunk.vbo) glDeleteBuffers(1,&chunk.vbo);
        chunk.vao=0;
        chunk.vbo=0;
        chunk.vertexCount=0;
        chunk.segmentIndex=std::numeric_limits<int>::min();
    }
    return true;
}

void invalidateWorldChunks() {
    for (WorldChunk& chunk : worldChunks) {
        chunk.segmentIndex=std::numeric_limits<int>::min();
    }
}

void destroyGpuResources() {
    destroySceneFramebuffer();
    for (WorldChunk& chunk : worldChunks) {
        if (chunk.vao) glDeleteVertexArrays(1,&chunk.vao);
        if (chunk.vbo) glDeleteBuffers(1,&chunk.vbo);
        chunk.vao=0;
        chunk.vbo=0;
        chunk.vertexCount=0;
        chunk.segmentIndex=std::numeric_limits<int>::min();
    }
    if (carVao) glDeleteVertexArrays(1, &carVao);
    if (wheelVao) glDeleteVertexArrays(1, &wheelVao);
    if (smokeVao) glDeleteVertexArrays(1, &smokeVao);
    if (garagePlatformVao) glDeleteVertexArrays(1, &garagePlatformVao);
    if (playerVao) glDeleteVertexArrays(1, &playerVao);
    if (trainingTargetVao) glDeleteVertexArrays(1,&trainingTargetVao);
    if (weaponVao) glDeleteVertexArrays(1,&weaponVao);
    if (carVbo) glDeleteBuffers(1, &carVbo);
    if (playerVbo) glDeleteBuffers(1, &playerVbo);
    if (trainingTargetVbo) glDeleteBuffers(1,&trainingTargetVbo);
    if (weaponVbo) glDeleteBuffers(1,&weaponVbo);
    if (wheelVbo) glDeleteBuffers(1, &wheelVbo);
    if (smokeVbo) glDeleteBuffers(1, &smokeVbo);
    if (garagePlatformVbo) glDeleteBuffers(1, &garagePlatformVbo);
    destroyImportedCarGpu();
    destroySlotGpu(soldierSlot);
    destroySlotGpu(weaponSlot);
    if (rampVao) glDeleteVertexArrays(1,&rampVao);
    if (rampVbo) glDeleteBuffers(1,&rampVbo);
    rampVao=rampVbo=0; rampDrawCount=0; rampMeshDirty=true;
    for (auto& trafficMesh:trafficVehicleMeshes) {
        if (trafficMesh.vao) glDeleteVertexArrays(1,&trafficMesh.vao);
        if (trafficMesh.vbo) glDeleteBuffers(1,&trafficMesh.vbo);
        trafficMesh=TrafficVehicleGpuMesh{};
    }
    if (program) glDeleteProgram(program);
    carVao = wheelVao = smokeVao = 0;
    carVbo = wheelVbo = smokeVbo = 0;
    garagePlatformVao = garagePlatformVbo = 0;
    playerVao = playerVbo = 0;
    trainingTargetVao=trainingTargetVbo=0;
    weaponVao=weaponVbo=0;
    program = 0;
    mvpLocation = -1;
    useTextureLocation = -1;
    baseColorSamplerLocation = -1;
    graphicsQualityLocation = -1;
    presentPassLocation = -1;
    modelLocation = metallicLocation = roughnessLocation = cameraPositionLocation = -1;
    specularColorLocation = useSpecularColorLocation = -1;
    sunDirectionLocation = ambientStrengthLocation = nightFactorLocation = -1;
    fogColorLocation = fogDensityLocation = -1;
}

bool readAndroidAsset(const char* path, std::vector<std::uint8_t>* bytes) {
    if (!androidAssetManager || !path || !bytes) return false;
    AAsset* asset=AAssetManager_open(androidAssetManager,path,AASSET_MODE_BUFFER);
    if (!asset) return false;
    const off64_t length=AAsset_getLength64(asset);
    if (length<=0 || length>128LL*1024LL*1024LL) {
        AAsset_close(asset);
        LOGE("Asset has invalid or excessive size: %s",path);
        return false;
    }
    bytes->assign(static_cast<std::size_t>(length),0);
    std::size_t offset=0;
    while (offset<bytes->size()) {
        const int read=AAsset_read(asset,bytes->data()+offset,bytes->size()-offset);
        if (read<=0) {
            AAsset_close(asset);
            bytes->clear();
            LOGE("Asset read failed: %s",path);
            return false;
        }
        offset+=static_cast<std::size_t>(read);
    }
    AAsset_close(asset);
    return true;
}

void loadCityAssetsCpu() {
    int readyCount=0;
    for (int assetId=0;assetId<kCityAssetCount;++assetId) {
        std::vector<std::uint8_t> bytes;
        if (!readAndroidAsset(kCityAssetPaths[assetId],&bytes)) {
            LOGI("Optional CC0 city GLB missing: %s; procedural fallback retained",
                 kCityAssetPaths[assetId]);
            continue;
        }
        std::string error;
        nexus::assets::GltfAsset parsed;
        if (!nexus::assets::LoadGlbFromMemory(bytes.data(),bytes.size(),&parsed,&error)) {
            LOGE("CC0 city GLB rejected (%s): %s",kCityAssetPaths[assetId],error.c_str());
            continue;
        }
        std::vector<nexus::assets::DecodedImage> decodedImages(parsed.images.size());
        for (std::size_t imageIndex=0;imageIndex<parsed.images.size();++imageIndex) {
            const auto& sourceImage=parsed.images[imageIndex];
            if (sourceImage.bytes.empty()) continue;
            nexus::assets::DecodedImage fullImage;
            std::string decodeError;
            if (!nexus::assets::DecodeImageRgba(sourceImage.bytes.data(),
                    sourceImage.bytes.size(),&fullImage,&decodeError,512)) {
                LOGW("City GLB texture %zu decode failed (%s): %s",
                     imageIndex,kCityAssetPaths[assetId],decodeError.c_str());
                continue;
            }
            // City GLBs are vertex-color batched, so 512 px is enough for CPU UV sampling.
            // Keeping 4K maps here wasted tens of megabytes without adding screen detail.
            decodedImages[imageIndex]=std::move(fullImage);
        }
        for (auto& image:parsed.images) { image.bytes.clear(); image.bytes.shrink_to_fit(); }
        cityAssetDecodedImages[assetId]=std::move(decodedImages);
        cityAssetSources[assetId]=std::move(parsed);
        cityAssetReady[assetId]=true;
        ++readyCount;
    }
    LOGI("CC0 city assets ready: %d/%d",readyCount,kCityAssetCount);
}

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
                if (imageIndex>=0 && static_cast<std::size_t>(imageIndex)<decodedImages.size()) {
                    const auto& candidate=decodedImages[static_cast<std::size_t>(imageIndex)];
                    if (candidate.width>0 && candidate.height>0) textureImage=&candidate;
                }
            }
        }
        auto sampleColor=[&](const nexus::assets::GltfVertex& vertex,float color[3]) {
            color[0]=baseColor[0]; color[1]=baseColor[1]; color[2]=baseColor[2];
            if (!textureImage) return;
            const float u=vertex.uv0[0]-std::floor(vertex.uv0[0]);
            const float v=vertex.uv0[1]-std::floor(vertex.uv0[1]);
            const int px=std::clamp(static_cast<int>(u*textureImage->width),0,textureImage->width-1);
            const int py=std::clamp(static_cast<int>((1.0f-v)*textureImage->height),0,textureImage->height-1);
            const std::size_t offset=(static_cast<std::size_t>(py)*textureImage->width+px)*4u;
            color[0]*=static_cast<float>(textureImage->rgba[offset])/255.0f;
            color[1]*=static_cast<float>(textureImage->rgba[offset+1])/255.0f;
            color[2]*=static_cast<float>(textureImage->rgba[offset+2])/255.0f;
        };
        for (std::size_t index=0;index+2<primitive.indices.size();index+=3) {
            const auto ia=primitive.indices[index], ib=primitive.indices[index+1], ic=primitive.indices[index+2];
            if (ia>=primitive.vertices.size() || ib>=primitive.vertices.size() || ic>=primitive.vertices.size()) continue;
            auto transform=[&](const nexus::assets::GltfVertex& vertex) {
                const float lx=(vertex.position[0]-centerX)*fit;
                const float ly=(vertex.position[1]-minY)*fit;
                const float lz=(vertex.position[2]-centerZ)*fit;
                return Vec3{origin.x+cs*lx-sn*lz,origin.y+ly,origin.z+sn*lx+cs*lz};
            };
            float ca[3],cb[3],cc[3];
            sampleColor(primitive.vertices[ia],ca);
            sampleColor(primitive.vertices[ib],cb);
            sampleColor(primitive.vertices[ic],cc);
            triangleVertexColors(out,transform(primitive.vertices[ia]),
                transform(primitive.vertices[ib]),transform(primitive.vertices[ic]),ca,cb,cc);
        }
    }
    return true;
}

bool uploadTrafficVehicleMesh(TrafficVehicleGpuMesh& mesh,const std::vector<Vertex>& vertices) {
    if (vertices.empty() || vertices.size()>static_cast<std::size_t>(std::numeric_limits<GLsizei>::max())) return false;
    glGenVertexArrays(1,&mesh.vao);
    glGenBuffers(1,&mesh.vbo);
    if (!mesh.vao || !mesh.vbo) {
        if (mesh.vao) glDeleteVertexArrays(1,&mesh.vao);
        if (mesh.vbo) glDeleteBuffers(1,&mesh.vbo);
        mesh=TrafficVehicleGpuMesh{};
        return false;
    }
    glBindVertexArray(mesh.vao);
    glBindBuffer(GL_ARRAY_BUFFER,mesh.vbo);
    glBufferData(GL_ARRAY_BUFFER,static_cast<GLsizeiptr>(vertices.size()*sizeof(Vertex)),vertices.data(),GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(0));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(3*sizeof(float)));
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER,0);
    if (glGetError()!=GL_NO_ERROR) {
        glDeleteVertexArrays(1,&mesh.vao);
        glDeleteBuffers(1,&mesh.vbo);
        mesh=TrafficVehicleGpuMesh{};
        return false;
    }
    mesh.vertexCount=static_cast<GLsizei>(vertices.size());
    return true;
}
void buildTrafficVehicleMeshes() {
    const Vec3 anchor=trackPoint(0,0.0f,0.0f,0.0f);
    for (int model=0;model<kTrafficCarCount;++model) {
        std::vector<Vertex> vertices;
        float width=2.0f,depth=4.8f,height=2.0f;
        if (model==3) { width=2.1f; depth=5.2f; height=2.75f; }
        if (model==4) { width=2.65f; depth=7.0f; height=3.2f; }
        if (model==5) { width=2.8f; depth=7.1f; height=3.5f; }
        const int assetId=kTrafficAssetIds[model];
        if (!appendCityAssetInstance(vertices,assetId,0.0f,0.0f,0.0f,width,depth,height,false)) {
            LOGW("Traffic GLB unavailable: %s; procedural fallback retained",kCityAssetPaths[assetId]);
            continue;
        }
        for (Vertex& vertex:vertices) { vertex.x-=anchor.x; vertex.z-=anchor.z; }
        if (!uploadTrafficVehicleMesh(trafficVehicleMeshes[model],vertices))
            LOGE("Traffic GLB GPU mesh creation failed: %s",kCityAssetPaths[assetId]);
    }
}

void loadImportedCarCpu(int vehicleId, bool releaseGpuResources = true) {
    if (vehicleId<0 || vehicleId>=kImportedAssetCount) {
        if (importedCarVehicleId!=vehicleId) {
            if (releaseGpuResources) destroyImportedCarGpu();
            importedCarAsset=nexus::assets::GltfAsset{};
            importedCarCpuReady=false;
            importedCarVehicleId=vehicleId;
        }
        importedCarAttemptedVehicleId=vehicleId;
        return;
    }
    if (importedCarCpuReady && importedCarVehicleId==vehicleId) return;
    if (importedCarAttemptedVehicleId==vehicleId) return;

    if (releaseGpuResources) destroyImportedCarGpu();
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
        if (!nexus::assets::DecodeImageRgba(image.bytes.data(),image.bytes.size(),&decoded,&error,2048)) {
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
        float specularColor[3]={0.04f,0.04f,0.04f};
        int useSpecularColor=0;
        GLuint texture=0;
        if (primitive.materialIndex<importedCarAsset.materials.size()) {
            const auto& material=importedCarAsset.materials[primitive.materialIndex];
            color[0]=material.baseColor[0];
            color[1]=material.baseColor[1];
            color[2]=material.baseColor[2];
            color[3]=material.baseColor[3];
            metallic=material.metallic;
            roughness=material.roughness;
            std::copy(material.specularColor,material.specularColor+3,specularColor);
            useSpecularColor=material.useSpecularColor?1:0;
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
        std::copy(specularColor,specularColor+3,mesh.specularColor);
        mesh.useSpecularColor=useSpecularColor;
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
        if (specularColorLocation>=0)
            glUniform3f(specularColorLocation,mesh.specularColor[0],mesh.specularColor[1],mesh.specularColor[2]);
        if (useSpecularColorLocation>=0) glUniform1i(useSpecularColorLocation,mesh.useSpecularColor);
        glBindVertexArray(mesh.vao);
        glDrawElements(GL_TRIANGLES,mesh.indexCount,GL_UNSIGNED_INT,nullptr);
    }
    glUniform1i(useTextureLocation,0);
    if (metallicLocation>=0) glUniform1f(metallicLocation,0.0f);
    if (roughnessLocation>=0) glUniform1f(roughnessLocation,0.82f);
    if (useSpecularColorLocation>=0) glUniform1i(useSpecularColorLocation,0);
    if (specularColorLocation>=0) glUniform3f(specularColorLocation,0.04f,0.04f,0.04f);
    glActiveTexture(GL_TEXTURE0);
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

void destroySlotGpu(ModelSlot& slot) {
    for (ImportedGpuMesh& mesh:slot.meshes) {
        if (mesh.vao) glDeleteVertexArrays(1,&mesh.vao);
        if (mesh.vbo) glDeleteBuffers(1,&mesh.vbo);
        if (mesh.ebo) glDeleteBuffers(1,&mesh.ebo);
    }
    slot.meshes.clear();
    for (GLuint& texture:slot.textures) {
        if (texture) glDeleteTextures(1,&texture);
        texture=0;
    }
    slot.textures.clear();
    slot.uploadFailed=false;
}


bool uploadSlotGpu(ModelSlot& slot) {
    if (!slot.cpuReady) return false;
    if (!slot.meshes.empty()) return true;
    if (slot.asset.primitives.empty()) {
        LOGE("Imported model GLB contains no renderable triangle primitives");
        return false;
    }
    std::vector<bool> requiredImages(slot.asset.images.size(),false);
    for (const auto& material:slot.asset.materials) {
        if (material.baseColorTexture<0 ||
            static_cast<std::size_t>(material.baseColorTexture)>=slot.asset.textures.size()) continue;
        const int imageIndex=slot.asset.textures[
            static_cast<std::size_t>(material.baseColorTexture)].imageIndex;
        if (imageIndex>=0 && static_cast<std::size_t>(imageIndex)<requiredImages.size())
            requiredImages[static_cast<std::size_t>(imageIndex)]=true;
    }
    slot.textures.assign(slot.asset.images.size(),0);
    for (std::size_t i=0;i<slot.asset.images.size();++i) {
        if (!requiredImages[i]) continue;
        const auto& image=slot.asset.images[i];
        if (image.bytes.empty()) continue;
        nexus::assets::DecodedImage decoded;
        std::string error;
        if (!nexus::assets::DecodeImageRgba(image.bytes.data(),image.bytes.size(),&decoded,&error,1024)) {
            LOGE("Skipping unsupported model texture %zu: %s",i,error.c_str());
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
        slot.textures[i]=texture;
    }
    for (const auto& primitive:slot.asset.primitives) {
        if (primitive.vertices.empty() || primitive.indices.empty() ||
            primitive.indices.size()>static_cast<std::size_t>(std::numeric_limits<GLsizei>::max())) {
            destroySlotGpu(slot);
            LOGE("Skipping imported model: invalid primitive buffers");
            return false;
        }
        float color[4]={0.72f,0.74f,0.78f,1.0f};
        float metallic=0.0f, roughness=0.82f;
        GLuint texture=0;
        if (primitive.materialIndex<slot.asset.materials.size()) {
            const auto& material=slot.asset.materials[primitive.materialIndex];
            color[0]=material.baseColor[0];
            color[1]=material.baseColor[1];
            color[2]=material.baseColor[2];
            color[3]=material.baseColor[3];
            metallic=material.metallic;
            roughness=material.roughness;
            if (material.baseColorTexture>=0 &&
                static_cast<std::size_t>(material.baseColorTexture)<slot.asset.textures.size()) {
                const int imageIndex=slot.asset.textures[static_cast<std::size_t>(material.baseColorTexture)].imageIndex;
                if (imageIndex>=0 && static_cast<std::size_t>(imageIndex)<slot.textures.size())
                    texture=slot.textures[static_cast<std::size_t>(imageIndex)];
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
            const auto pivot=std::find_if(slot.asset.nodes.begin(),slot.asset.nodes.end(),
                [&](const nexus::assets::GltfNodeInfo& node) {
                    return node.name==wheelNodeNames[wheel];
                });
            if (pivot!=slot.asset.nodes.end()) {
                mesh.wheelIndex=wheel;
                mesh.wheelPivot[0]=pivot->worldMatrix[12];
                mesh.wheelPivot[1]=pivot->worldMatrix[13];
                mesh.wheelPivot[2]=pivot->worldMatrix[14];
            }
            break;
        }
        {
            const bool legL=primitive.nodeName.find("soldier_leg_L")!=std::string::npos;
            const bool legR=primitive.nodeName.find("soldier_leg_R")!=std::string::npos;
            if (legL || legR) {
                mesh.bodyPart=legL?1:2;
                float sumX=0.0f,sumZ=0.0f,maxY=-1.0e9f;
                for (const auto& v:primitive.vertices) {
                    sumX+=v.position[0]; sumZ+=v.position[2];
                    maxY=std::max(maxY,v.position[1]);
                }
                const float n=static_cast<float>(primitive.vertices.size());
                mesh.wheelPivot[0]=sumX/n; mesh.wheelPivot[1]=maxY; mesh.wheelPivot[2]=sumZ/n;
            }
        }
        glGenVertexArrays(1,&mesh.vao);
        glGenBuffers(1,&mesh.vbo);
        glGenBuffers(1,&mesh.ebo);
        if (!mesh.vao || !mesh.vbo || !mesh.ebo) {
            if (mesh.vao) glDeleteVertexArrays(1,&mesh.vao);
            if (mesh.vbo) glDeleteBuffers(1,&mesh.vbo);
            if (mesh.ebo) glDeleteBuffers(1,&mesh.ebo);
            destroySlotGpu(slot);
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
            destroySlotGpu(slot);
            LOGE("GPU upload failed for imported model primitive");
            return false;
        }
        slot.meshes.push_back(mesh);
    }
    LOGI("Imported model GPU upload complete: %zu mesh primitives",slot.meshes.size());
    return !slot.meshes.empty();
}


void drawSlotMeshes(const ModelSlot& slot,const Mat4& vp,const Mat4& baseModel,float steering,float swing) {
    glUniform1i(useTextureLocation,0);
    for (const ImportedGpuMesh& mesh:slot.meshes) {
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
            meshModel=multiply(baseModel,pivotTransform);        } else if (mesh.bodyPart!=0) {
            const Vec3 pivot{mesh.wheelPivot[0],mesh.wheelPivot[1],mesh.wheelPivot[2]};
            const float angle=mesh.bodyPart==1?swing:-swing;
            const Mat4 legTransform=multiply(translation(pivot.x,pivot.y,pivot.z),
                multiply(rotationX(angle),translation(-pivot.x,-pivot.y,-pivot.z)));
            meshModel=multiply(baseModel,legTransform);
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


bool loadSlotCpu(ModelSlot& slot,const char* path) {
    slot.attempted=true;
    slot.cpuReady=false;
    slot.asset=nexus::assets::GltfAsset{};
    std::vector<std::uint8_t> bytes;
    if (!readAndroidAsset(path,&bytes)) {
        LOGI("Optional GLB asset not packaged: %s; using fallback",path);
        return false;
    }
    std::string error;
    if (!nexus::assets::LoadGlbFromMemory(bytes.data(),bytes.size(),&slot.asset,&error)) {
        LOGE("GLB rejected (%s): %s",path,error.c_str());
        slot.asset=nexus::assets::GltfAsset{};
        return false;
    }
    slot.cpuReady=true;
    LOGI("GLB parsed (%s): %zu primitives",path,slot.asset.primitives.size());
    return true;
}
void ensureSlotGpu(ModelSlot& slot) {
    if (slot.cpuReady && slot.meshes.empty() && !slot.uploadFailed) {
        if (!uploadSlotGpu(slot)) slot.uploadFailed=true;
    }
}
void ensureSoldierModel() {
    if (!soldierSlot.attempted) loadSlotCpu(soldierSlot,"models/player/soldier.glb");
    ensureSlotGpu(soldierSlot);
}
void ensureWeaponModel() {
    const int wanted=std::clamp(selectedWeapon,0,nexus::kWeaponTypeCount-1);
    if (weaponSlotType!=wanted) {
        destroySlotGpu(weaponSlot);
        weaponSlot=ModelSlot{};
        weaponSlotType=wanted;
        loadSlotCpu(weaponSlot,kWeaponModelPaths[wanted]);
    }
    ensureSlotGpu(weaponSlot);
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
    const float farPlaneByQuality[4]={1800.0f,3200.0f,4800.0f,6400.0f};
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
    const int smokeCountByQuality[4]={8,16,24,32};
    const int smokeCount=smokeCountByQuality[std::clamp(graphicsQuality,0,3)];
    smoke.reserve(static_cast<std::size_t>(smokeCount)*6u);

    const Vec3 forward=forwardVector(state.yaw);
    const Vec3 right=rightVector(state.yaw);
    const Vec3 up{0.0f,1.0f,0.0f};
    // Both rear wheels emit drifting smoke. The game uses -Z as the car's forward direction.
    const Vec3 rear=sub(Vec3{state.x,0.0f,state.z},scale(forward,2.10f));
    for (int i=0;i<smokeCount;++i) {
        const float side=(i%2==0)?-1.0f:1.0f;
        const float phase=std::fmod(animClock*0.82f+static_cast<float>(i/2)*0.23f,1.0f);
        const Vec3 center=add(rear,add(scale(right,side*(0.82f+phase*0.18f)),
                                       scale(forward,-phase*0.72f)));
        Vec3 puff=center;
        puff.y=0.24f+phase*1.38f;
        const Vec3 toCamera=normalize(Vec3{smoothedCameraEye.x-puff.x,0.0f,
                                            smoothedCameraEye.z-puff.z});
        const Vec3 billboardRight=normalize(cross(up,toCamera));
        const float size=0.28f+phase*0.62f;
        const Vec3 r=scale(billboardRight,size);
        const Vec3 v=scale(up,size*0.82f);
        const Vec3 a=sub(sub(puff,r),v);
        const Vec3 b=add(sub(puff,v),r);
        const Vec3 c=add(add(puff,r),v);
        const Vec3 d=add(sub(puff,r),v);
        const float shade=0.43f+phase*0.17f;
        quad(smoke,a,b,c,d,shade,shade+0.01f,shade+0.025f);
    }
    glBindVertexArray(smokeVao);
    uploadVertices(smokeVbo,smoke,GL_DYNAMIC_DRAW);
    setMvp(vp);
    glDrawArrays(GL_TRIANGLES,0,static_cast<GLsizei>(smoke.size()));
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

void drawRamps(const Mat4& vp) {
    if (!rampVao || rampDrawCount<=0) return;
    glUniform1i(useTextureLocation,0);
    setMvp(vp);
    glBindVertexArray(rampVao);
    glDrawArrays(GL_TRIANGLES,0,rampDrawCount);
    glBindVertexArray(0);
}

void drawPlayerCharacter(const Mat4& vp) {
    ensureSoldierModel();
    if (soldierSlot.meshes.empty()) {
        drawPlayer(vp,playerState);
        drawWeapon(vp,playerState);
        return;
    }
    const nexus::PlayerState& p=playerState;
    const float sp=std::clamp(p.speed/5.2f,0.0f,1.0f);
    const float phase=p.walkPhase;
    const bool reloading=weaponState.reloading;
    const float recoil=soldierRecoil;
    const float bob=std::fabs(std::sin(phase))*0.05f*sp+std::sin(animClock*1.9f)*0.006f*(1.0f-sp);
    const float lean=-0.12f*sp-0.04f*recoil-(reloading?0.10f:0.0f);
    const float sway=std::sin(phase)*0.045f*sp;
    const float twist=std::sin(phase)*0.10f*sp;
    const Mat4 root=multiply(translation(p.x,bob,p.z),rotationY(p.yaw));
    const Mat4 pivot=multiply(translation(0.0f,0.9f,0.0f),
        multiply(rotationY(twist),multiply(rotationX(lean),
        multiply(rotationZ(sway),translation(0.0f,-0.9f,0.0f)))));
    const Mat4 body=multiply(root,pivot);
    // GLB: origem no centro, 1,90 m de altura, olhando para +Z. O motor usa -Z como frente.
    const Mat4 soldierModel=multiply(body,multiply(rotationY(kPi),translation(0.0f,0.954f,0.0f)));
    drawSlotMeshes(soldierSlot,vp,soldierModel,0.0f,std::sin(phase)*0.75f*sp);

    ensureWeaponModel();
    if (weaponSlot.meshes.empty() || !weaponSlot.asset.hasBounds) {
        drawWeapon(vp,playerState);
        return;
    }
    const int type=std::clamp(selectedWeapon,0,nexus::kWeaponTypeCount-1);
    const auto& bmin=weaponSlot.asset.boundsMin;
    const auto& bmax=weaponSlot.asset.boundsMax;
    const float sx=bmax[0]-bmin[0], sy=bmax[1]-bmin[1], sz=bmax[2]-bmin[2];
    const float longest=std::max(0.001f,std::max(sx,std::max(sy,sz)));
    const float fit=kWeaponHoldLength[type]/longest;
    Mat4 uniformScale=identity();
    uniformScale.v[0]=uniformScale.v[5]=uniformScale.v[10]=fit;
    const Mat4 centered=translation(-(bmin[0]+sx*0.5f),-(bmin[1]+sy*0.5f),-(bmin[2]+sz*0.5f));
    const float recoilPitch=recoil*0.07f+(reloading?-0.45f:0.0f);
    const Mat4 hold=multiply(translation(0.20f,reloading?1.02f:1.12f,-0.28f+recoil*0.08f+(reloading?0.07f:0.0f)),
        multiply(rotationX(recoilPitch),multiply(rotationY(kWeaponBarrelYaw[type]),
        multiply(uniformScale,centered))));
    const Mat4 weaponModel=multiply(body,hold);
    drawSlotMeshes(weaponSlot,vp,weaponModel,0.0f,0.0f);
}

void drawScene(const nexus::VehicleState& state,float steering,
               const nexus::VehicleState& parkedCar) {
    // Imported car materials change these uniforms; reset them before drawing world meshes.
    if (metallicLocation>=0) glUniform1f(metallicLocation,0.0f);
    if (roughnessLocation>=0) glUniform1f(roughnessLocation,0.82f);
    if (useSpecularColorLocation>=0) glUniform1i(useSpecularColorLocation,0);
    if (specularColorLocation>=0) glUniform3f(specularColorLocation,0.04f,0.04f,0.04f);
    const Mat4 vp=viewProjection(state);
    carLiftTarget=garagePreview?nullptr:(playerOnFoot?&parkedCar:&state);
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
    const int aheadByQuality[4]={6,10,16,22};
    const int maxAhead=aheadByQuality[std::clamp(graphicsQuality,0,3)];
    for (const WorldChunk& chunk : worldChunks) {
        if (chunk.vao==0 || chunk.segmentIndex==std::numeric_limits<int>::min()) continue;
        const int relative=chunk.segmentIndex-centerChunk;
        if (relative < -1 || relative > maxAhead) continue;
        glBindVertexArray(chunk.vao);
        glDrawArrays(GL_TRIANGLES,0,chunk.vertexCount);
    }

    drawRamps(vp);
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
    if (metallicLocation>=0) glUniform1f(metallicLocation,0.0f);
    if (roughnessLocation>=0) glUniform1f(roughnessLocation,0.82f);
    if (useSpecularColorLocation>=0) glUniform1i(useSpecularColorLocation,0);
    if (specularColorLocation>=0) glUniform3f(specularColorLocation,0.04f,0.04f,0.04f);
    if (selectedMap==0 && raceSession.phase==nexus::RacePhase::FreeDrive) {
        // Six CC0 GLB car types are reused by scripted city traffic.
        for (const CityTrafficAgent& agent:cityTraffic) {
            const Vec3 position=cityAgentPosition(agent.progress,agent.lane);
            const int modelIndex=std::clamp(agent.vehicleModel,0,kTrafficCarCount-1);
            const auto& trafficMesh=trafficVehicleMeshes[static_cast<std::size_t>(modelIndex)];
            if (trafficMesh.vao && trafficMesh.vertexCount>0) {
                const float yaw=cityAgentYaw(agent.progress,agent.direction)+kPi;
                const Mat4 trafficModel=multiply(translation(position.x,0.0f,position.z),rotationY(yaw));
                setMvpWithModel(multiply(vp,trafficModel),trafficModel);
                glBindVertexArray(trafficMesh.vao);
                glDrawArrays(GL_TRIANGLES,0,trafficMesh.vertexCount);
            } else {
                nexus::VehicleState trafficState;
                trafficState.x=position.x;
                trafficState.z=position.z;
                trafficState.yaw=cityAgentYaw(agent.progress,agent.direction);
                trafficState.speed=agent.speed;
                const Mat4 trafficModel=carModelMatrix(trafficState);
                setMvpWithModel(multiply(vp,trafficModel),trafficModel);
                glBindVertexArray(carVao);
                glDrawArrays(GL_TRIANGLES,0,static_cast<GLsizei>(carVertices.size()));
                glBindVertexArray(wheelVao);
                for (int wheel=0;wheel<4;++wheel) {
                    const Mat4 wheelModel=wheelModelMatrix(trafficState,wheel,0.0f);
                    setMvpWithModel(multiply(vp,wheelModel),wheelModel);
                    glDrawArrays(GL_TRIANGLES,0,static_cast<GLsizei>(wheelVertices.size()));
                }
            }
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
    if(playerOnFoot) drawPlayerCharacter(vp);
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
    // A complete day should not turn into night during one short play session.
    constexpr float dayCycleSeconds=1800.0f;
    worldDayNightTimeSeconds=std::fmod(worldDayNightTimeSeconds+std::max(0.0f,dt),dayCycleSeconds);
    const float phase=worldDayNightTimeSeconds*(2.0f*kPi/dayCycleSeconds)+0.5f*kPi;
    const float sunHeight=std::max(0.035f,std::sin(phase));
    const float daylight=std::clamp((sunHeight-0.035f)/0.66f,0.0f,1.0f);
    worldNightFactor=1.0f-daylight;
    worldAmbientStrength=0.16f+0.16f*daylight;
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
    nexus::ResetAirborne(airState); jumpTimer=0.0f; carLiftY=0.0f; carLiftPitch=0.0f;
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
extern "C" JNIEXPORT jboolean JNICALL
Java_com_nexus_racing_NativeRenderer_nativePrepareAssets(JNIEnv* env,jclass,jobject manager,jint vehicleId) {
    if (cpuAssetsPrepared) return JNI_TRUE;
    AAssetManager* assetManager = manager ? AAssetManager_fromJava(env,manager) : nullptr;
    if (!assetManager) {
        LOGE("Background GLB preparation could not acquire Android AssetManager");
        return JNI_FALSE;
    }
    androidAssetManager = assetManager;
    LOGI("Background GLB preparation started (vehicle %d)",static_cast<int>(vehicleId));
    // This stage performs file I/O, GLB parsing and texture decoding only. It deliberately
    // skips GPU destruction/upload so it is safe to run before an EGL context exists.
    loadImportedCarCpu(static_cast<int>(vehicleId),false);
    loadCityAssetsCpu();
    cpuAssetsPrepared = true;
    LOGI("Background GLB preparation finished");
    return JNI_TRUE;
}
extern "C" JNIEXPORT void JNICALL
Java_com_nexus_racing_NativeRenderer_nativeInit(JNIEnv*,jclass) {
    // onSurfaceCreated can run again after EGL context loss; rebuild all GL objects.
    LOGI("NEXUS 3D native initialization started");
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
    specularColorLocation=glGetUniformLocation(program,"uSpecularColor");
    useSpecularColorLocation=glGetUniformLocation(program,"uUseSpecularColor");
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
    if (specularColorLocation>=0) glUniform3f(specularColorLocation,0.04f,0.04f,0.04f);
    if (useSpecularColorLocation>=0) glUniform1i(useSpecularColorLocation,0);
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
    if (!cpuAssetsPrepared) {
        loadImportedCarCpu(selectedVehicle);
        loadCityAssetsCpu();
        cpuAssetsPrepared = true;
    }
    // These operations create OpenGL buffers and therefore stay on the GL render thread.
    buildTrafficVehicleMeshes();
    resetCityAgents();
    resetTrainingTargets();
    resetWeaponBank();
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
        !createMesh(rampVao,rampVbo,{},GL_DYNAMIC_DRAW) ||
        !createMesh(garagePlatformVao,garagePlatformVbo,garageFloorVertices,GL_STATIC_DRAW) ||
        !syncWorldChunks(0.0f)) {
        LOGE("Unable to initialize scene mesh buffers");
        destroyGpuResources();
        return;
    }
    if (importedCarCpuReady && importedCarVehicleId==selectedVehicle)
        uploadImportedCarGpu();
    {
        std::lock_guard<std::mutex> lock(stateMutex);
        applyUpgradeScale();
        layoutRamps();
    }
    applyMapSky();
    previousFrame=std::chrono::steady_clock::now();
    LOGI("NEXUS Racing 3D scene initialized");
}
extern "C" JNIEXPORT jboolean JNICALL
Java_com_nexus_racing_NativeRenderer_nativeIsInitialized(JNIEnv*,jclass) {
    return (program != 0 && mvpLocation >= 0) ? JNI_TRUE : JNI_FALSE;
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
    animClock+=dt;
    soldierRecoil=std::max(0.0f,soldierRecoil-dt*6.0f);
    nexus::VehicleState stateSnapshot;
    nexus::VehicleState parkedCarSnapshot;
    float steeringSnapshot=0.0f;
    {
        std::lock_guard<std::mutex> lock(stateMutex);
        if (rampMeshDirty && rampVao) {
            updateMesh(rampVao,rampVbo,rampVertices,GL_STATIC_DRAW);
            rampDrawCount=static_cast<int>(rampVertices.size());
            rampMeshDirty=false;
        }
        if (!paused) {
            if (raceSession.phase==nexus::RacePhase::Countdown) {
                nexus::UpdateRaceSession(raceSession,dt,false);
            } else if (raceSession.phase==nexus::RacePhase::Running ||
                       raceSession.phase==nexus::RacePhase::FreeDrive) {
                if (playerOnFoot && raceSession.phase==nexus::RacePhase::FreeDrive) {
                    nexus::TickWeaponEx(weaponState,weaponProfile,dt);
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
                    trackBounds.minZ=-10000000.0f; trackBounds.maxZ=0.0f;
                    trackBounds.restitution=0.08f;
                    trackBounds.tangentialDamping=0.62f;
                    trackBounds.cityBuildingCollision=true;
                } else {
                    trackBounds.followTrackCenterline=true;
                    trackBounds.roadHalfWidthMeters=
                        nexus::GetTrackDefinition(selectedMap).roadHalfWidthMeters;
                }
                if (airState.airborne) {
                    nexus::DriveInput airInput=driveInput;
                    airInput.throttle=0.0f; airInput.brake=0.0f; airInput.handbrake=0.0f;
                    airInput.steering*=0.15f;
                    nexus::StepVehicle(vehicleState,airInput,selectedVehicle,dt,trackBounds);
                } else {
                    nexus::StepVehicle(vehicleState,driveInput,selectedVehicle,dt,trackBounds);
                }
                {
                    const float groundY=nexus::RampFieldHeight(rampField,vehicleState.x,vehicleState.z);
                    nexus::StepAirborne(airState,groundY,vehicleState.speed,dt);
                    if (airState.airborne) jumpTimer+=dt;
                    if (airState.justLanded) {
                        if (jumpTimer>0.7f) awardCredits(50);
                        vehicleState.speed*=1.0f-std::min(0.25f,airState.landingImpact*0.02f);
                        jumpTimer=0.0f;
                    }
                    carLiftY=airState.y;
                    carLiftPitch=airState.pitch;
                }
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
                if (lapCompleted) { LOGI("Track lap completed: %d",completedLaps); awardCredits(250); }
                if (raceSession.phase==nexus::RacePhase::Finished) {
                    awardCredits(500);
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
        nexus::BeginWeaponReloadEx(weaponState,weaponProfile);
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
        layoutRamps();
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
    layoutRamps();
    paused=false;
}
extern "C" JNIEXPORT void JNICALL
Java_com_nexus_racing_NativeRenderer_nativeStartFreeDrive(JNIEnv*,jclass) {
    std::lock_guard<std::mutex> lock(stateMutex);
    resetVehicleAtTrackStart();
    playerOnFoot=false; playerInput=nexus::PlayerInput{};
    resetWeaponBank();
    resetTrainingTargets();
    completedLaps=0;
    nexus::StartFreeDrive(raceSession);
    layoutRamps();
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
    float values[26]{};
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
        values[20]=static_cast<float>(selectedWeapon);
        values[21]=static_cast<float>(upgradeState.credits);
        values[22]=static_cast<float>(upgradeVersion);
        values[23]=airState.airborne?1.0f:0.0f;
        values[24]=weaponState.reloading?1.0f:0.0f;
        values[25]=static_cast<float>(weaponProfile.magazineCapacity);
    }
    jfloatArray result=env->NewFloatArray(26);
    if (result) env->SetFloatArrayRegion(result,0,26,values);
    return result;
}

extern "C" JNIEXPORT void JNICALL
Java_com_nexus_racing_NativeRenderer_nativeSelectWeapon(JNIEnv*,jclass,jint weaponId) {
    std::lock_guard<std::mutex> lock(stateMutex);
    const int safe=std::clamp(static_cast<int>(weaponId),0,nexus::kWeaponTypeCount-1);
    if (safe==selectedWeapon) return;
    weaponBank[static_cast<std::size_t>(selectedWeapon)]=weaponState;
    selectedWeapon=safe;
    refreshWeaponProfile();
    weaponState=weaponBank[static_cast<std::size_t>(selectedWeapon)];
    LOGI("Selected weapon: %s",nexus::WeaponName(safe));
}
extern "C" JNIEXPORT jboolean JNICALL
Java_com_nexus_racing_NativeRenderer_nativeBuyUpgrade(JNIEnv*,jclass,jint kind) {
    std::lock_guard<std::mutex> lock(stateMutex);
    if (!nexus::BuyUpgrade(upgradeState,static_cast<int>(kind))) return JNI_FALSE;
    ++upgradeVersion;
    applyUpgradeScale();
    refreshWeaponProfile();
    return JNI_TRUE;
}
extern "C" JNIEXPORT void JNICALL
Java_com_nexus_racing_NativeRenderer_nativeLoadUpgrades(JNIEnv* env,jclass,jstring text) {
    if (!text) return;
    const char* chars=env->GetStringUTFChars(text,nullptr);
    if (!chars) return;
    std::lock_guard<std::mutex> lock(stateMutex);
    nexus::UpgradeState loaded;
    if (nexus::DeserializeUpgrades(chars,&loaded)) {
        upgradeState=loaded;
        applyUpgradeScale();
        refreshWeaponProfile();
    }
    env->ReleaseStringUTFChars(text,chars);
}
extern "C" JNIEXPORT jstring JNICALL
Java_com_nexus_racing_NativeRenderer_nativeGetUpgradeSave(JNIEnv* env,jclass) {
    char buffer[128];
    {
        std::lock_guard<std::mutex> lock(stateMutex);
        if (nexus::SerializeUpgrades(upgradeState,buffer,static_cast<int>(sizeof(buffer)))<0) buffer[0]='\0';
    }
    return env->NewStringUTF(buffer);
}
// [creditos, arma selecionada, (nivel, custo) x 6 upgrades visiveis]
extern "C" JNIEXPORT jintArray JNICALL
Java_com_nexus_racing_NativeRenderer_nativeGetUpgradeInfo(JNIEnv* env,jclass) {
    jint values[14]{};
    {
        std::lock_guard<std::mutex> lock(stateMutex);
        values[0]=upgradeState.credits;
        values[1]=selectedWeapon;
        for (int kind=0;kind<6;++kind) {
            const int level=nexus::UpgradeLevel(upgradeState,kind);
            values[2+kind*2]=level;
            values[3+kind*2]=nexus::UpgradeCost(kind,level);
        }
    }
    jintArray result=env->NewIntArray(14);
    if (result) env->SetIntArrayRegion(result,0,14,values);
    return result;
}
