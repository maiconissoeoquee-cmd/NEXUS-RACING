package com.nexus.racing;

import android.content.Context;
import android.opengl.GLSurfaceView;

final class GameSurface extends GLSurfaceView {
    private final NativeRenderer renderer;
    GameSurface(Context context) {
        super(context);
        setEGLContextClientVersion(3);
        renderer = new NativeRenderer();
        setRenderer(renderer);
        setRenderMode(GLSurfaceView.RENDERMODE_CONTINUOUSLY);
        setPreserveEGLContextOnPause(true);
    }
    void setInput(float steer, float throttle, float brake) {
        queueEvent(() -> nativeSetInput(steer, throttle, brake));
    }
    void toggleCamera() { queueEvent(NativeRenderer::nativeToggleCamera); }

    private static native void nativeSetInput(float steer, float throttle, float brake);
}
