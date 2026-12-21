package com.nexus.racing;

import android.content.Context;
import android.opengl.GLSurfaceView;

final class GameSurface extends GLSurfaceView {
    interface StartupListener { void onEngineStartupResult(boolean ready); }

    private final NativeRenderer renderer;

    GameSurface(Context context, StartupListener startupListener) {
        super(context);
        setEGLContextClientVersion(3);
        renderer = new NativeRenderer(context.getAssets(), startupListener);
        setRenderer(renderer);
        setRenderMode(GLSurfaceView.RENDERMODE_CONTINUOUSLY);
        setPreserveEGLContextOnPause(true);
    }

    void setInput(float steer, float throttle, float brake, float handbrake) {
        queueEvent(() -> NativeRenderer.nativeSetInput(steer, throttle, brake, handbrake));
    }
    void setPlayerInput(float forward,float strafe,float lookDelta) {
        queueEvent(() -> NativeRenderer.nativeSetPlayerInput(forward,strafe,lookDelta));
    }
    void exitVehicle() { queueEvent(NativeRenderer::nativeExitVehicle); }
    void enterVehicle() { queueEvent(NativeRenderer::nativeEnterVehicle); }
    void fireWeapon() { queueEvent(NativeRenderer::nativeFireWeapon); }
    void reloadWeapon() { queueEvent(NativeRenderer::nativeReloadWeapon); }

    void toggleCamera() {
        queueEvent(NativeRenderer::nativeToggleCamera);
    }

    void selectMap(int mapId) {
        queueEvent(() -> NativeRenderer.nativeSelectMap(mapId));
    }

    void selectVehicle(int vehicleId) {
        queueEvent(() -> NativeRenderer.nativeSelectVehicle(vehicleId));
    }

    void setGamePaused(boolean paused) {
        queueEvent(() -> NativeRenderer.nativeSetPaused(paused));
    }

    void setGaragePreview(boolean enabled) {
        queueEvent(() -> NativeRenderer.nativeSetGaragePreview(enabled));
    }

    void setGarageShowcaseAsset(int assetId) {
        queueEvent(() -> NativeRenderer.nativeSetGarageShowcaseAsset(assetId));
    }

    void setGraphicsQuality(int quality) {
        queueEvent(() -> NativeRenderer.nativeSetGraphicsQuality(quality));
    }

    void startRace() {
        queueEvent(NativeRenderer::nativeStartRace);
    }

    void startFreeDrive() {
        queueEvent(NativeRenderer::nativeStartFreeDrive);
    }

    float[] getTelemetry() {
        return NativeRenderer.nativeGetTelemetry();
    }
}
