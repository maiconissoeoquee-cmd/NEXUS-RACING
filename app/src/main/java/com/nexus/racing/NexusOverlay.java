package com.nexus.racing;

import android.content.Context;
import android.content.SharedPreferences;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.RectF;
import android.graphics.Typeface;
import android.view.MotionEvent;
import android.view.View;
import android.os.Handler;
import android.os.Looper;
import android.os.SystemClock;

final class NexusOverlay extends View {
    interface Listener {
        void onInput(float steering, float throttle, float brake, float handbrake);
        void onPlayerInput(float forward,float strafe,float lookDelta);
        void onExitVehicle();
        void onEnterVehicle();
        void onFireWeapon();
        void onReloadWeapon();
        void onMapSelected(int mapId);
        void onVehicleSelected(int vehicleId);
        void onRaceStart();
        void onFreeDriveStart();
        void onCameraToggle();
        void onPauseChanged(boolean paused);
        void onExitRequested();
        void onGaragePreviewChanged(boolean enabled);
        void onGarageShowcaseAssetChanged(int assetId);
        void onGraphicsQualityChanged(int quality);
    }

    private static final int HOME = 0;
    private static final int MAPS = 1;
    private static final int GARAGE = 2;
    private static final int DRIVE = 3;
    private static final int PAUSE = 4;
    private static final int FINISHED = 5;
    private static final int INTRO = 6;
    private static final int SETTINGS = 7;

    private static final String[] MAP_NAMES = {
        "CIDADE NEON", "COSTA DOURADA", "SERRA VELOZ"
    };
    private static final String[] MAP_SUBTITLES = {
        "Avenida urbana • noite e luzes", "Orla tropical • pôr do sol", "Rodovia de altitude • curvas"
    };
    private static final String[] CAR_NAMES = {
        "CENTENARIO LP-770", "V12 GOBLIN", "MUSCLE CLASSIC"
    };
    private static final String[] CAR_SPECS = {
        "SUPERCAR  •  MOTOR CENTRAL", "COUPÉ PERFORMANCE  •  TRAÇÃO ESPORTIVA",
        "STREET MUSCLE  •  TORQUE ELEVADO"
    };
    private static final String[] ARSENAL_NAMES = {
        "BREN MK II", "GEWEHR 43", "MP40"
    };
    private static final int[] CAR_TOP_SPEED_KMH = {259, 281, 238};
    private static final float[] CAR_ACCELERATION = {18.5f, 19.5f, 21.0f};
    private static final float[] CAR_GRIP = {1.03f, 1.10f, 0.99f};

    private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Handler handler = new Handler(Looper.getMainLooper());
    private final Listener listener;
    private int screen = INTRO;
    private float introAlpha = 1.0f;
    private final long introStartMs = SystemClock.uptimeMillis();
    private int selectedMap = 0;
    private int selectedVehicle = 0;
    private boolean garageArsenalMode = false;
    private int selectedArsenalAsset = 0;
    private int graphicsQuality = 3;
    private boolean engineReady = false;
    private String engineStatus = "PREPARANDO O MOTOR 3D";
    private static final String[] GRAPHICS_NAMES = {"BAIXO", "MÉDIO", "ALTO", "EXTREMO"};
    private static final String[] GRAPHICS_HINTS = {
        "Mais leve • melhor FPS", "Equilíbrio visual e desempenho",
        "Mais detalhes e nitidez", "Resolução máxima disponível"
    };
    private float speedKmh = 0.0f;
    private float driftAngle = 0.0f;
    private float gear = 1.0f;
    private boolean drifting = false;
    private float routeProgressMeters = 0.0f;
    private float routeLengthMeters = 5400.0f;
    private int completedLaps = 0;
    private int raceState = 0;
    private float countdownSeconds = 0.0f;
    private float raceElapsedSeconds = 0.0f;
    private float lastLapSeconds = 0.0f;
    private float bestLapSeconds = 0.0f;
    private float currentLapSeconds = 0.0f;
    private float bestRaceTime = 0.0f;
    private boolean raceResultSaved = false;
    private boolean raceStartPending = false;
    private int cameraStyle = 0;
    private boolean telemetryEnabled = true;
    private boolean telemetryRunning = false;
    private boolean onFoot=false;
    private float lastLookX=Float.NaN;
    private int weaponMagazine=30;
    private int weaponReserve=120;
    private int remainingTargets=6;

    private final Runnable introTick = new Runnable() {
        @Override public void run() {
            if (screen != INTRO) return;
            final long elapsed = SystemClock.uptimeMillis() - introStartMs;
            if (elapsed >= 2300L) {
                introAlpha = 0.0f;
                screen = HOME;
                invalidate();
                return;
            }
            introAlpha = elapsed <= 1400L ? 1.0f
                : 1.0f - (elapsed - 1400L) / 900.0f;
            invalidate();
            handler.postDelayed(this, 16L);
        }
    };

    private final Runnable telemetryTick = new Runnable() {
        @Override public void run() {
            if (!telemetryEnabled || !telemetryRunning) return;
            if (!engineReady) { handler.postDelayed(this, 100L); return; }
            float[] values = null;
            try {
                values = NativeRenderer.nativeGetTelemetry();
            } catch (UnsatisfiedLinkError ignored) {
                // The GL surface may still be starting during the first UI frame.
            }
            if (values != null && values.length >= 16) {
                if(values.length>=17) onFoot=values[16]>0.5f;
                if(values.length>=20) {
                    weaponMagazine=Math.max(0,Math.round(values[17]));
                    weaponReserve=Math.max(0,Math.round(values[18]));
                    remainingTargets=Math.max(0,Math.round(values[19]));
                }
                speedKmh = Math.max(0.0f, values[0]);
                driftAngle = values[1];
                gear = values[2];
                drifting = values[3] > 0.5f;
                routeProgressMeters = Math.max(0.0f, values[5]);
                routeLengthMeters = Math.max(1.0f, values[6]);
                int trackId = Math.max(0, Math.min(2, Math.round(values[7])));
                completedLaps = Math.max(0, Math.round(values[8]));
                raceState = Math.max(0, Math.min(4, Math.round(values[9])));
                countdownSeconds = Math.max(0.0f, values[10]);
                raceElapsedSeconds = Math.max(0.0f, values[11]);
                lastLapSeconds = Math.max(0.0f, values[12]);
                bestLapSeconds = Math.max(0.0f, values[13]);
                currentLapSeconds = Math.max(0.0f, values[14]);
                cameraStyle = Math.max(0, Math.min(2, Math.round(values[15])));
                if (raceStartPending && raceState != 3) raceStartPending=false;

                float totalDistance = completedLaps * routeLengthMeters + routeProgressMeters;
                SharedPreferences preferences = getContext().getSharedPreferences("nexus_racing", Context.MODE_PRIVATE);
                String distanceKey = "track_best_distance_" + trackId;
                String lapsKey = "track_best_laps_" + trackId;
                float savedDistance = preferences.getFloat(distanceKey, 0.0f);
                int savedLaps = preferences.getInt(lapsKey, 0);
                if (totalDistance > savedDistance + 10.0f || completedLaps > savedLaps) {
                    preferences.edit().putFloat(distanceKey, Math.max(savedDistance, totalDistance))
                        .putInt(lapsKey, Math.max(savedLaps, completedLaps)).apply();
                }

                if (raceState == 3 && !raceStartPending) {
                    if (screen == DRIVE) {
                        screen = FINISHED;
                        releaseControls();
                    }
                    if (!raceResultSaved) {
                        String raceKey = "track_best_race_time_" + trackId;
                        String lapKey = "track_best_lap_time_" + trackId;
                        float priorRace = preferences.getFloat(raceKey, 0.0f);
                        float priorLap = preferences.getFloat(lapKey, 0.0f);
                        bestRaceTime = priorRace;
                        if (raceElapsedSeconds > 0.0f &&
                            (priorRace <= 0.0f || raceElapsedSeconds < priorRace)) {
                            bestRaceTime = raceElapsedSeconds;
                            preferences.edit().putFloat(raceKey,bestRaceTime).apply();
                        }
                        if (bestLapSeconds > 0.0f &&
                            (priorLap <= 0.0f || bestLapSeconds < priorLap)) {
                            preferences.edit().putFloat(lapKey,bestLapSeconds).apply();
                        }
                        raceResultSaved = true;
                    }
                }
            }
            if (screen == DRIVE || screen == FINISHED) invalidate();
            handler.postDelayed(this, 100L);
        }
    };

