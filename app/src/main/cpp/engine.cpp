#include <jni.h>
#include <GLES3/gl3.h>
#include <android/log.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <vector>

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, "NEXUS", __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "NEXUS", __VA_ARGS__)

namespace {
constexpr float kPi = 3.1415926535f;
struct Vec3 { float x, y, z; };
struct Mat4 { float v[16]; };
struct Vertex { float x, y, z, r, g, b; };

GLuint program = 0, vao = 0, vbo = 0;
GLint mvpLocation = -1;
int surfaceWidth = 1, surfaceHeight = 1;
float steerInput = 0.f, throttleInput = 0.f, brakeInput = 0.f;
float carX = 0.f, carZ = 0.f, carYaw = 0.f, speed = 0.f;
bool cockpitCamera = false;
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
    return scale(a, 1.f/length);
}
Mat4 identity() {
    Mat4 m{};
    m.v[0]=m.v[5]=m.v[10]=m.v[15]=1.f;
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
    const float f = 1.f/std::tan(fovRadians*0.5f);
    m.v[0]=f/std::max(0.1f,aspect);
    m.v[5]=f;
    m.v[10]=(farPlane+nearPlane)/(nearPlane-farPlane);
    m.v[11]=-1.f;
    m.v[14]=(2.f*farPlane*nearPlane)/(nearPlane-farPlane);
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
Mat4 carModelMatrix() {
    Mat4 m=identity();
    const float c=std::cos(carYaw), s=std::sin(carYaw);
    m.v[0]=c; m.v[2]=s; m.v[8]=-s; m.v[10]=c;
    m.v[12]=carX; m.v[13]=0.f; m.v[14]=carZ;
    return m;
}
Vec3 carForward() { return {std::sin(carYaw),0.f,-std::cos(carYaw)}; }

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
    const float x=size.x*.5f, y=size.y*.5f, z=size.z*.5f;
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
void cylinderX(std::vector<Vertex>& out, Vec3 center, float radius, float width,
               float r, float g, float blue) {
    constexpr int segments=16;
    for (int i=0;i<segments;++i) {
        const float a0=2.f*kPi*i/segments, a1=2.f*kPi*(i+1)/segments;
        const float y0=std::cos(a0)*radius, z0=std::sin(a0)*radius;
        const float y1=std::cos(a1)*radius, z1=std::sin(a1)*radius;
        Vec3 l0{center.x-width*.5f,center.y+y0,center.z+z0};
        Vec3 l1{center.x-width*.5f,center.y+y1,center.z+z1};
        Vec3 r0{center.x+width*.5f,center.y+y0,center.z+z0};
        Vec3 r1{center.x+width*.5f,center.y+y1,center.z+z1};
        quad(out,l0,r0,r1,l1,r,g,blue);
        triangle(out,{center.x-width*.5f,center.y,center.z},l1,l0,r*.75f,g*.75f,blue*.75f);
        triangle(out,{center.x+width*.5f,center.y,center.z},r0,r1,r0,r,g,blue);
    }
}
void buildWorld() {
    worldVertices.clear();
    quad(worldVertices,{-180.f,-.18f,-1250.f},{180.f,-.18f,-1250.f},
         {180.f,-.18f,120.f},{-180.f,-.18f,120.f},.16f,.31f,.18f);
    quad(worldVertices,{-9.f,-.02f,-1250.f},{9.f,-.02f,-1250.f},
         {9.f,-.02f,120.f},{-9.f,-.02f,120.f},.18f,.19f,.21f);
    quad(worldVertices,{-11.f,-.01f,-1250.f},{-9.f,-.01f,-1250.f},
         {-9.f,-.01f,120.f},{-11.f,-.01f,120.f},.42f,.42f,.39f);
    quad(worldVertices,{9.f,-.01f,-1250.f},{11.f,-.01f,-1250.f},
         {11.f,-.01f,120.f},{9.f,-.01f,120.f},.42f,.42f,.39f);
    for (int z=-1240; z<100; z+=18) {
        quad(worldVertices,{-.12f,.005f,(float)z},{.12f,.005f,(float)z},
             {.12f,.005f,(float)(z+8)},{-.12f,.005f,(float)(z+8)},.92f,.86f,.62f);
    }
    for (int i=0;i<36;++i) {
        const float z=-24.f-i*32.f;
        const float h=10.f+(i%5)*3.5f;
        const float w=7.f+(i%3)*2.f;
        const float offset=19.f+(i%4)*7.f;
        const float shade=.24f+(i%4)*.035f;
        box(worldVertices,{-offset,h*.5f,z},{w,h,12.f},shade,shade+.025f,shade+.05f);
        box(worldVertices,{ offset,h*.5f,z-8.f},{w,h+2.f,12.f},shade+.04f,shade+.02f,shade);
        for (int floor=1;floor<3;++floor) {
            const float wy=1.4f+floor*2.5f;
            box(worldVertices,{-offset+w*.5f+.012f,wy,z},{.025f,1.1f,1.4f},.34f,.52f,.62f);
            box(worldVertices,{ offset-w*.5f-.012f,wy,z-8.f},{.025f,1.1f,1.4f},.34f,.52f,.62f);
        }
    }
    // Low roadside barriers give the first track a readable, bounded driving corridor.
    for (int z=-1180;z<100;z+=24) {
        box(worldVertices,{-10.2f,.42f,(float)z},{.35f,.8f,18.f},.65f,.67f,.64f);
        box(worldVertices,{ 10.2f,.42f,(float)z},{.35f,.8f,18.f},.65f,.67f,.64f);
    }
}
void buildCar() {
    carVertices.clear();
    // A low-poly 3D vehicle blockout with separate hood, cabin, glass, bumpers and wheels.
    box(carVertices,{0.f,.62f,0.f},{2.05f,.48f,4.35f},.72f,.055f,.035f);
    box(carVertices,{0.f,.88f,-1.22f},{2.f,.32f,1.72f},.82f,.075f,.04f);
    box(carVertices,{0.f,1.12f,.35f},{1.72f,.78f,2.05f},.68f,.045f,.03f);
    box(carVertices,{0.f,1.48f,-.34f},{1.57f,.32f,.08f},.18f,.34f,.42f);
    box(carVertices,{0.f,1.48f,1.05f},{1.48f,.3f,.08f},.16f,.29f,.36f);
    box(carVertices,{0.f,.46f,-2.19f},{2.08f,.18f,.16f},.12f,.12f,.13f);
    box(carVertices,{0.f,.46f,2.19f},{2.08f,.18f,.16f},.12f,.12f,.13f);
    box(carVertices,{-.72f,.88f,-2.08f},{.32f,.12f,.05f},1.f,.86f,.56f);
    box(carVertices,{ .72f,.88f,-2.08f},{.32f,.12f,.05f},1.f,.86f,.56f);
    for (float x : {-1.02f,1.02f}) {
        for (float z : {-1.38f,1.38f}) {
            cylinderX(carVertices,{x,.43f,z},.42f,.25f,.055f,.06f,.065f);
            cylinderX(carVertices,{x*1.12f,.43f,z},.19f,.035f,.58f,.59f,.6f);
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
void uploadVertices(const std::vector<Vertex>& vertices, GLenum usage) {
    glBufferData(GL_ARRAY_BUFFER,vertices.size()*sizeof(Vertex),
                 vertices.empty()?nullptr:vertices.data(),usage);
}
void setMvp(const Mat4& mvp) {
    glUniformMatrix4fv(mvpLocation,1,GL_FALSE,mvp.v);
}
void updateVehicle(float dt) {
    const float acceleration=throttleInput*19.f;
    const float braking=brakeInput*34.f;
    const float drag=1.05f+speed*.025f;
    speed=std::clamp(speed+(acceleration-braking-drag)*dt,0.f,62.f);
    const float steeringResponse=(.25f+speed*.035f);
    carYaw += steerInput*steeringResponse*dt;
    const Vec3 forward=carForward();
    carX += forward.x*speed*dt;
    carZ += forward.z*speed*dt;
    if (carX < -6.1f || carX > 6.1f) {
        carX=std::clamp(carX,-6.1f,6.1f);
        speed*=.55f;
        carYaw*=.82f;
    }
    if (carZ < -1200.f) { carZ=0.f; }
}
Mat4 viewProjection() {
    const Vec3 position{carX,0.f,carZ};
    const Vec3 forward=carForward();
    Vec3 eye, target;
    if (cockpitCamera) {
        eye=add(position,add(scale(forward,.45f),{0.f,1.24f,0.f}));
        target=add(eye,add(scale(forward,12.f),{0.f,-.04f,0.f}));
    } else {
        eye=add(position,add(scale(forward,-8.f),{0.f,4.1f,0.f}));
        target=add(position,add(scale(forward,7.f),{0.f,1.0f,0.f}));
    }
    const Mat4 projection=perspective(66.f*kPi/180.f,
        (float)surfaceWidth/(float)std::max(1,surfaceHeight),.1f,1600.f);
    return multiply(projection,lookAt(eye,target,{0.f,1.f,0.f}));
}
void drawWorld(const Mat4& vp) {
    glBindBuffer(GL_ARRAY_BUFFER,vbo);
    uploadVertices(worldVertices,GL_STATIC_DRAW);
    setMvp(vp);
    glDrawArrays(GL_TRIANGLES,0,(GLsizei)worldVertices.size());
}
void drawCar(const Mat4& vp) {
    buildCar();
    const Mat4 mvp=multiply(vp,carModelMatrix());
    glBindBuffer(GL_ARRAY_BUFFER,vbo);
    uploadVertices(carVertices,GL_DYNAMIC_DRAW);
    setMvp(mvp);
    glDrawArrays(GL_TRIANGLES,0,(GLsizei)carVertices.size());
}
}

extern "C" JNIEXPORT void JNICALL
Java_com_nexus_racing_NativeRenderer_nativeInit(JNIEnv*,jclass) {
    GLuint vertex=compileShader(GL_VERTEX_SHADER,vertexShaderSource);
    GLuint fragment=compileShader(GL_FRAGMENT_SHADER,fragmentShaderSource);
    if (!vertex || !fragment) {
        if (vertex) glDeleteShader(vertex);
        if (fragment) glDeleteShader(fragment);
        return;
    }
    program=glCreateProgram();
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
    glGenVertexArrays(1,&vao);
    glBindVertexArray(vao);
    glGenBuffers(1,&vbo);
    glBindBuffer(GL_ARRAY_BUFFER,vbo);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),(void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),(void*)(3*sizeof(float)));
    glEnable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glClearColor(.48f,.69f,.86f,1.f);
    buildWorld();
    previousFrame=std::chrono::steady_clock::now();
    LOGI("NEXUS 3D renderer initialized: perspective camera and vehicle blockout");
}
extern "C" JNIEXPORT void JNICALL
Java_com_nexus_racing_NativeRenderer_nativeResize(JNIEnv*,jclass,jint w,jint h) {
    surfaceWidth=std::max(1,(int)w);
    surfaceHeight=std::max(1,(int)h);
    glViewport(0,0,surfaceWidth,surfaceHeight);
}
extern "C" JNIEXPORT void JNICALL
Java_com_nexus_racing_NativeRenderer_nativeFrame(JNIEnv*,jclass) {
    if (!program) return;
    const auto now=std::chrono::steady_clock::now();
    float dt=std::chrono::duration<float>(now-previousFrame).count();
    previousFrame=now;
    dt=std::clamp(dt,0.f,.05f);
    updateVehicle(dt);
    glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    glUseProgram(program);
    glBindVertexArray(vao);
    const Mat4 vp=viewProjection();
    drawWorld(vp);
    drawCar(vp);
}
extern "C" JNIEXPORT void JNICALL
Java_com_nexus_racing_NativeRenderer_nativeToggleCamera(JNIEnv*,jclass) {
    cockpitCamera=!cockpitCamera;
    LOGI("Camera mode: %s",cockpitCamera?"cockpit":"chase");
}
extern "C" JNIEXPORT void JNICALL
Java_com_nexus_racing_GameSurface_nativeSetInput(JNIEnv*,jclass,jfloat steering,
                                                 jfloat throttle,jfloat brake) {
    steerInput=std::clamp(steering,-1.f,1.f);
    throttleInput=std::clamp(throttle,0.f,1.f);
    brakeInput=std::clamp(brake,0.f,1.f);
}
