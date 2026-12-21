package com.nexus.racing;

import android.app.Activity;
import android.content.SharedPreferences;
import android.graphics.Color;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.util.Log;
import android.view.View;
import android.widget.FrameLayout;

public final class MainActivity extends Activity implements NexusOverlay.Listener {
    private static final String TAG = "NexusStartup";
    private final Handler mainHandler = new Handler(Looper.getMainLooper());
    private FrameLayout root;
    private GameSurface surface;
    private NexusOverlay overlay;
    private SharedPreferences gamePreferences;
    private int savedRegion, savedVehicle, savedQuality, pendingStart;
    private boolean engineReady, startupFailed;

    @Override public void onCreate(Bundle state) {
        super.onCreate(state); applyImmersiveMode();
        gamePreferences=getSharedPreferences("nexus_racing",MODE_PRIVATE);
        savedRegion=Math.max(0,Math.min(2,gamePreferences.getInt("selected_region",0)));
        savedVehicle=Math.max(0,Math.min(2,gamePreferences.getInt("selected_vehicle",0)));
        savedQuality=Math.max(0,Math.min(3,gamePreferences.getInt("graphics_quality",0)));
        // Render the real branded game view before loading JNI or creating OpenGL.
        root=new FrameLayout(this); root.setBackgroundColor(Color.rgb(5,7,13));
        overlay=new NexusOverlay(this,this);
        root.addView(overlay,new FrameLayout.LayoutParams(-1,-1));
        setContentView(root);
        overlay.setEngineStatus("PREPARANDO O MOTOR 3D",false);
        root.postDelayed(this::preloadNativeRenderer,120L);
        mainHandler.postDelayed(() -> {
            if(!engineReady&&!startupFailed&&overlay!=null) overlay.setEngineStatus("CARREGANDO CIDADE E MODELOS 3D...",false);
        },4500L);
        mainHandler.postDelayed(() -> {
            if(!engineReady&&!startupFailed&&overlay!=null) overlay.setEngineStatus("AINDA INICIALIZANDO O MOTOR 3D...",false);
        },18000L);
    }

    private void preloadNativeRenderer() {
        if (overlay != null) overlay.setEngineStatus("LENDO MODELOS 3D E TEXTURAS...",false);
        new Thread(() -> {
            Throwable failure=null;
            try {
                Class.forName("com.nexus.racing.NativeRenderer",true,getClassLoader());
                if (!NativeRenderer.nativePrepareAssets(getAssets(),savedVehicle))
                    throw new IllegalStateException("O pré-carregamento dos modelos 3D não foi concluído");
            } catch(Throwable error) { failure=error; }
            final Throwable result=failure;
            runOnUiThread(() -> {
                if(isFinishing()||isDestroyed()||root==null) return;
                if(result!=null) {
                    startupFailed=true; Log.e(TAG,"Failed to load native renderer",result);
                    overlay.setEngineStatus("FALHA AO CARREGAR O MOTOR 3D",false);
                } else {
                    overlay.setEngineStatus("MODELOS PRONTOS — MONTANDO A CIDADE 3D...",false);
                    attachGameSurface();
                }
            });
        },"Nexus-Native-Library-Loader").start();
    }

    private void attachGameSurface() {
        if(surface!=null||root==null) return;
        try {
            surface=new GameSurface(this,ready -> runOnUiThread(() -> onEngineStartupResult(ready)));
            root.addView(surface,0,new FrameLayout.LayoutParams(-1,-1));
            overlay.setEngineStatus("INICIANDO A CENA 3D...",false);
            surface.onResume();
        } catch(Throwable error) {
            startupFailed=true; Log.e(TAG,"Could not create OpenGL surface",error);
            overlay.setEngineStatus("FALHA AO CRIAR A TELA 3D",false);
        }
    }

    private void onEngineStartupResult(boolean ready) {
        if(isFinishing()||isDestroyed()||surface==null||overlay==null) return;
        if(!ready) {
            startupFailed=true; Log.e(TAG,"Native engine initialization failed");
            overlay.setEngineStatus("FALHA NO MOTOR 3D — FECHE E ABRA O JOGO",false); return;
        }
        engineReady=true; surface.setGamePaused(true);
        // nativeInit already creates the default track/car; do not duplicate that expensive work.
        if(savedRegion!=0) surface.selectMap(savedRegion);
        if(savedVehicle!=0) surface.selectVehicle(savedVehicle);
        if(savedQuality!=0) surface.setGraphicsQuality(savedQuality);
        overlay.setEngineStatus("MOTOR 3D PRONTO",true); Log.i(TAG,"NEXUS Racing 3D engine ready");
        int requested=pendingStart; pendingStart=0;
        if(requested==1) surface.startRace(); else if(requested==2) surface.startFreeDrive();
    }

