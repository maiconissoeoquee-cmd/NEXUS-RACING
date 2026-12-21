package com.nexus.racing;

import android.app.Activity;
import android.content.SharedPreferences;
import android.os.Bundle;
import android.view.View;
import android.widget.FrameLayout;

public final class MainActivity extends Activity implements NexusOverlay.Listener {
    private GameSurface surface;
    private NexusOverlay overlay;
    private SharedPreferences gamePreferences;

    @Override public void onCreate(Bundle state) {
        super.onCreate(state);
        applyImmersiveMode();
        FrameLayout root = new FrameLayout(this);
        surface = new GameSurface(this);
        root.addView(surface, new FrameLayout.LayoutParams(
            FrameLayout.LayoutParams.MATCH_PARENT, FrameLayout.LayoutParams.MATCH_PARENT));
        overlay = new NexusOverlay(this, this);
        root.addView(overlay, new FrameLayout.LayoutParams(
            FrameLayout.LayoutParams.MATCH_PARENT, FrameLayout.LayoutParams.MATCH_PARENT));
        setContentView(root);
        gamePreferences = getSharedPreferences("nexus_racing", MODE_PRIVATE);
        int savedRegion = Math.max(0, Math.min(2, gamePreferences.getInt("selected_region", 0)));
        int savedVehicle = Math.max(0, Math.min(2, gamePreferences.getInt("selected_vehicle", 0)));
        int savedQuality = Math.max(0, Math.min(3, gamePreferences.getInt("graphics_quality", 3)));
        surface.selectMap(savedRegion);
        surface.selectVehicle(savedVehicle);
        surface.setGraphicsQuality(savedQuality);
        surface.setGamePaused(true);
    }

    private void applyImmersiveMode() {
        getWindow().getDecorView().setSystemUiVisibility(
            View.SYSTEM_UI_FLAG_FULLSCREEN | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION |
            View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY | View.SYSTEM_UI_FLAG_LAYOUT_STABLE |
            View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN);
    }

    @Override public void onInput(float steering,float throttle,float brake,float handbrake) {
        if (surface!=null) surface.setInput(steering,throttle,brake,handbrake);
    }
    @Override public void onPlayerInput(float forward,float strafe,float lookDelta) {
        if (surface!=null) surface.setPlayerInput(forward,strafe,lookDelta);
    }
    @Override public void onExitVehicle() { if(surface!=null) surface.exitVehicle(); }
    @Override public void onEnterVehicle() { if(surface!=null) surface.enterVehicle(); }
    @Override public void onFireWeapon() { if(surface!=null) surface.fireWeapon(); }
    @Override public void onReloadWeapon() { if(surface!=null) surface.reloadWeapon(); }

    @Override public void onMapSelected(int mapId) {
        int safeMap = Math.max(0, Math.min(2, mapId));
        if (gamePreferences != null) gamePreferences.edit().putInt("selected_region", safeMap).apply();
        if (surface!=null) surface.selectMap(safeMap);
    }

    @Override public void onVehicleSelected(int vehicleId) {
        int safeVehicle = Math.max(0, Math.min(2, vehicleId));
        if (gamePreferences != null) gamePreferences.edit().putInt("selected_vehicle", safeVehicle).apply();
        if (surface!=null) surface.selectVehicle(safeVehicle);
    }

    @Override public void onRaceStart() {
        if (surface!=null) surface.startRace();
    }

    @Override public void onFreeDriveStart() {
        if (surface!=null) surface.startFreeDrive();
    }

    @Override public void onCameraToggle() {
        if (surface!=null) surface.toggleCamera();
    }
    @Override public void onGaragePreviewChanged(boolean enabled) {
        if (surface!=null) surface.setGaragePreview(enabled);
    }

    @Override public void onGarageShowcaseAssetChanged(int assetId) {
        if (surface!=null) surface.setGarageShowcaseAsset(assetId);
    }

    @Override public void onGraphicsQualityChanged(int quality) {
        int safeQuality = Math.max(0, Math.min(3, quality));
        if (gamePreferences != null) gamePreferences.edit().putInt("graphics_quality", safeQuality).apply();
        if (surface != null) surface.setGraphicsQuality(safeQuality);
    }

    @Override public void onPauseChanged(boolean paused) {
        if (surface!=null) surface.setGamePaused(paused);
        if (paused && surface!=null) surface.setInput(0,0,0,0);
    }

    @Override public void onExitRequested() {
        finish();
    }

    @Override protected void onPause() {
        // Never leave throttle/steering latched when Android backgrounds the activity.
        if (overlay != null) overlay.pauseForLifecycle();
        else if (surface != null) {
            surface.setInput(0.0f, 0.0f, 0.0f, 0.0f);
            surface.setGamePaused(true);
        }
        if (surface != null) surface.onPause();
        super.onPause();
    }

    @Override protected void onResume() {
        super.onResume();
        applyImmersiveMode();
        if (surface!=null) surface.onResume();
        if (overlay!=null) overlay.resumeAfterLifecycle();
    }

    @Override protected void onDestroy() {
        if (overlay!=null) overlay.dispose();
        super.onDestroy();
    }
}