    NexusOverlay(Context context, Listener listener) {
        super(context);
        this.listener = listener;
        SharedPreferences preferences = context.getSharedPreferences("nexus_racing", Context.MODE_PRIVATE);
        selectedMap = Math.max(0, Math.min(2, preferences.getInt("selected_region", 0)));
        selectedVehicle = Math.max(0, Math.min(2, preferences.getInt("selected_vehicle", 0)));
        graphicsQuality = Math.max(0, Math.min(3, preferences.getInt("graphics_quality", 3)));
        // Keep the overlay on Android's normal hardware-accelerated Canvas path.
        startTelemetry();
        handler.postDelayed(introTick, 16L);
    }

    private void startTelemetry() {
        if (!telemetryEnabled || telemetryRunning) return;
        telemetryRunning = true;
        handler.post(telemetryTick);
    }

    void setEngineStatus(String status, boolean ready) {
        engineStatus = status == null ? "INICIALIZANDO MOTOR 3D" : status;
        engineReady = ready;
        invalidate();
    }

    private void stopTelemetry() {
        telemetryRunning = false;
        handler.removeCallbacks(telemetryTick);
    }

    void dispose() {
        telemetryEnabled = false;
        stopTelemetry();
        handler.removeCallbacks(introTick);
        releaseControls();
    }

    void showHome() {
        screen = HOME;
        releaseControls();
        if (listener!=null) listener.onGaragePreviewChanged(false);
        invalidate();
    }

    void pauseForLifecycle() {
        stopTelemetry();
        if (screen == DRIVE) screen = PAUSE;
        releaseControls();
        if (listener != null) listener.onPauseChanged(true);
        invalidate();
    }

    void resumeAfterLifecycle() {
        startTelemetry();
        invalidate();
    }

    private float w() { return getWidth(); }
    private float h() { return getHeight(); }
    private float unit() { return Math.max(0.75f, Math.min(w() / 1000.0f, h() / 560.0f)); }

    private void fill(Paint p, int color) {
        p.setStyle(Paint.Style.FILL);
        p.setColor(color);
        p.setStrokeWidth(1.0f);
    }

    private void stroke(Paint p, int color, float width) {
        p.setStyle(Paint.Style.STROKE);
        p.setColor(color);
        p.setStrokeWidth(width);
    }

    private void text(Canvas c, String value, float x, float y, float size,
                      int color, boolean bold, Paint.Align align) {
        fill(paint, color);
        paint.setTextSize(size * unit());
        paint.setTextAlign(align);
        paint.setTypeface(bold ? Typeface.create("sans-serif", Typeface.BOLD)
                               : Typeface.create("sans-serif", Typeface.NORMAL));
        c.drawText(value, x, y, paint);
    }

    private void panel(Canvas c, RectF rect, int color, float radius) {
        fill(paint, color);
        c.drawRoundRect(rect, radius * unit(), radius * unit(), paint);
        stroke(paint, 0x667A91A9, 1.2f * unit());
        c.drawRoundRect(rect, radius * unit(), radius * unit(), paint);
    }

    private void button(Canvas c, RectF rect, String label, boolean primary) {
        int color = primary ? 0xFFB51F2B : 0xDD111923;
        fill(paint, color);
        c.drawRoundRect(rect, 14.0f * unit(), 14.0f * unit(), paint);
        stroke(paint, primary ? 0xFFFF6570 : 0x887F94A8, 1.4f * unit());
        c.drawRoundRect(rect, 14.0f * unit(), 14.0f * unit(), paint);
        paint.setTextAlign(Paint.Align.CENTER);
        paint.setTypeface(Typeface.create("sans-serif", Typeface.BOLD));
        paint.setTextSize(15.5f * unit());
        fill(paint, Color.WHITE);
        c.drawText(label, rect.centerX(), rect.centerY() + 5.5f * unit(), paint);
    }

    private RectF homeDriveRect() { return new RectF(w()*0.075f,h()*0.54f,w()*0.36f,h()*0.63f); }
    private RectF homeFreeDriveRect() { return new RectF(w()*0.075f,h()*0.64f,w()*0.36f,h()*0.73f); }
    private RectF homeMapRect() { return new RectF(w()*0.075f,h()*0.74f,w()*0.36f,h()*0.83f); }
    private RectF homeGarageRect() { return new RectF(w()*0.075f,h()*0.84f,w()*0.36f,h()*0.93f); }
    private RectF homeSettingsRect() { return new RectF(w()*0.79f,h()*0.075f,w()*0.94f,h()*0.17f); }
    private RectF graphicsOptionRect(int index) {
        int column=index%2, row=index/2;
        float left=w()*(0.16f+column*0.36f), top=h()*(0.34f+row*0.23f);
        return new RectF(left,top,left+w()*0.30f,top+h()*0.17f);
    }
    private RectF settingsApplyRect() { return new RectF(w()*0.69f,h()*0.83f,w()*0.93f,h()*0.93f); }
    private RectF mapCard(int index) {
        float left = w()*(0.065f + index*0.295f);
        return new RectF(left,h()*0.31f,left+w()*0.27f,h()*0.75f);
    }
    private RectF mapConfirmRect() { return new RectF(w()*0.69f,h()*0.83f,w()*0.93f,h()*0.93f); }
    private RectF backRect() { return new RectF(w()*0.065f,h()*0.83f,w()*0.25f,h()*0.93f); }
    private RectF carPrevRect() { return new RectF(w()*0.12f,h()*0.54f,w()*0.20f,h()*0.67f); }
    private RectF carNextRect() { return new RectF(w()*0.80f,h()*0.54f,w()*0.88f,h()*0.67f); }
    private RectF carConfirmRect() { return new RectF(w()*0.68f,h()*0.82f,w()*0.93f,h()*0.93f); }
    private RectF garageModeRect() { return new RectF(w()*0.68f,h()*0.14f,w()*0.93f,h()*0.235f); }
    private RectF pauseRect() { return new RectF(w()*0.91f,h()*0.055f,w()*0.975f,h()*0.15f); }
    private RectF cameraRect() { return new RectF(w()*0.82f,h()*0.055f,w()*0.895f,h()*0.15f); }
    private RectF vehicleModeRect() { return new RectF(w()*0.64f,h()*0.055f,w()*0.80f,h()*0.15f); }
    private RectF fireRect() { return new RectF(w()*0.82f,h()*0.70f,w()*0.975f,h()*0.88f); }
    private RectF reloadRect() { return new RectF(w()*0.62f,h()*0.73f,w()*0.79f,h()*0.87f); }
    private RectF resumeRect() { return new RectF(w()*0.38f,h()*0.55f,w()*0.62f,h()*0.66f); }
    private RectF returnHomeRect() { return new RectF(w()*0.38f,h()*0.70f,w()*0.62f,h()*0.81f); }
    private RectF finishRetryRect() { return new RectF(w()*0.34f,h()*0.77f,w()*0.66f,h()*0.85f); }
    private RectF finishHomeRect() { return new RectF(w()*0.34f,h()*0.87f,w()*0.66f,h()*0.95f); }

