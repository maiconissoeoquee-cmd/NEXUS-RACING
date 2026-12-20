package com.nexus.racing;

import android.app.Activity;
import android.graphics.Color;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.os.Bundle;
import android.view.Gravity;
import android.view.MotionEvent;
import android.view.View;
import android.widget.FrameLayout;
import android.widget.TextView;

public final class MainActivity extends Activity {
    private GameSurface surface;
    private float steeringInput;
    private float throttleInput;
    private float brakeInput;

    @Override public void onCreate(Bundle state) {
        super.onCreate(state);
        getWindow().getDecorView().setSystemUiVisibility(
            View.SYSTEM_UI_FLAG_FULLSCREEN | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION |
            View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY | View.SYSTEM_UI_FLAG_LAYOUT_STABLE |
            View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN);

        FrameLayout root = new FrameLayout(this);
        surface = new GameSurface(this);
        root.addView(surface);

        TextView hud = new TextView(this);
        hud.setText("NEXUS RACING  •  3D TEST TRACK");
        hud.setTextColor(Color.WHITE);
        hud.setTextSize(13);
        hud.setTypeface(Typeface.DEFAULT_BOLD);
        hud.setPadding(dp(16), dp(10), dp(16), dp(10));
        hud.setBackground(panelBackground(0x990b1119));
        FrameLayout.LayoutParams hudParams = new FrameLayout.LayoutParams(
            FrameLayout.LayoutParams.WRAP_CONTENT, FrameLayout.LayoutParams.WRAP_CONTENT,
            Gravity.TOP | Gravity.CENTER_HORIZONTAL);
        hudParams.topMargin = dp(14);
        root.addView(hud, hudParams);

        addControl(root, "◀", Gravity.BOTTOM | Gravity.LEFT, 0);
        addControl(root, "▶", Gravity.BOTTOM | Gravity.LEFT, 1);
        addControl(root, "FREIO", Gravity.BOTTOM | Gravity.RIGHT, 2);
        addControl(root, "ACEL.", Gravity.BOTTOM | Gravity.RIGHT, 3);

        TextView camera = makeButton("CÂMERA");
        FrameLayout.LayoutParams cameraParams = new FrameLayout.LayoutParams(dp(104), dp(48),
            Gravity.TOP | Gravity.RIGHT);
        cameraParams.topMargin = dp(16);
        cameraParams.rightMargin = dp(18);
        root.addView(camera, cameraParams);
        camera.setOnClickListener(v -> surface.toggleCamera());

        setContentView(root);
    }

    private void addControl(FrameLayout root, String label, int gravity, int control) {
        TextView button = makeButton(label);
        FrameLayout.LayoutParams params = new FrameLayout.LayoutParams(dp(76), dp(76), gravity);
        params.leftMargin = dp(control == 0 ? 22 : 108);
        params.rightMargin = dp(control == 2 ? 108 : 22);
        params.bottomMargin = dp(22);
        root.addView(button, params);
        button.setOnTouchListener((v, event) -> {
            if (event.getAction() == MotionEvent.ACTION_DOWN ||
                event.getAction() == MotionEvent.ACTION_MOVE) {
                setControl(control, 1f);
            } else if (event.getAction() == MotionEvent.ACTION_UP ||
                       event.getAction() == MotionEvent.ACTION_CANCEL) {
                setControl(control, 0f);
            }
            return true;
        });
    }

    private TextView makeButton(String label) {
        TextView button = new TextView(this);
        button.setText(label);
        button.setTextColor(Color.WHITE);
        button.setTextSize(14);
        button.setTypeface(Typeface.DEFAULT_BOLD);
        button.setGravity(Gravity.CENTER);
        button.setBackground(panelBackground(0xaa111923));
        button.setElevation(dp(5));
        return button;
    }

    private GradientDrawable panelBackground(int color) {
        GradientDrawable shape = new GradientDrawable();
        shape.setColor(color);
        shape.setCornerRadius(dp(16));
        shape.setStroke(dp(1), 0x667b91a8);
        return shape;
    }

    private void setControl(int control, float value) {
        switch (control) {
            case 0: steeringInput = -value; break;
            case 1: steeringInput = value; break;
            case 2: brakeInput = value; break;
            case 3: throttleInput = value; break;
            default: break;
        }
        if (surface != null) {
            surface.setInput(steeringInput, throttleInput, brakeInput);
        }
    }

    private int dp(float value) {
        return (int)(value * getResources().getDisplayMetrics().density + 0.5f);
    }

    @Override protected void onPause() {
        super.onPause();
        if (surface != null) surface.onPause();
    }

    @Override protected void onResume() {
        super.onResume();
        if (surface != null) surface.onResume();
    }
}
