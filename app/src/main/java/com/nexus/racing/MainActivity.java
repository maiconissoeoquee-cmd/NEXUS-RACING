package com.nexus.racing;

import android.app.Activity;
import android.opengl.GLSurfaceView;
import android.os.Bundle;
import android.view.MotionEvent;
import android.view.View;
import android.widget.FrameLayout;
import android.widget.TextView;

public final class MainActivity extends Activity {
    private GameSurface surface;
    private TextView hud;
    private long lastHudUpdate;

    @Override public void onCreate(Bundle state) {
        super.onCreate(state);
        getWindow().getDecorView().setSystemUiVisibility(
            View.SYSTEM_UI_FLAG_FULLSCREEN | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION |
            View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY | View.SYSTEM_UI_FLAG_LAYOUT_STABLE |
            View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN);
        FrameLayout root = new FrameLayout(this);
        surface = new GameSurface(this);
        root.addView(surface);
        hud = new TextView(this);
        hud.setText("NEXUS RACING  |  FOUNDATION 0.1  |  TOUCH TO DRIVE");
        hud.setTextColor(0xffffffff);
        hud.setTextSize(12);
        hud.setPadding(24, 18, 24, 18);
        root.addView(hud);
        root.setOnTouchListener((v, e) -> {
            float x = e.getX() / Math.max(1f, v.getWidth());
            float y = e.getY() / Math.max(1f, v.getHeight());
            if (e.getAction() == MotionEvent.ACTION_DOWN || e.getAction() == MotionEvent.ACTION_MOVE) {
                float steer = x < 0.5f ? -Math.min(1f, (0.5f-x)*3.5f) : Math.min(1f, (x-0.5f)*3.5f);
                float throttle = y > 0.55f ? 1f : 0f;
                float brake = y < 0.35f ? 1f : 0f;
                surface.setInput(steer, throttle, brake);
                if (x > 0.84f && y < 0.22f && e.getAction() == MotionEvent.ACTION_DOWN) surface.toggleCamera();
            } else if (e.getAction() == MotionEvent.ACTION_UP || e.getAction() == MotionEvent.ACTION_CANCEL) {
                surface.setInput(0f, 0f, 0f);
            }
            return true;
        });
        setContentView(root);
    }

    @Override protected void onPause() { super.onPause(); if (surface != null) surface.onPause(); }
    @Override protected void onResume() { super.onResume(); if (surface != null) surface.onResume(); }
}