    @Override protected void onDraw(Canvas canvas) {
        super.onDraw(canvas);
        if (w() <= 0.0f || h() <= 0.0f) return;
        switch (screen) {
            case MAPS: drawMaps(canvas); break;
            case SETTINGS: drawSettings(canvas); break;
            case GARAGE: drawGarage(canvas); break;
            case DRIVE: drawDriveHud(canvas); break;
            case PAUSE: drawPause(canvas); break;
            case FINISHED: drawFinish(canvas); break;
            case INTRO: drawIntro(canvas); break;
            default: drawHome(canvas); break;
        }
    }

    private void drawLogoMark(Canvas c,float cx,float cy,float size,int alpha) {
        float half=size*0.5f; fill(paint,(alpha<<24)|0x003A1239);
        c.drawRoundRect(new RectF(cx-half,cy-half,cx+half,cy+half),size*0.27f,size*0.27f,paint);
        Path body=new Path(); body.moveTo(cx-size*0.43f,cy+size*0.04f); body.lineTo(cx-size*0.31f,cy-size*0.10f);
        body.lineTo(cx-size*0.02f,cy-size*0.23f); body.lineTo(cx+size*0.24f,cy-size*0.23f);
        body.lineTo(cx+size*0.43f,cy-size*0.07f); body.lineTo(cx+size*0.46f,cy+size*0.05f); body.close();
        fill(paint,(alpha<<24)|0x001F9ED0); c.drawPath(body,paint);
        Path glass=new Path(); glass.moveTo(cx-size*0.24f,cy-size*0.11f); glass.lineTo(cx-size*0.01f,cy-size*0.20f);
        glass.lineTo(cx+size*0.21f,cy-size*0.20f); glass.lineTo(cx+size*0.34f,cy-size*0.08f); glass.close();
        fill(paint,(alpha<<24)|0x000C1B2D); c.drawPath(glass,paint);
        float wy=cy+size*0.13f,wr=size*0.105f; fill(paint,(alpha<<24)|0x00070D17);
        c.drawCircle(cx-size*0.29f,wy,wr,paint); c.drawCircle(cx+size*0.29f,wy,wr,paint);
        stroke(paint,(alpha<<24)|0x0065E2F8,Math.max(1.5f,size*0.023f));
        c.drawCircle(cx-size*0.29f,wy,wr,paint); c.drawCircle(cx+size*0.29f,wy,wr,paint);
        stroke(paint,(alpha<<24)|0x0065E2F8,Math.max(1.5f,size*0.018f));
        c.drawLine(cx-size*0.34f,cy+size*0.36f,cx+size*0.34f,cy+size*0.36f,paint);
    }
    private void drawBrand(Canvas c,float x,float y,float size) {
        float mark=42.0f*unit(); drawLogoMark(c,x+mark*0.52f,y-size*0.22f*unit(),mark,255);
        float tx=x+mark*1.12f; text(c,"NEXUS",tx,y,size,0xFFF0F2F4,true,Paint.Align.LEFT);
        text(c,"RACING",tx+size*2.35f*unit(),y+size*0.78f*unit(),size*0.64f,0xFF39C9F2,true,Paint.Align.LEFT);
        stroke(paint,0xFF26AFCF,2.5f*unit()); c.drawLine(tx,y+size*0.18f*unit(),tx+size*3.1f*unit(),y+size*0.18f*unit(),paint);
    }
    private void drawIntro(Canvas c) {
        fill(paint,0xFF05070D); c.drawRect(0,0,w(),h(),paint);
        int alpha=Math.max(0,Math.min(255,Math.round(introAlpha*255.0f))); float cx=w()*0.5f,cy=h()*0.5f;
        drawLogoMark(c,cx,cy-55.0f*unit(),126.0f*unit(),alpha);
        text(c,"NEXUS",cx,cy+42.0f*unit(),32.0f,(alpha<<24)|0x00F1F4F7,true,Paint.Align.CENTER);
        text(c,"RACING",cx,cy+72.0f*unit(),19.0f,(alpha<<24)|0x0039C9F2,true,Paint.Align.CENTER);
        text(c,"DESENVOLVIDO POR MAICON",cx,cy+103.0f*unit(),11.0f,(alpha<<24)|0x00AAB7C8,false,Paint.Align.CENTER);
        RectF bar=new RectF(cx-88.0f*unit(),cy+124.0f*unit(),cx+88.0f*unit(),cy+128.0f*unit());
        fill(paint,(alpha<<24)|0x00202A39); c.drawRoundRect(bar,3.0f*unit(),3.0f*unit(),paint);
        float pulse=0.22f+0.48f*(0.5f+0.5f*(float)Math.sin(SystemClock.uptimeMillis()/260.0));
        fill(paint,(alpha<<24)|0x0039C9F2); c.drawRoundRect(new RectF(bar.left,bar.top,bar.left+bar.width()*pulse,bar.bottom),3.0f*unit(),3.0f*unit(),paint);
        text(c,engineStatus,cx,cy+153.0f*unit(),10.0f,(alpha<<24)|0x00AAB7C8,false,Paint.Align.CENTER);
    }

    private void drawHome(Canvas c) {
        fill(paint,0xC900070F);
        c.drawRect(0,0,w(),h(),paint);
        drawBrand(c,w()*0.075f,h()*0.20f,44.0f);
        text(c,"DIRIJA A SUA HISTÓRIA",w()*0.075f,h()*0.42f,23.0f,
             0xFFE2E8EF,true,Paint.Align.LEFT);
        text(c,"CORRIDAS  •  DRIFT  •  3 PISTAS",w()*0.075f,h()*0.48f,12.0f,
             0xFFB7C2CE,false,Paint.Align.LEFT);
        button(c,homeDriveRect(),"CORRIDA  •  3 VOLTAS",true);
        button(c,homeFreeDriveRect(),"TREINO LIVRE",false);
        button(c,homeMapRect(),"ESCOLHER MAPA",false);
        button(c,homeGarageRect(),"GARAGEM  •  " + CAR_NAMES[selectedVehicle],false);
        button(c,homeSettingsRect(),"GRÁFICOS  •  " + GRAPHICS_NAMES[graphicsQuality],false);

        text(c,engineStatus,w()*0.075f,h()*0.93f,10.0f,engineReady?0xFF39C9F2:0xFFFF6872,false,Paint.Align.LEFT);
        // Stylized vector car and tachometer echo the supplied black/red racing artwork.
        drawHeroCar(c,w()*0.68f,h()*0.58f,1.0f);
        stroke(paint,0x88FF2836,3.0f*unit());
        c.drawArc(new RectF(w()*0.57f,h()*0.12f,w()*0.91f,h()*0.66f),205,130,false,paint);
        text(c,""+MAP_NAMES[selectedMap],w()*0.93f,h()*0.90f,12.0f,
             0xFFE2E8EF,true,Paint.Align.RIGHT);
    }