    private void applyImmersiveMode() {
        getWindow().getDecorView().setSystemUiVisibility(View.SYSTEM_UI_FLAG_FULLSCREEN|View.SYSTEM_UI_FLAG_HIDE_NAVIGATION|
            View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY|View.SYSTEM_UI_FLAG_LAYOUT_STABLE|
            View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION|View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN);
    }
    @Override public void onInput(float s,float t,float b,float h) { if(engineReady&&surface!=null) surface.setInput(s,t,b,h); }
    @Override public void onPlayerInput(float f,float s,float l) { if(engineReady&&surface!=null) surface.setPlayerInput(f,s,l); }
    @Override public void onExitVehicle() { if(engineReady&&surface!=null) surface.exitVehicle(); }
    @Override public void onEnterVehicle() { if(engineReady&&surface!=null) surface.enterVehicle(); }
    @Override public void onFireWeapon() { if(engineReady&&surface!=null) surface.fireWeapon(); }
    @Override public void onReloadWeapon() { if(engineReady&&surface!=null) surface.reloadWeapon(); }
    @Override public void onMapSelected(int id) {
        savedRegion=Math.max(0,Math.min(2,id));
        if(gamePreferences!=null) gamePreferences.edit().putInt("selected_region",savedRegion).apply();
        if(engineReady&&surface!=null) surface.selectMap(savedRegion);
    }
    @Override public void onVehicleSelected(int id) {
        savedVehicle=Math.max(0,Math.min(2,id));
        if(gamePreferences!=null) gamePreferences.edit().putInt("selected_vehicle",savedVehicle).apply();
        if(engineReady&&surface!=null) surface.selectVehicle(savedVehicle);
    }
    @Override public void onRaceStart() {
        if(engineReady&&surface!=null) surface.startRace();
        else { pendingStart=1; if(overlay!=null) overlay.setEngineStatus("AGUARDE — TERMINANDO A CENA 3D...",false); }
    }
    @Override public void onFreeDriveStart() {
        if(engineReady&&surface!=null) surface.startFreeDrive();
        else { pendingStart=2; if(overlay!=null) overlay.setEngineStatus("AGUARDE — TERMINANDO A CENA 3D...",false); }
    }
    @Override public void onCameraToggle() { if(engineReady&&surface!=null) surface.toggleCamera(); }
    @Override public void onGaragePreviewChanged(boolean e) { if(engineReady&&surface!=null) surface.setGaragePreview(e); }
    @Override public void onGarageShowcaseAssetChanged(int id) { if(engineReady&&surface!=null) surface.setGarageShowcaseAsset(id); }
    @Override public void onGraphicsQualityChanged(int q) {
        savedQuality=Math.max(0,Math.min(3,q));
        if(gamePreferences!=null) gamePreferences.edit().putInt("graphics_quality",savedQuality).apply();
        if(engineReady&&surface!=null) surface.setGraphicsQuality(savedQuality);
    }
    @Override public void onPauseChanged(boolean paused) {
        if(engineReady&&surface!=null) surface.setGamePaused(paused);
        if(paused&&engineReady&&surface!=null) surface.setInput(0,0,0,0);
    }
    @Override public void onExitRequested() { finish(); }
    @Override protected void onPause() {
        if(overlay!=null) overlay.pauseForLifecycle();
        if(surface!=null) { if(engineReady) { surface.setInput(0,0,0,0); surface.setGamePaused(true); } surface.onPause(); }
        super.onPause();
    }
    @Override protected void onResume() {
        super.onResume(); applyImmersiveMode();
        if(surface!=null) surface.onResume(); if(overlay!=null) overlay.resumeAfterLifecycle();
    }
    @Override protected void onDestroy() {
        mainHandler.removeCallbacksAndMessages(null); if(overlay!=null) overlay.dispose(); super.onDestroy();
    }
}
