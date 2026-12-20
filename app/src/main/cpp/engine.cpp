#include <jni.h>
#include <GLES3/gl3.h>
#include <android/log.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <mutex>
#include <vector>

#include "vehicle_physics.h"

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, "NEXUS", __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "NEXUS", __VA_ARGS__)

namespace {
constexpr float kPi = 3.14159265358979323846f;
struct Vec3 { float x, y, z; };
struct Mat4 { float v[16]; };
struct Vertex { float x, y, z, r, g, b; };

GLuint program = 0;
GLuint worldVao = 0, worldVbo = 0;
GLuint carVao = 0, carVbo = 0;
GLuint smokeVao = 0, smokeVbo = 0;
GLint mvpLocation = -1;
int surfaceWidth = 1;
int surfaceHeight = 1;
int selectedMap = 0;
int selectedVehicle = 0;
bool cockpitCamera = false;
bool paused = true;
std::mutex stateMutex;
nexus::VehicleState vehicleState;
nexus::DriveInput driveInput;
std::vector<Vertex> worldVertices;
std::vector<Vertex> carVertices;
std::chrono::steady_clock::time_point previousFrame;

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
    const float cp=std::cos(state.bodyPitch), sp=std::sin(state.bodyPitch);
    pitch.v[5]=cp; pitch.v[6]=sp;
    pitch.v[9]=-sp; pitch.v[10]=cp;

    Mat4 vehicleScale=identity();
    vehicleScale.v[0]=width;
    vehicleScale.v[5]=height;
    vehicleScale.v[10]=length;

    Mat4 m=multiply(multiply(multiply(yaw,roll),pitch),vehicleScale);
    m.v[12]=state.x;
    m.v[13]=0.0f;
    m.v[14]=state.z;
    return m;
}