    private void drawHeroCar(Canvas c, float cx, float cy, float scale) {
        float s=unit()*scale;
        Path body=new Path();
        if (selectedVehicle == 0) {
            // Low, pointed supercar nose and tapered rear haunches.
            body.moveTo(cx-220*s,cy+28*s);
            body.lineTo(cx-196*s,cy-2*s);
            body.lineTo(cx-116*s,cy-38*s);
            body.lineTo(cx-46*s,cy-80*s);
            body.lineTo(cx+88*s,cy-76*s);
            body.lineTo(cx+160*s,cy-30*s);
            body.lineTo(cx+211*s,cy-1*s);
            body.lineTo(cx+225*s,cy+34*s);
            body.lineTo(cx+205*s,cy+62*s);
            body.lineTo(cx-210*s,cy+62*s);
        } else if (selectedVehicle == 1) {
            // Wider coupe cabin and short, muscular rear deck.
            body.moveTo(cx-220*s,cy+30*s);
            body.lineTo(cx-204*s,cy-6*s);
            body.lineTo(cx-142*s,cy-38*s);
            body.lineTo(cx-70*s,cy-72*s);
            body.lineTo(cx+66*s,cy-78*s);
            body.lineTo(cx+142*s,cy-42*s);
            body.lineTo(cx+205*s,cy-8*s);
            body.lineTo(cx+225*s,cy+33*s);
            body.lineTo(cx+207*s,cy+63*s);
            body.lineTo(cx-211*s,cy+63*s);
        } else {
            // Boxier roof and long hood for the classic muscle profile.
            body.moveTo(cx-220*s,cy+30*s);
            body.lineTo(cx-210*s,cy-8*s);
            body.lineTo(cx-125*s,cy-34*s);
            body.lineTo(cx-76*s,cy-72*s);
            body.lineTo(cx+55*s,cy-72*s);
            body.lineTo(cx+105*s,cy-39*s);
            body.lineTo(cx+185*s,cy-28*s);
            body.lineTo(cx+222*s,cy+18*s);
            body.lineTo(cx+210*s,cy+63*s);
            body.lineTo(cx-211*s,cy+63*s);
        }
        body.close();
        int bodyColor=new int[]{0xFF171D24,0xFFB51F2B,0xFFB8C1CB}[selectedVehicle];
        fill(paint,bodyColor);
        c.drawPath(body,paint);
        stroke(paint,0xFF77818D,2.2f*s);
        c.drawPath(body,paint);
        Path glass=new Path();
        if (selectedVehicle == 0) {
            glass.moveTo(cx-92*s,cy-48*s);
            glass.lineTo(cx-36*s,cy-75*s);
            glass.lineTo(cx+78*s,cy-72*s);
            glass.lineTo(cx+125*s,cy-36*s);
        } else if (selectedVehicle == 1) {
            glass.moveTo(cx-112*s,cy-42*s);
            glass.lineTo(cx-62*s,cy-68*s);
            glass.lineTo(cx+58*s,cy-72*s);
            glass.lineTo(cx+112*s,cy-43*s);
        } else {
            glass.moveTo(cx-76*s,cy-39*s);
            glass.lineTo(cx-48*s,cy-65*s);
            glass.lineTo(cx+48*s,cy-65*s);
            glass.lineTo(cx+84*s,cy-38*s);
        }
        glass.close();
        fill(paint,0xFF172B3B);
        c.drawPath(glass,paint);
        stroke(paint,0xFF526779,1.4f*s);
        c.drawPath(glass,paint);
        for (int side=-1;side<=1;side+=2) {
            fill(paint,0xFF050609);
            c.drawCircle(cx+side*142*s,cy+56*s,39*s,paint);
            stroke(paint,0xFF75818C,4*s);
            c.drawCircle(cx+side*142*s,cy+56*s,23*s,paint);
        }
        stroke(paint,0xFFFF313A,5*s);
        c.drawLine(cx+125*s,cy+18*s,cx+203*s,cy+18*s,paint);
    }

    private void drawMaps(Canvas c) {
        fill(paint,0xE600070F);
        c.drawRect(0,0,w(),h(),paint);
        drawBrand(c,w()*0.065f,h()*0.16f,31.0f);
        text(c,"ESCOLHA A SUA REGIÃO",w()*0.065f,h()*0.255f,18.0f,
             0xFFF0F3F7,true,Paint.Align.LEFT);
        for (int i=0;i<3;i++) {
            RectF rect=mapCard(i);
            panel(c,rect,selectedMap==i?0xEE202B39:0xDD101923,15.0f);
            stroke(paint,selectedMap==i?0xFFFF3542:0x557F91A4,selectedMap==i?3.0f*unit():1.2f*unit());
            c.drawRoundRect(rect,15*unit(),15*unit(),paint);
            drawMapThumbnail(c,rect,i);
            text(c,MAP_NAMES[i],rect.left+18*unit(),rect.bottom-54*unit(),14.5f,
                 0xFFF5F7FA,true,Paint.Align.LEFT);
            text(c,MAP_SUBTITLES[i],rect.left+18*unit(),rect.bottom-28*unit(),9.6f,
                 0xFFBAC6D1,false,Paint.Align.LEFT);
            SharedPreferences preferences = getContext().getSharedPreferences("nexus_racing", Context.MODE_PRIVATE);
            float bestDistance = preferences.getFloat("track_best_distance_" + i, 0.0f);
            text(c,String.format(java.util.Locale.US,"PROGRESSO SALVO  %.1f KM",bestDistance/1000.0f),
                 rect.left+18*unit(),rect.bottom-9*unit(),8.0f,0xFFFF9299,true,Paint.Align.LEFT);
        }
        button(c,backRect(),"VOLTAR",false);
        button(c,mapConfirmRect(),"CONFIRMAR MAPA",true);
    }

    private void drawSettings(Canvas c) {
        fill(paint,0xE900070F);
        c.drawRect(0,0,w(),h(),paint);
        drawBrand(c,w()*0.065f,h()*0.16f,31.0f);
        text(c,"CONFIGURAÇÃO GRÁFICA",w()*0.065f,h()*0.255f,18.0f,
             0xFFF0F3F7,true,Paint.Align.LEFT);
        text(c,"Escolha o equilíbrio entre qualidade e desempenho.",
             w()*0.065f,h()*0.29f,9.5f,0xFFB7C2CE,false,Paint.Align.LEFT);
        for (int i=0;i<4;i++) {
            RectF r=graphicsOptionRect(i);
            boolean active=graphicsQuality==i;
            panel(c,r,active?0xEE263342:0xDD101923,13.0f);
            stroke(paint,active?0xFFFF4652:0x667F91A4,active?2.6f*unit():1.1f*unit());
            c.drawRoundRect(r,13.0f*unit(),13.0f*unit(),paint);
            text(c,GRAPHICS_NAMES[i],r.centerX(),r.top+r.height()*0.43f,15.0f,
                 active?0xFFFF6972:0xFFF0F3F7,true,Paint.Align.CENTER);
            text(c,GRAPHICS_HINTS[i],r.centerX(),r.top+r.height()*0.70f,8.2f,
                 0xFFB8C4D0,false,Paint.Align.CENTER);
        }
        String resolution=graphicsQuality==0?"Renderização reduzida • efeitos leves":
            graphicsQuality==1?"Renderização balanceada":
            graphicsQuality==2?"Renderização alta":
            "Renderização na resolução nativa";
        text(c,resolution,w()*0.50f,h()*0.80f,9.0f,0xFFFFA0A5,true,Paint.Align.CENTER);
        button(c,backRect(),"VOLTAR",false);
        button(c,settingsApplyRect(),"APLICAR",true);
    }

