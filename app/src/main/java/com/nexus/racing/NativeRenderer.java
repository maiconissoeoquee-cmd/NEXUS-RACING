package com.nexus.racing;

import android.opengl.GLSurfaceView;
import android.content.res.AssetManager;
import javax.microedition.khronos.egl.EGLConfig;
import javax.microedition.khronos.opengles.GL10;

final class NativeRenderer implements GLSurfaceView.Renderer {
    private final AssetManager assetManager;

    static {
        System.loadLibrary("nexus_engine");
    }

    NativeRenderer(AssetManager manager) {
        assetManager = manager;
        nativeSetAssetManager(assetManager);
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

    static native void nativeSetAssetManager(AssetManager manager);
    static native void nativeInit();
    static native void nativeResize(int width, int height);
    static native void nativeFrame();
    static native void nativeSetInput(float steering, float throttle, float brake, float handbrake);
    static native void nativeSetPlayerInput(float forward,float strafe,float lookDelta);
    static native void nativeExitVehicle();
    static native void nativeEnterVehicle();
    static native void nativeFireWeapon();
    static native void nativeReloadWeapon();
    static native void nativeToggleCamera();
    static native void nativeSelectMap(int mapId);
    static native void nativeSelectVehicle(int vehicleId);
    static native void nativeSetPaused(boolean paused);
    static native void nativeSetGaragePreview(boolean enabled);
    static native void nativeSetGarageShowcaseAsset(int assetId);
    static native void nativeSetGraphicsQuality(int quality);
    static native void nativeStartRace();
    static native void nativeStartFreeDrive();
    static native float[] nativeGetTelemetry();
}
