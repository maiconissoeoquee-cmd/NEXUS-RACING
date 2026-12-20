package com.nexus.racing;

import android.app.Activity;
import android.os.Bundle;
import android.view.View;
import android.widget.FrameLayout;

public final class MainActivity extends Activity implements NexusOverlay.Listener {
    private GameSurface surface;
    private NexusOverlay overlay;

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

    @Override public void onMapSelected(int mapId) {
        if (surface!=null) surface.selectMap(mapId);
    }

    @Override public void onVehicleSelected(int vehicleId) {
        if (surface!=null) surface.selectVehicle(vehicleId);
    }

    @Override public void onCameraToggle() {
        if (surface!=null) surface.toggleCamera();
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