    private void drawMapThumbnail(Canvas c, RectF r, int map) {
        RectF image=new RectF(r.left+2*unit(),r.top+2*unit(),r.right-2*unit(),r.top+r.height()*0.64f);
        int sky=map==0?0xFF09182C:(map==1?0xFFFFA56C:0xFF8EADBD);
        fill(paint,sky);
        c.drawRoundRect(image,12*unit(),12*unit(),paint);
        if (map==0) {
            for (int i=0;i<9;i++) {
                float bw=image.width()*(0.045f+(i%3)*0.012f);
                float x=image.left+image.width()*(0.04f+i*0.105f);
                float bh=image.height()*(0.25f+(i%4)*0.13f);
                fill(paint,0xFF172A42);
                c.drawRect(x,image.bottom-bh,x+bw,image.bottom,paint);
                fill(paint,0xFFFF3442);
                c.drawRect(x+bw*0.25f,image.bottom-bh*0.7f,x+bw*0.40f,image.bottom-bh*0.55f,paint);
            }
        } else if (map==1) {
            fill(paint,0xFF28788D);
            c.drawRect(image.left,image.top+image.height()*0.58f,image.right,image.bottom,paint);
            fill(paint,0xFFE6BE83);
            c.drawRect(image.left,image.top+image.height()*0.52f,image.right,image.top+image.height()*0.62f,paint);
            for (int i=0;i<5;i++) {
                float x=image.left+image.width()*(0.1f+i*0.19f);
                stroke(paint,0xFF193E32,2.5f*unit());
                c.drawLine(x,image.top+image.height()*0.42f,x,image.top+image.height()*0.20f,paint);
            }
        } else {
            fill(paint,0xFF47634C);
            Path mountain=new Path();
            mountain.moveTo(image.left,image.bottom);
            mountain.lineTo(image.left+image.width()*0.27f,image.top+image.height()*0.18f);
            mountain.lineTo(image.left+image.width()*0.53f,image.bottom);
            mountain.lineTo(image.left+image.width()*0.74f,image.top+image.height()*0.08f);
            mountain.lineTo(image.right,image.bottom);
            mountain.close();
            c.drawPath(mountain,paint);
        }
        stroke(paint,0xFFFF3B46,3.5f*unit());
        c.drawLine(image.centerX(),image.bottom,image.centerX(),image.top+image.height()*0.56f,paint);
    }

    private void drawGarage(Canvas c) {
        fill(paint,0x7600070F);
        c.drawRect(0,0,w(),h(),paint);
        drawBrand(c,w()*0.065f,h()*0.16f,31.0f);
        text(c,garageArsenalMode?"ARSENAL VISUAL 3D":"GARAGEM 3D NEXUS",w()*0.065f,h()*0.255f,18.0f,
             0xFFF1F3F5,true,Paint.Align.LEFT);
        button(c,garageModeRect(),garageArsenalMode?"VER CARROS":"ABRIR ARSENAL",garageArsenalMode);
        RectF vehiclePanel=new RectF(w()*0.22f,h()*0.30f,w()*0.78f,h()*0.82f);
        panel(c,vehiclePanel,0x55202D3A,18.0f);
        text(c,garageArsenalMode?"MODELO 3D  •  COLEÇÃO ESTÁTICA":"VISTA 3D  •  GIRO AUTOMÁTICO",
             w()*0.50f,h()*0.36f,9.0f,0xFFDCE4EC,true,Paint.Align.CENTER);
        String showcaseName=garageArsenalMode?ARSENAL_NAMES[selectedArsenalAsset]:CAR_NAMES[selectedVehicle];
        text(c,showcaseName,w()*0.50f,h()*0.65f,22.0f,0xFFF4F6F8,true,Paint.Align.CENTER);
        if (garageArsenalMode) {
            text(c,"MODELO GLB ORIGINAL  •  APENAS EXPOSIÇÃO VISUAL",
                 w()*0.50f,h()*0.695f,8.5f,0xFFAFBBC7,false,Paint.Align.CENTER);
            text(c,"MALHAS E PEÇAS DO MODELO PRESERVADAS",
                 w()*0.50f,h()*0.725f,8.0f,0xFFFFA0A5,true,Paint.Align.CENTER);
        } else {
            text(c,CAR_SPECS[selectedVehicle],w()*0.50f,h()*0.695f,10.0f,
                 0xFFAFBBC7,false,Paint.Align.CENTER);
            drawGarageStat(c,"VEL. MÁX.",CAR_TOP_SPEED_KMH[selectedVehicle]+" km/h",
                CAR_TOP_SPEED_KMH[selectedVehicle]/300.0f,w()*0.28f,h()*0.75f,w()*0.14f);
            drawGarageStat(c,"ACELERAÇÃO",String.format(java.util.Locale.US,"%.1f",CAR_ACCELERATION[selectedVehicle]),
                CAR_ACCELERATION[selectedVehicle]/24.0f,w()*0.43f,h()*0.75f,w()*0.14f);
            drawGarageStat(c,"ADERÊNCIA",String.format(java.util.Locale.US,"%.2f",CAR_GRIP[selectedVehicle]),
                CAR_GRIP[selectedVehicle]/1.2f,w()*0.58f,h()*0.75f,w()*0.14f);
        }
        button(c,carPrevRect(),"‹",false);
        button(c,carNextRect(),"›",false);
        button(c,backRect(),"VOLTAR",false);
        button(c,carConfirmRect(),garageArsenalMode?"FECHAR EXPOSIÇÃO":"USAR ESTE CARRO",true);
    }

    private void drawGarageStat(Canvas c,String label,String value,float fraction,
                                float left,float top,float width) {
        text(c,label,left,top,7.7f,0xFFB7C4D0,true,Paint.Align.LEFT);
        text(c,value,left+width,top,9.5f,0xFFF3F5F7,true,Paint.Align.RIGHT);
        RectF bar=new RectF(left,top+5.5f*unit(),left+width,top+10.5f*unit());
        fill(paint,0xFF35414E);
        c.drawRoundRect(bar,3*unit(),3*unit(),paint);
        fill(paint,0xFFFF3945);
        c.drawRoundRect(new RectF(bar.left,bar.top,
            bar.left+bar.width()*Math.max(0.0f,Math.min(1.0f,fraction)),bar.bottom),
            3*unit(),3*unit(),paint);
    }

