package com.nexus.racing;

import android.opengl.GLSurfaceView;
import javax.microedition.khronos.egl.EGLConfig;
import javax.microedition.khronos.opengles.GL10;

final class NativeRenderer implements GLSurfaceView.Renderer {
    static {
        System.loadLibrary("nexus_engine");
    }

    @Override public void onSurfaceCreated(GL10 gl, EGLConfig config) {
        nativeInit();
    }

    @Override public void onSurfaceChanged(GL10 gl, int width, int height) {
        nativeResize(width, height);
    }

    @Override public void onDrawFrame(GL10 gl) {
        nativeFrame();
    }

    static native void nativeInit();
    static native void nativeResize(int width, int height);
    static native void nativeFrame();
    static native void nativeSetInput(float steering, float throttle, float brake, float handbrake);
    static native void nativeToggleCamera();
    static native void nativeSelectMap(int mapId);
    static native void nativeSelectVehicle(int vehicleId);
    static native void nativeSetPaused(boolean paused);
    static native void nativeStartRace();
    static native void nativeStartFreeDrive();
    static native float[] nativeGetTelemetry();
}
