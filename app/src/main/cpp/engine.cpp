#include <jni.h>
#include <GLES3/gl3.h>
#include <android/log.h>
#include <algorithm>
#include <cmath>

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, "NEXUS", __VA_ARGS__)

namespace {
GLuint program = 0, vao = 0, vbo = 0;
GLint mvpLoc = -1;
int width = 1, height = 1;
float steer = 0.f, throttle = 0.f, brake = 0.f;
float carX = 0.f, speed = 0.f, yaw = 0.f;
bool cockpit = false;
float vertices[] = {
    // road ribbon, simple colored geometry in normalized clip-space
    -0.32f,-1.f,0.f,  0.32f,-1.f,0.f,  0.12f,1.f,0.f,
    -0.32f,-1.f,0.f,  0.12f,1.f,0.f, -0.12f,1.f,0.f,
    // center lane markings
    -0.012f,-1.f,0.01f, 0.012f,-1.f,0.01f, 0.012f,1.f,0.01f,
    -0.012f,-1.f,0.01f, 0.012f,1.f,0.01f, -0.012f,1.f,0.01f,
    -0.10f,-0.78f,0.02f, 0.10f,-0.78f,0.02f, 0.07f,-0.48f,0.02f,
    -0.10f,-0.78f,0.02f, 0.07f,-0.48f,0.02f, -0.07f,-0.48f,0.02f
};
const char* vs = R"(#version 300 es
layout(location=0) in vec3 aPos;
uniform mat4 uMvp;
void main(){ gl_Position=uMvp*vec4(aPos,1.0); })";
const char* fs = R"(#version 300 es
precision mediump float;
uniform vec4 uColor;
out vec4 color;
void main(){ color=uColor; })";
GLuint compile(GLenum type, const char* src) {
    GLuint s=glCreateShader(type); glShaderSource(s,1,&src,nullptr); glCompileShader(s);
    GLint ok=0; glGetShaderiv(s,GL_COMPILE_STATUS,&ok);
    if(!ok){ char log[1024]; glGetShaderInfoLog(s,1024,nullptr,log); LOGI("Shader: %s",log); }
    return s;
}
void draw(GLenum mode, GLint first, GLsizei count, float r,float g,float b) {
    GLint colorLoc=glGetUniformLocation(program,"uColor");
    glUniform4f(colorLoc,r,g,b,1.f);
    glDrawArrays(mode,first,count);
}
}

extern "C" JNIEXPORT void JNICALL
Java_com_nexus_racing_NativeRenderer_nativeInit(JNIEnv*, jclass) {
    GLuint v=compile(GL_VERTEX_SHADER,vs), f=compile(GL_FRAGMENT_SHADER,fs);
    program=glCreateProgram(); glAttachShader(program,v); glAttachShader(program,f); glLinkProgram(program);
    glDeleteShader(v); glDeleteShader(f);
    glGenVertexArrays(1,&vao); glBindVertexArray(vao);
    glGenBuffers(1,&vbo); glBindBuffer(GL_ARRAY_BUFFER,vbo);
    glBufferData(GL_ARRAY_BUFFER,sizeof(vertices),vertices,GL_STATIC_DRAW);
    glEnableVertexAttribArray(0); glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,3*sizeof(float),nullptr);
    glEnable(GL_DEPTH_TEST); glClearColor(0.36f,0.62f,0.82f,1.f);
    LOGI("NEXUS native renderer initialized");
}
extern "C" JNIEXPORT void JNICALL
Java_com_nexus_racing_NativeRenderer_nativeResize(JNIEnv*, jclass, jint w,jint h) {
    width=std::max(1,(int)w); height=std::max(1,(int)h); glViewport(0,0,width,height);
}
extern "C" JNIEXPORT void JNICALL
Java_com_nexus_racing_NativeRenderer_nativeFrame(JNIEnv*, jclass) {
    speed += (throttle*0.012f) - (brake*0.025f) - 0.002f;
    speed=std::clamp(speed,0.f,1.f);
    yaw += steer*speed*0.018f; carX=std::clamp(carX+steer*speed*0.009f,-0.22f,0.22f);
    glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    glUseProgram(program); glBindVertexArray(vao);
    GLint m=glGetUniformLocation(program,"uMvp");
    const float identity[16]={1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
    glUniformMatrix4fv(m,1,GL_FALSE,identity);
    draw(GL_TRIANGLES,0,6,0.16f,0.17f,0.18f);
    draw(GL_TRIANGLES,6,6,0.95f,0.88f,0.48f);
    // Flat placeholder car silhouette; replaced by a 3D vehicle mesh in milestone 0.2.
    draw(GL_TRIANGLES,12,6,0.82f,0.08f,0.045f);
    (void)carX; (void)yaw; (void)cockpit;
}
extern "C" JNIEXPORT void JNICALL
Java_com_nexus_racing_NativeRenderer_nativeToggleCamera(JNIEnv*, jclass) {
    cockpit=!cockpit; LOGI("Camera mode: %s",cockpit?"cockpit":"chase");
}
extern "C" JNIEXPORT void JNICALL
Java_com_nexus_racing_GameSurface_nativeSetInput(JNIEnv*, jclass, jfloat s,jfloat t,jfloat b) {
    steer=std::clamp(s,-1.f,1.f); throttle=std::clamp(t,0.f,1.f); brake=std::clamp(b,0.f,1.f);
}