    private void drawDriveHud(Canvas c) {
        if(onFoot){drawOnFootHud(c);return;}
        // Thin translucent bars keep the driving view visible.
        panel(c,new RectF(w()*0.025f,h()*0.035f,w()*0.32f,h()*0.235f),0xAA090F18,12.0f);
        text(c,"NEXUS RACING",w()*0.045f,h()*0.09f,13.0f,0xFFF5F6F7,true,Paint.Align.LEFT);
        text(c,MAP_NAMES[selectedMap]+"  /  "+CAR_NAMES[selectedVehicle],w()*0.045f,h()*0.135f,
             9.0f,0xFFC2CDD8,false,Paint.Align.LEFT);
        float routeFraction = Math.max(0.0f,Math.min(1.0f,routeProgressMeters/routeLengthMeters));
        String lapLabel=raceState==4
            ? String.format(java.util.Locale.US,"TREINO  •  VOLTA %d",completedLaps+1)
            : String.format(java.util.Locale.US,"VOLTA %d/3  •  %.0f%%",completedLaps+1,routeFraction*100.0f);
        text(c,lapLabel,w()*0.045f,h()*0.176f,8.0f,0xFFFFA0A5,true,Paint.Align.LEFT);
        text(c,"TEMPO  "+formatTime(raceElapsedSeconds),w()*0.045f,h()*0.204f,8.2f,
             0xFFE5EBF1,true,Paint.Align.LEFT);
        fill(paint,0x665B6877);
        RectF routeBar = new RectF(w()*0.045f,h()*0.218f,w()*0.295f,h()*0.224f);
        c.drawRoundRect(routeBar,3*unit(),3*unit(),paint);
        fill(paint,0xFFFF3542);
        c.drawRoundRect(new RectF(routeBar.left,routeBar.top,
            routeBar.left+routeBar.width()*routeFraction,routeBar.bottom),3*unit(),3*unit(),paint);
        if(raceState==4) button(c,vehicleModeRect(),"SAIR",false);
        button(c,cameraRect(),"CAM "+(cameraStyle+1)+"/3",false);
        button(c,pauseRect(),"Ⅱ",false);
        drawMiniMap(c);
        drawSpeedometer(c);
        drawControl(c,w()*0.105f,h()*0.83f,44.0f,"◀",false);
        drawControl(c,w()*0.205f,h()*0.83f,44.0f,"▶",false);
        drawControl(c,w()*0.68f,h()*0.86f,38.0f,"DRIFT",false);
        drawControl(c,w()*0.79f,h()*0.74f,42.0f,"FREIO",false);
        drawControl(c,w()*0.91f,h()*0.74f,49.0f,"ACEL.",true);
        if (drifting) {
            RectF driftRect=new RectF(w()*0.66f,h()*0.18f,w()*0.88f,h()*0.30f);
            panel(c,driftRect,0xD8A91620,9.0f);
            text(c,"DRIFT",driftRect.centerX(),driftRect.top+23*unit(),12.5f,
                 Color.WHITE,true,Paint.Align.CENTER);
            text(c,String.format(java.util.Locale.US,"%.0f°",Math.abs(driftAngle)),
                 driftRect.centerX(),driftRect.bottom-10*unit(),15.0f,0xFFFFE1E3,true,Paint.Align.CENTER);
        }
        if (cameraStyle==2) drawCockpitDashboard(c);
        if (raceState==1) {
            int count=Math.max(1,(int)Math.ceil(countdownSeconds));
            RectF countdownPanel=new RectF(w()*0.40f,h()*0.30f,w()*0.60f,h()*0.61f);
            panel(c,countdownPanel,0xD80A111A,16.0f);
            text(c,"PREPARE-SE",countdownPanel.centerX(),countdownPanel.top+35*unit(),
                11.0f,0xFFE8EDF2,true,Paint.Align.CENTER);
            text(c,String.valueOf(count),countdownPanel.centerX(),countdownPanel.centerY()+30*unit(),
                52.0f,0xFFFF424C,true,Paint.Align.CENTER);
        }
    }

    private void drawOnFootHud(Canvas c) {
        panel(c,new RectF(w()*0.025f,h()*0.035f,w()*0.35f,h()*0.20f),0xAA090F18,12.0f);
        text(c,"NEXUS RACING",w()*0.045f,h()*0.09f,13.0f,0xFFF5F6F7,true,Paint.Align.LEFT);
        text(c,"EXPLORAÇÃO A PÉ  •  "+MAP_NAMES[selectedMap],w()*0.045f,h()*0.145f,9.0f,0xFFC2CDD8,false,Paint.Align.LEFT);
        text(c,"RIFLE • MUNIÇÃO "+weaponMagazine+"/"+weaponReserve+" • ALVOS "+remainingTargets,
             w()*0.045f,h()*0.18f,8.0f,0xFFE4C99A,true,Paint.Align.LEFT);
        button(c,vehicleModeRect(),"ENTRAR",true); button(c,cameraRect(),"CÂMERA",false); button(c,pauseRect(),"Ⅱ",false);
        button(c,fireRect(),"ATIRAR",true); button(c,reloadRect(),"RECARREGAR",false);
        drawControl(c,w()*0.16f,h()*0.80f,58.0f,"ANDAR",false);
        stroke(paint,0xCCFFFFFF,2.0f*unit());
        float cx=w()*0.5f, cy=h()*0.48f, arm=8.0f*unit(), space=3.0f*unit();
        c.drawLine(cx-arm-space,cy,cx-space,cy,paint);
        c.drawLine(cx+space,cy,cx+arm+space,cy,paint);
        c.drawLine(cx,cy-arm-space,cx,cy-space,paint);
        c.drawLine(cx,cy+space,cx,cy+arm+space,paint);
    }

    private void drawCockpitDashboard(Canvas c) {
        fill(paint,0xE500060B);
        Path dash=new Path();
        dash.moveTo(0,h()); dash.lineTo(0,h()*0.89f); dash.quadTo(w()*0.5f,h()*0.80f,w(),h()*0.89f);
        dash.lineTo(w(),h()); dash.close();
        c.drawPath(dash,paint);
        text(c,"NEXUS",w()*0.5f,h()*0.96f,11.0f,0xFFDBE1E7,true,Paint.Align.CENTER);
    }

    private void drawMiniMap(Canvas c) {
        RectF r=new RectF(w()*0.035f,h()*0.20f,w()*0.17f,h()*0.43f);
        panel(c,r,0xB809111B,10.0f);
        stroke(paint,0xFF77899B,5.0f*unit());
        Path road=new Path();
        if (selectedMap == 1) {
            road.moveTo(r.centerX()-r.width()*0.18f,r.bottom-12*unit());
            road.cubicTo(r.right-r.width()*0.06f,r.bottom-r.height()*0.34f,
                         r.left+r.width()*0.10f,r.top+r.height()*0.48f,
                         r.centerX()+r.width()*0.12f,r.top+12*unit());
        } else if (selectedMap == 2) {
            road.moveTo(r.centerX(),r.bottom-12*unit());
            road.cubicTo(r.right-r.width()*0.04f,r.bottom-r.height()*0.28f,
                         r.left+r.width()*0.02f,r.bottom-r.height()*0.58f,
                         r.centerX()+r.width()*0.16f,r.centerY());
            road.cubicTo(r.right-r.width()*0.02f,r.top+r.height()*0.28f,
                         r.left+r.width()*0.04f,r.top+r.height()*0.22f,
                         r.centerX()-r.width()*0.12f,r.top+12*unit());
        } else {
            road.moveTo(r.centerX(),r.bottom-12*unit());
            road.cubicTo(r.left+8*unit(),r.bottom-r.height()*0.34f,
                         r.right-8*unit(),r.top+r.height()*0.38f,
                         r.centerX(),r.top+12*unit());
        }
        c.drawPath(road,paint);
        fill(paint,0xFFFF3542);
        c.drawCircle(r.centerX(),r.centerY(),5.0f*unit(),paint);
        text(c,"MAPA",r.centerX(),r.bottom+15*unit(),8.0f,0xFFE5EAF0,true,Paint.Align.CENTER);
    }

    private void drawSpeedometer(Canvas c) {
        float cx=w()*0.86f, cy=h()*0.42f, radius=h()*0.135f;
        RectF dial=new RectF(cx-radius,cy-radius,cx+radius,cy+radius);
        fill(paint,0xD9081019);
        c.drawCircle(cx,cy,radius+8*unit(),paint);
        stroke(paint,0xFF728294,4.0f*unit());
        c.drawArc(dial,135.0f,270.0f,false,paint);
        stroke(paint,0xFFE22A38,5.0f*unit());
        c.drawArc(dial,135.0f,Math.min(270.0f,speedKmh/280.0f*270.0f),false,paint);
        for (int i=0;i<=6;i++) {
            double angle=Math.toRadians(135.0+i*45.0);
            float x1=cx+(float)Math.cos(angle)*(radius-3*unit());
            float y1=cy+(float)Math.sin(angle)*(radius-3*unit());
            float x2=cx+(float)Math.cos(angle)*(radius-13*unit());
            float y2=cy+(float)Math.sin(angle)*(radius-13*unit());
            stroke(paint,0xFFDCE3EA,1.6f*unit());
            c.drawLine(x1,y1,x2,y2,paint);
        }
        float speedFraction=Math.min(1.0f,speedKmh/280.0f);
        double needleAngle=Math.toRadians(135.0+270.0*speedFraction);
        stroke(paint,0xFFFF3542,3.0f*unit());
        c.drawLine(cx,cy,cx+(float)Math.cos(needleAngle)*(radius-18*unit()),
                   cy+(float)Math.sin(needleAngle)*(radius-18*unit()),paint);
        fill(paint,0xFFFF3542);
        c.drawCircle(cx,cy,5.0f*unit(),paint);
        text(c,String.format(java.util.Locale.US,"%.0f",speedKmh),cx,cy+13*unit(),25.0f,
             0xFFF7F8FA,true,Paint.Align.CENTER);
        text(c,"KM/H",cx,cy+29*unit(),8.5f,0xFFACB8C5,true,Paint.Align.CENTER);
        text(c,"G"+(int)gear,cx,cy+radius+23*unit(),11.0f,0xFFFF505A,true,Paint.Align.CENTER);
    }