void triangle(std::vector<Vertex>& out, Vec3 a, Vec3 b, Vec3 c,
              float r, float g, float blue) {
    out.push_back({a.x,a.y,a.z,r,g,blue});
    out.push_back({b.x,b.y,b.z,r,g,blue});
    out.push_back({c.x,c.y,c.z,r,g,blue});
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

void buildCity(std::vector<Vertex>& out) {
    for (int i=0;i<44;++i) {
        const float z=-38.0f-static_cast<float>(i)*31.0f;
        const float h=12.0f+static_cast<float>((i*7)%6)*5.0f;
        const float w=8.0f+static_cast<float>(i%4)*2.5f;
        const float offset=24.0f+static_cast<float>(i%5)*5.0f;
        const float shade=0.18f+static_cast<float>(i%4)*0.035f;
        box(out,{-offset,h*0.5f,z},{w,h,15.0f},shade,shade+0.025f,shade+0.055f);
        box(out,{offset,h*0.5f,z-10.0f},{w,h+3.0f,15.0f},shade+0.035f,shade+0.02f,shade);
        for (int floor=1;floor<4;++floor) {
            const float windowY=1.2f+static_cast<float>(floor)*3.0f;
            box(out,{-offset+w*0.5f+0.015f,windowY,z},{0.03f,1.05f,1.6f},0.22f,0.43f,0.58f);
            box(out,{offset-w*0.5f-0.015f,windowY,z-10.0f},{0.03f,1.05f,1.6f},0.25f,0.48f,0.62f);
        }
    }
}
void buildCoast(std::vector<Vertex>& out) {
    quad(out,{-260.0f,-0.14f,-1450.0f},{-13.0f,-0.14f,-1450.0f},
         {-13.0f,-0.14f,160.0f},{-260.0f,-0.14f,160.0f},0.04f,0.30f,0.48f);
    quad(out,{-13.0f,-0.13f,-1450.0f},{-9.0f,-0.13f,-1450.0f},
         {-9.0f,-0.13f,160.0f},{-13.0f,-0.13f,160.0f},0.78f,0.67f,0.43f);
    for (int i=0;i<28;++i) {
        const float z=-30.0f-static_cast<float>(i)*49.0f;
        palmTree(out,-18.0f-static_cast<float>(i%3)*4.0f,z,1.4f);
        box(out,{25.0f,5.0f,z},{7.0f,10.0f,12.0f},0.36f,0.38f,0.39f);
    }
    // Low headland silhouettes across the sea.
    for (int i=0;i<8;++i) {
        pyramid(out,{-145.0f,0.0f,-120.0f-static_cast<float>(i)*170.0f},
                95.0f,38.0f,150.0f,0.16f,0.27f,0.22f);
    }
}
void buildMountains(std::vector<Vertex>& out) {
    for (int i=0;i<16;++i) {
        const float z=-45.0f-static_cast<float>(i)*88.0f;
        pyramid(out,{-46.0f,0.0f,z},80.0f,46.0f+static_cast<float>(i%4)*13.0f,
                105.0f,0.19f,0.30f,0.22f);
        pyramid(out,{47.0f,0.0f,z-35.0f},92.0f,58.0f+static_cast<float>(i%3)*16.0f,
                115.0f,0.23f,0.34f,0.25f);
    }
    for (int i=0;i<30;++i) {
        const float z=-30.0f-static_cast<float>(i)*44.0f;
        box(out,{-17.0f,1.2f,z},{3.0f,2.4f,3.0f},0.22f,0.29f,0.19f);
        box(out,{17.0f,1.1f,z-14.0f},{2.5f,2.2f,2.8f},0.24f,0.31f,0.20f);
    }
}
void buildWorld() {
    worldVertices.clear();
    const float groundR=selectedMap==1?0.72f:(selectedMap==2?0.18f:0.10f);
    const float groundG=selectedMap==1?0.62f:(selectedMap==2?0.31f:0.15f);
    const float groundB=selectedMap==1?0.40f:(selectedMap==2?0.17f:0.19f);
    quad(worldVertices,{-300.0f,-0.20f,-1450.0f},{300.0f,-0.20f,-1450.0f},
         {300.0f,-0.20f,180.0f},{-300.0f,-0.20f,180.0f},groundR,groundG,groundB);
    quad(worldVertices,{-13.0f,-0.02f,-1450.0f},{13.0f,-0.02f,-1450.0f},
         {13.0f,-0.02f,180.0f},{-13.0f,-0.02f,180.0f},0.14f,0.15f,0.17f);
    quad(worldVertices,{-15.0f,-0.01f,-1450.0f},{-13.0f,-0.01f,-1450.0f},
         {-13.0f,-0.01f,180.0f},{-15.0f,-0.01f,180.0f},0.57f,0.57f,0.53f);
    quad(worldVertices,{13.0f,-0.01f,-1450.0f},{15.0f,-0.01f,-1450.0f},
         {15.0f,-0.01f,180.0f},{13.0f,-0.01f,180.0f},0.57f,0.57f,0.53f);
    for (int z=-1430;z<180;z+=24) {
        quad(worldVertices,{-0.14f,0.006f,static_cast<float>(z)},
             {0.14f,0.006f,static_cast<float>(z)},
             {0.14f,0.006f,static_cast<float>(z+10)},
             {-0.14f,0.006f,static_cast<float>(z+10)},0.94f,0.86f,0.62f);
    }
    if (selectedMap==0) buildCity(worldVertices);
    else if (selectedMap==1) buildCoast(worldVertices);
    else buildMountains(worldVertices);

    for (int z=-1400;z<160;z+=32) {
        box(worldVertices,{-14.9f,0.40f,static_cast<float>(z)},{0.25f,0.8f,23.0f},0.62f,0.64f,0.62f);
        box(worldVertices,{14.9f,0.40f,static_cast<float>(z)},{0.25f,0.8f,23.0f},0.62f,0.64f,0.62f);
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
    const float wheelRadius=selectedVehicle==1?0.39f:0.43f;
    box(carVertices,{0.0f,0.60f,0.0f},{2.12f,0.48f,4.5f},bodyR,bodyG,bodyB);
    box(carVertices,{0.0f,0.88f,-1.25f},{2.02f,0.32f,1.75f},bodyR*1.08f,bodyG*1.08f,bodyB*1.08f);
    box(carVertices,{0.0f,1.13f,0.38f},{1.76f,0.76f,2.08f},bodyR*0.92f,bodyG*0.92f,bodyB*0.92f);
    box(carVertices,{0.0f,1.49f,-0.28f},{1.58f,0.30f,0.08f},0.14f,0.30f,0.37f);
    box(carVertices,{0.0f,1.49f,1.04f},{1.54f,0.28f,0.08f},0.13f,0.27f,0.34f);
    box(carVertices,{-0.80f,1.12f,0.36f},{0.04f,0.52f,1.78f},bodyR*0.75f,bodyG*0.75f,bodyB*0.75f);
    box(carVertices,{0.80f,1.12f,0.36f},{0.04f,0.52f,1.78f},bodyR*0.75f,bodyG*0.75f,bodyB*0.75f);
    box(carVertices,{0.0f,0.44f,-2.27f},{2.10f,0.17f,0.17f},0.12f,0.12f,0.13f);
    box(carVertices,{0.0f,0.44f,2.27f},{2.10f,0.17f,0.17f},0.10f,0.10f,0.11f);
    box(carVertices,{-0.72f,0.88f,-2.12f},{0.34f,0.13f,0.05f},1.0f,0.83f,0.48f);
    box(carVertices,{0.72f,0.88f,-2.12f},{0.34f,0.13f,0.05f},1.0f,0.83f,0.48f);
    box(carVertices,{-0.72f,0.85f,2.16f},{0.35f,0.14f,0.05f},0.95f,0.025f,0.025f);
    box(carVertices,{0.72f,0.85f,2.16f},{0.35f,0.14f,0.05f},0.95f,0.025f,0.025f);
    for (float x : {-1.06f,1.06f}) {
        for (float z : {-1.42f,1.42f}) {
            cylinderX(carVertices,{x,0.43f,z},wheelRadius,0.25f,0.045f,0.05f,0.055f);
            cylinderX(carVertices,{x*1.12f,0.43f,z},wheelRadius*0.46f,0.035f,0.62f,0.64f,0.67f);
        }
    }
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
uniform mat4 uMvp;
out vec3 vColor;
void main(){ vColor=aColor; gl_Position=uMvp*vec4(aPosition,1.0); }
)GLSL";
const char* fragmentShaderSource=R"GLSL(#version 300 es
precision mediump float;
in vec3 vColor;
out vec4 outColor;
void main(){ outColor=vec4(vColor,1.0); }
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

void destroyGpuResources() {
    if (worldVao) glDeleteVertexArrays(1, &worldVao);
    if (carVao) glDeleteVertexArrays(1, &carVao);
    if (smokeVao) glDeleteVertexArrays(1, &smokeVao);
    if (worldVbo) glDeleteBuffers(1, &worldVbo);
    if (carVbo) glDeleteBuffers(1, &carVbo);
    if (smokeVbo) glDeleteBuffers(1, &smokeVbo);
    if (program) glDeleteProgram(program);
    worldVao = carVao = smokeVao = 0;
    worldVbo = carVbo = smokeVbo = 0;
    program = 0;
    mvpLocation = -1;
}

void setMvp(const Mat4& mvp) { glUniformMatrix4fv(mvpLocation,1,GL_FALSE,mvp.v); }
Mat4 viewProjection(const nexus::VehicleState& state) {
    const Vec3 position{state.x,0.0f,state.z};
    const Vec3 forward=forwardVector(state.yaw);
    Vec3 eye, target;
    if (cockpitCamera) {
        eye=add(position,add(scale(forward,0.38f),{0.0f,1.30f,0.0f}));
        target=add(eye,add(scale(forward,18.0f),{0.0f,-0.04f,0.0f}));
    } else {
        eye=add(position,add(scale(forward,-8.5f),{0.0f,4.2f,0.0f}));
        target=add(position,add(scale(forward,8.0f),{0.0f,0.9f,0.0f}));
    }
    const Mat4 projection=perspective(65.0f*kPi/180.0f,
        static_cast<float>(surfaceWidth)/static_cast<float>(std::max(1,surfaceHeight)),
        0.1f,1800.0f);
    return multiply(projection,lookAt(eye,target,{0.0f,1.0f,0.0f}));
}
void drawDriftSmoke(const Mat4& vp, const nexus::VehicleState& state) {
    if (!state.drifting) return;
    static std::vector<Vertex> smoke;
    smoke.clear();
    if (smoke.capacity() < 30) smoke.reserve(30);
    const Vec3 forward=forwardVector(state.yaw);
    const Vec3 right=rightVector(state.yaw);
    const Vec3 rear=add(Vec3{state.x,0.02f,state.z},scale(forward,2.05f));
    for (int i=0;i<5;++i) {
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
void drawScene(const nexus::VehicleState& state) {
    const Mat4 vp=viewProjection(state);
    glBindVertexArray(worldVao);
    setMvp(vp);
    glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(worldVertices.size()));

    if (!cockpitCamera) {
        const Mat4 carMvp=multiply(vp,carModelMatrix(state));
        glBindVertexArray(carVao);
        setMvp(carMvp);
        glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(carVertices.size()));
    }
    glBindVertexArray(0);
    drawDriftSmoke(vp,state);
}
void applyMapSky() {
    if (selectedMap==0) glClearColor(0.025f,0.045f,0.10f,1.0f);
    else if (selectedMap==1) glClearColor(0.78f,0.43f,0.25f,1.0f);
    else glClearColor(0.43f,0.62f,0.78f,1.0f);
}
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
    if (mvpLocation < 0) {
        LOGE("Required uMvp shader uniform was not found");
        destroyGpuResources();
        return;
    }
    glEnable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    {
        std::lock_guard<std::mutex> lock(stateMutex);
        vehicleState=nexus::VehicleState{};
        driveInput=nexus::DriveInput{};
    }
    buildWorld();
    buildCar();
    if (!createMesh(worldVao, worldVbo, worldVertices, GL_STATIC_DRAW) ||
        !createMesh(carVao, carVbo, carVertices, GL_STATIC_DRAW) ||
        !createMesh(smokeVao, smokeVbo, {}, GL_DYNAMIC_DRAW)) {
        LOGE("Unable to initialize scene mesh buffers");
        destroyGpuResources();
        return;
    }
    applyMapSky();
    previousFrame=std::chrono::steady_clock::now();
    LOGI("NEXUS Racing 3D scene initialized");
}
extern "C" JNIEXPORT void JNICALL
Java_com_nexus_racing_NativeRenderer_nativeResize(JNIEnv*,jclass,jint w,jint h) {
    surfaceWidth=std::max(1,static_cast<int>(w));
    surfaceHeight=std::max(1,static_cast<int>(h));
    glViewport(0,0,surfaceWidth,surfaceHeight);
}
extern "C" JNIEXPORT void JNICALL
Java_com_nexus_racing_NativeRenderer_nativeFrame(JNIEnv*,jclass) {
    if (!program) return;
    const auto now=std::chrono::steady_clock::now();
    float dt=std::chrono::duration<float>(now-previousFrame).count();
    previousFrame=now;
    dt=std::clamp(dt,0.0f,0.05f);
    nexus::VehicleState stateSnapshot;
    {
        std::lock_guard<std::mutex> lock(stateMutex);
        if (!paused) {
            nexus::StepVehicle(vehicleState,driveInput,selectedVehicle,dt);
            // Road-edge contacts are resolved inside StepVehicle using the active track bounds.
            if (vehicleState.z < -1380.0f) vehicleState.z=90.0f;
        }
        stateSnapshot=vehicleState;
    }
    applyMapSky();
    glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    glUseProgram(program);
    drawScene(stateSnapshot);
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
Java_com_nexus_racing_NativeRenderer_nativeToggleCamera(JNIEnv*,jclass) {
    cockpitCamera=!cockpitCamera;
    LOGI("Camera mode: %s",cockpitCamera?"cockpit":"chase");
}
extern "C" JNIEXPORT void JNICALL
Java_com_nexus_racing_NativeRenderer_nativeSelectMap(JNIEnv*,jclass,jint mapId) {
    selectedMap=std::clamp(static_cast<int>(mapId),0,2);
    buildWorld();
    if (!updateMesh(worldVao, worldVbo, worldVertices, GL_STATIC_DRAW)) {
        LOGE("Unable to upload selected region mesh");
    }
    applyMapSky();
    std::lock_guard<std::mutex> lock(stateMutex);
    vehicleState=nexus::VehicleState{};
    driveInput=nexus::DriveInput{};
    LOGI("Selected region: %d",selectedMap);
}
extern "C" JNIEXPORT void JNICALL
Java_com_nexus_racing_NativeRenderer_nativeSelectVehicle(JNIEnv*,jclass,jint vehicleId) {
    selectedVehicle=std::clamp(static_cast<int>(vehicleId),0,2);
    buildCar();
    if (!updateMesh(carVao, carVbo, carVertices, GL_STATIC_DRAW)) {
        LOGE("Unable to upload selected vehicle mesh");
    }
    std::lock_guard<std::mutex> lock(stateMutex);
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
    LOGI("Selected vehicle: %d",selectedVehicle);
}
extern "C" JNIEXPORT void JNICALL
Java_com_nexus_racing_NativeRenderer_nativeSetPaused(JNIEnv*,jclass,jboolean value) {
    std::lock_guard<std::mutex> lock(stateMutex);
    paused=value==JNI_TRUE;
    driveInput=nexus::DriveInput{};
}
extern "C" JNIEXPORT jfloatArray JNICALL
Java_com_nexus_racing_NativeRenderer_nativeGetTelemetry(JNIEnv* env,jclass) {
    float values[5]{};
    {
        std::lock_guard<std::mutex> lock(stateMutex);
        values[0]=vehicleState.speed*3.6f;
        values[1]=vehicleState.driftAngle;
        values[2]=static_cast<float>(vehicleState.gear);
        values[3]=vehicleState.drifting?1.0f:0.0f;
        values[4]=vehicleState.lateralSpeed;
    }
    jfloatArray result=env->NewFloatArray(5);
    if (result) env->SetFloatArrayRegion(result,0,5,values);
    return result;
}
