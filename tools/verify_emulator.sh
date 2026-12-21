#!/usr/bin/env bash
set -Eeuo pipefail

APK_PATH="app/build/outputs/apk/debug/app-debug.apk"
LOG_PATH="/tmp/nexus-racing-logcat.txt"
PACKAGE="com.nexus.racing"
ACTIVITY="com.nexus.racing/.MainActivity"

fail() {
  local reason="$1"
  echo "ERROR: ${reason}"
  adb logcat -d -v threadtime > "$LOG_PATH" 2>/dev/null || true
  echo "--- NEXUS / ANDROID FATAL LOGS ---"
  grep -Ei 'NexusStartup|NEXUS|AndroidRuntime|FATAL EXCEPTION|Fatal signal|SIGSEGV|OutOfMemoryError|UnsatisfiedLinkError|Shader compilation failed|Program link failed|Unable to initialize scene mesh buffers|GLB rejected|texture .*decode failed' "$LOG_PATH" | tail -n 220 || true
  echo "--- LAST 220 LOGCAT LINES ---"
  tail -n 220 "$LOG_PATH" || true
  echo "--- ACTIVITY STATE ---"
  adb shell dumpsys activity activities 2>/dev/null | grep -E 'mResumedActivity|topResumedActivity|com.nexus.racing' | tail -n 30 || true
  echo "--- PROCESS STATE ---"
  adb shell pidof "$PACKAGE" 2>/dev/null || true
  exit 1
}

[[ -s "$APK_PATH" ]] || fail "Debug APK is missing or empty: $APK_PATH"
adb wait-for-device

DEVICE_READY=0
for ((attempt=1; attempt<=60; attempt++)); do
  state="$(adb get-state 2>/dev/null || true)"
  if [[ "$state" == "device" ]]; then DEVICE_READY=1; break; fi
  sleep 2
done
[[ "$DEVICE_READY" == "1" ]] || fail "Android emulator did not become available to ADB"

adb logcat -c
adb install -r "$APK_PATH"
installed="$(adb shell pm path "$PACKAGE" 2>/dev/null | tr -d '\r' | head -n 1 || true)"
[[ -n "$installed" ]] || fail "Package $PACKAGE was not installed"

start_output="$(adb shell am start -W -n "$ACTIVITY" 2>&1)" || fail "Activity could not be launched"
printf '%s\n' "$start_output"
grep -q 'Status: ok' <<< "$start_output" || fail "Android Activity did not report Status: ok"

pid="$(adb shell pidof "$PACKAGE" 2>/dev/null | tr -d '\r' | xargs || true)"
[[ -n "$pid" ]] || fail "Game process did not remain alive after launch"

READY=0
for ((attempt=1; attempt<=180; attempt++)); do
  adb logcat -d -v threadtime > "$LOG_PATH" 2>/dev/null || true
  if grep -Fq 'NEXUS Racing 3D scene initialized' "$LOG_PATH" && \
     grep -Fq 'NEXUS Racing 3D engine ready' "$LOG_PATH"; then
    READY=1
    break
  fi
  if grep -Eiq 'FATAL EXCEPTION|Fatal signal|SIGSEGV|OutOfMemoryError|UnsatisfiedLinkError|Shader compilation failed|Program link failed|Unable to initialize scene mesh buffers|Failed to load native renderer|Native engine initialization failed|Could not create OpenGL surface' "$LOG_PATH"; then
    fail "A fatal Java/JNI/OpenGL error was reported during startup"
  fi
  pid="$(adb shell pidof "$PACKAGE" 2>/dev/null | tr -d '\r' | xargs || true)"
  [[ -n "$pid" ]] || fail "Game process exited before the 3D engine became ready"
  sleep 1
done

[[ "$READY" == "1" ]] || fail "3D scene and Java ready callbacks were not both observed within 180 seconds"

adb logcat -d -v threadtime > "$LOG_PATH"
if grep -Eiq 'FATAL EXCEPTION|Fatal signal|SIGSEGV|OutOfMemoryError|UnsatisfiedLinkError|Shader compilation failed|Program link failed|Unable to initialize scene mesh buffers' "$LOG_PATH"; then
  fail "Fatal startup errors remain in Logcat after the ready signal"
fi

echo "PASS: $PACKAGE installed, launched, kept its process alive, initialized the native 3D scene and reported the Java engine-ready callback."