    private void drawControl(Canvas c,float cx,float cy,float radius,String label,boolean primary) {
        fill(paint,primary?0xCCB51F2B:0xAA111923);
        c.drawCircle(cx,cy,radius*unit(),paint);
        stroke(paint,primary?0xFFFF6972:0xAA9AAABB,2.0f*unit());
        c.drawCircle(cx,cy,radius*unit(),paint);
        paint.setTextAlign(Paint.Align.CENTER);
        paint.setTypeface(Typeface.create("sans-serif",Typeface.BOLD));
        paint.setTextSize((label.length()>4?10.0f:15.0f)*unit());
        fill(paint,Color.WHITE);
        c.drawText(label,cx,cy+5.0f*unit(),paint);
    }

    private String formatTime(float seconds) {
        if (Float.isNaN(seconds) || Float.isInfinite(seconds) || seconds < 0.0f) seconds=0.0f;
        int minutes=(int)(seconds/60.0f);
        float remainder=seconds-minutes*60.0f;
        return String.format(java.util.Locale.US,"%02d:%05.2f",minutes,remainder);
    }

    private void drawFinish(Canvas c) {
        drawDriveHud(c);
        fill(paint,0xC9000409);
        c.drawRect(0,0,w(),h(),paint);
        RectF result=new RectF(w()*0.27f,h()*0.08f,w()*0.73f,h()*0.97f);
        panel(c,result,0xF0141E29,18.0f);
        drawBrand(c,w()*0.405f,h()*0.25f,24.0f);
        text(c,"CORRIDA CONCLUÍDA",w()*0.50f,h()*0.38f,18.0f,
            0xFFF3F5F7,true,Paint.Align.CENTER);
        text(c,"3 VOLTAS COMPLETADAS",w()*0.50f,h()*0.44f,10.0f,
            0xFFB8C4D0,false,Paint.Align.CENTER);
        text(c,"TEMPO TOTAL",w()*0.50f,h()*0.51f,9.0f,
            0xFFB8C4D0,true,Paint.Align.CENTER);
        text(c,formatTime(raceElapsedSeconds),w()*0.50f,h()*0.57f,22.0f,
            0xFFFF5963,true,Paint.Align.CENTER);
        text(c,"MELHOR VOLTA  "+formatTime(bestLapSeconds),
            w()*0.50f,h()*0.65f,10.0f,0xFFE6EBF0,true,Paint.Align.CENTER);
        float savedBest=getContext().getSharedPreferences("nexus_racing",Context.MODE_PRIVATE)
            .getFloat("track_best_race_time_"+selectedMap,0.0f);
        String bestText=savedBest>0.0f?"RECORDE  "+formatTime(savedBest):"PRIMEIRO RESULTADO";
        text(c,bestText,w()*0.50f,h()*0.70f,8.5f,0xFFB8C4D0,false,Paint.Align.CENTER);
        button(c,finishRetryRect(),"CORRER NOVAMENTE",true);
        button(c,finishHomeRect(),"VOLTAR AO MENU",false);
    }

    private void drawPause(Canvas c) {
        drawDriveHud(c);
        fill(paint,0xB800050A);
        c.drawRect(0,0,w(),h(),paint);
        panel(c,new RectF(w()*0.32f,h()*0.22f,w()*0.68f,h()*0.87f),0xF0141E29,18.0f);
        drawBrand(c,w()*0.405f,h()*0.37f,25.0f);
        text(c,"JOGO PAUSADO",w()*0.5f,h()*0.47f,15.0f,0xFFF1F3F6,true,Paint.Align.CENTER);
        button(c,resumeRect(),"CONTINUAR",true);
        button(c,returnHomeRect(),"VOLTAR AO MENU",false);
    }

    private void releaseControls() {
        if(listener!=null){listener.onInput(0.0f,0.0f,0.0f,0.0f);listener.onPlayerInput(0.0f,0.0f,0.0f);}
    }

    private boolean inside(RectF rect,float x,float y) { return rect.contains(x,y); }

    private void handleMenuTap(float x,float y) {
        if (screen==HOME) {
            if (inside(homeDriveRect(),x,y)) {
                screen=DRIVE;
                raceResultSaved=false;
                raceStartPending=true;
                raceState=1;
                countdownSeconds=3.0f;
                raceElapsedSeconds=0.0f;
                completedLaps=0;
                listener.onRaceStart();
                listener.onInput(0,0,0,0);
            } else if (inside(homeFreeDriveRect(),x,y)) {
                screen=DRIVE;
                raceResultSaved=true;
                raceStartPending=true;
                raceState=4;
                raceElapsedSeconds=0.0f;
                completedLaps=0;
                listener.onFreeDriveStart();
                listener.onInput(0,0,0,0);
            } else if (inside(homeMapRect(),x,y)) {
                screen=MAPS;
            } else if (inside(homeGarageRect(),x,y)) {
                screen=GARAGE;
                garageArsenalMode=false;
                listener.onGarageShowcaseAssetChanged(-1);
                listener.onGaragePreviewChanged(true);
            } else if (inside(homeSettingsRect(),x,y)) {
                screen=SETTINGS;
            }
        } else if (screen==SETTINGS) {
            if (inside(backRect(),x,y) || inside(settingsApplyRect(),x,y)) {
                SharedPreferences preferences=getContext().getSharedPreferences(
                    "nexus_racing",Context.MODE_PRIVATE);
                preferences.edit().putInt("graphics_quality",graphicsQuality).apply();
                listener.onGraphicsQualityChanged(graphicsQuality);
                screen=HOME;
            } else {
                for (int i=0;i<4;i++) {
                    if (inside(graphicsOptionRect(i),x,y)) {
                        graphicsQuality=i;
                        SharedPreferences preferences=getContext().getSharedPreferences(
                            "nexus_racing",Context.MODE_PRIVATE);
                        preferences.edit().putInt("graphics_quality",graphicsQuality).apply();
                        listener.onGraphicsQualityChanged(graphicsQuality);
                        break;
                    }
                }
            }
        } else if (screen==MAPS) {
            if (inside(backRect(),x,y)) screen=HOME;
            else if (inside(mapConfirmRect(),x,y)) {
                listener.onMapSelected(selectedMap);
                screen=HOME;
            } else {
                for (int i=0;i<3;i++) if (inside(mapCard(i),x,y)) selectedMap=i;
            }
        } else if (screen==GARAGE) {
            if (inside(backRect(),x,y)) {
                garageArsenalMode=false;
                listener.onGarageShowcaseAssetChanged(-1);
                listener.onGaragePreviewChanged(false);
                screen=HOME;
            } else if (inside(garageModeRect(),x,y)) {
                garageArsenalMode=!garageArsenalMode;
                listener.onGarageShowcaseAssetChanged(garageArsenalMode?selectedArsenalAsset:-1);
            } else if (inside(carConfirmRect(),x,y)) {
                if (garageArsenalMode) {
                    garageArsenalMode=false;
                    listener.onGarageShowcaseAssetChanged(-1);
                } else {
                    listener.onVehicleSelected(selectedVehicle);
                    listener.onGaragePreviewChanged(false);
                    screen=HOME;
                }
            } else if (inside(carPrevRect(),x,y)) {
                if (garageArsenalMode) {
                    selectedArsenalAsset=(selectedArsenalAsset+ARSENAL_NAMES.length-1)%ARSENAL_NAMES.length;
                    listener.onGarageShowcaseAssetChanged(selectedArsenalAsset);
                } else {
                    selectedVehicle=(selectedVehicle+2)%3;
                    listener.onVehicleSelected(selectedVehicle);
                }
            } else if (inside(carNextRect(),x,y)) {
                if (garageArsenalMode) {
                    selectedArsenalAsset=(selectedArsenalAsset+1)%ARSENAL_NAMES.length;
                    listener.onGarageShowcaseAssetChanged(selectedArsenalAsset);
                } else {
                    selectedVehicle=(selectedVehicle+1)%3;
                    listener.onVehicleSelected(selectedVehicle);
                }
            }
        } else if (screen==PAUSE) {
            if (inside(resumeRect(),x,y)) {
                screen=DRIVE;
                listener.onPauseChanged(false);
            } else if (inside(returnHomeRect(),x,y)) {
                listener.onPauseChanged(true);
                screen=HOME;
            }
        } else if (screen==FINISHED) {
            if (inside(finishRetryRect(),x,y)) {
                screen=DRIVE;
                raceResultSaved=false;
                raceStartPending=true;
                raceState=1;
                countdownSeconds=3.0f;
                raceElapsedSeconds=0.0f;
                completedLaps=0;
                listener.onRaceStart();
                listener.onInput(0,0,0,0);
            } else if (inside(finishHomeRect(),x,y)) {
                listener.onPauseChanged(true);
                screen=HOME;
            }
        }
        invalidate();
    }

    private void updatePlayerControls(MotionEvent event,int excludedPointer,boolean allowLook) {
        float forward=0.0f,strafe=0.0f,lookDelta=0.0f;
        for(int i=0;i<event.getPointerCount();i++) {
            if(i==excludedPointer) continue;
            float x=event.getX(i),y=event.getY(i);
            if(allowLook && inside(fireRect(),x,y)) {
                listener.onFireWeapon();
            } else if(x<w()*0.48f&&y>h()*0.42f) {
                float radius=78.0f*unit();
                strafe=Math.max(-1.0f,Math.min(1.0f,(x-w()*0.16f)/radius));
                forward=Math.max(-1.0f,Math.min(1.0f,(h()*0.80f-y)/radius));
            } else if(allowLook&&x>=w()*0.48f&&y>h()*0.22f &&
                      !inside(reloadRect(),x,y)) {
                if(!Float.isNaN(lastLookX)) lookDelta=Math.max(-0.65f,Math.min(0.65f,(x-lastLookX)*0.006f));
                lastLookX=x;
            }
        }
        listener.onPlayerInput(forward,strafe,lookDelta);
    }

    private void updateDriveControls(MotionEvent event,int excludedPointer) {
        boolean left=false,right=false,throttle=false,brake=false,handbrake=false;
        for (int i=0;i<event.getPointerCount();i++) {
            if (i==excludedPointer) continue;
            float x=event.getX(i), y=event.getY(i);
            if (distance(x,y,w()*0.105f,h()*0.83f)<66*unit()) left=true;
            else if (distance(x,y,w()*0.205f,h()*0.83f)<66*unit()) right=true;
            if (distance(x,y,w()*0.91f,h()*0.74f)<68*unit()) throttle=true;
            if (distance(x,y,w()*0.79f,h()*0.74f)<62*unit()) brake=true;
            if (distance(x,y,w()*0.68f,h()*0.86f)<59*unit()) handbrake=true;
        }
        listener.onInput(left==right?0.0f:(left?-1.0f:1.0f),throttle?1.0f:0.0f,
                         brake?1.0f:0.0f,handbrake?1.0f:0.0f);
    }

    private float distance(float x1,float y1,float x2,float y2) {
        float dx=x1-x2,dy=y1-y2;
        return (float)Math.sqrt(dx*dx+dy*dy);
    }

    @Override public boolean onTouchEvent(MotionEvent event) {
        if(screen==DRIVE&&onFoot) {
            int action=event.getActionMasked();
            if(action==MotionEvent.ACTION_DOWN||action==MotionEvent.ACTION_POINTER_DOWN) {
                int index=event.getActionIndex(); float x=event.getX(index),y=event.getY(index);
                lastLookX=(x>=w()*0.48f&&y>h()*0.22f &&
                           !inside(fireRect(),x,y) && !inside(reloadRect(),x,y))?x:Float.NaN;
                updatePlayerControls(event,-1,false); return true;
            }
            if(action==MotionEvent.ACTION_MOVE) { updatePlayerControls(event,-1,true); invalidate(); return true; }
            if(action==MotionEvent.ACTION_UP||action==MotionEvent.ACTION_POINTER_UP) {
                int index=event.getActionIndex(); float x=event.getX(index),y=event.getY(index);
                if(inside(fireRect(),x,y)) listener.onFireWeapon();
                else if(inside(reloadRect(),x,y)) listener.onReloadWeapon();
                else if(inside(vehicleModeRect(),x,y)) listener.onEnterVehicle();
                else if(inside(cameraRect(),x,y)) listener.onCameraToggle();
                else if(inside(pauseRect(),x,y)){screen=PAUSE;listener.onPauseChanged(true);invalidate();return true;}
                if(action==MotionEvent.ACTION_POINTER_UP) {
                    // Keep the other finger's movement/look input alive during multitouch.
                    updatePlayerControls(event,index,true);
                    invalidate();
                    return true;
                }
                lastLookX=Float.NaN;
                listener.onPlayerInput(0.0f,0.0f,0.0f);
                return true;
            }
            if(action==MotionEvent.ACTION_CANCEL){lastLookX=Float.NaN;listener.onPlayerInput(0.0f,0.0f,0.0f);return true;}
            return true;
        }
        if (screen==DRIVE) {
            int action=event.getActionMasked();
            if (action==MotionEvent.ACTION_DOWN || action==MotionEvent.ACTION_POINTER_DOWN ||
                action==MotionEvent.ACTION_MOVE) {
                updateDriveControls(event,-1);
                return true;
            }
            if (action==MotionEvent.ACTION_UP || action==MotionEvent.ACTION_POINTER_UP) {
                int index=event.getActionIndex();
                float x=event.getX(index),y=event.getY(index);
                if(raceState==4&&inside(vehicleModeRect(),x,y)) {
                    releaseControls(); listener.onExitVehicle();
                } else if (inside(cameraRect(),x,y)) {
                    listener.onCameraToggle();
                } else if (inside(pauseRect(),x,y)) {
                    screen=PAUSE;
                    releaseControls();
                    listener.onPauseChanged(true);
                    invalidate();
                    return true;
                }
                updateDriveControls(event,index);
                invalidate();
                return true;
            }
            if (action==MotionEvent.ACTION_CANCEL) {
                releaseControls();
                return true;
            }
            return true;
        }
        if (event.getActionMasked()==MotionEvent.ACTION_UP) {
            handleMenuTap(event.getX(),event.getY());
            return true;
        }
        return true;
    }
}
