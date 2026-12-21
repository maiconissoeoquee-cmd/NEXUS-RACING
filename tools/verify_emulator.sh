#!/usr/bin/env bash
set -Eeuo pipefail

APK_PATH="app/build/outputs/apk/debug/app-debug.apk"
LOG_PATH="/tmp/nexus-racing-logcat.txt"
PACKAGE="com.nexus.racing"
ACTIVITY="com.nexus.racing/.MainActivity"
LOGCAT_PID=""

stop_logcat() {
  if [[ -n "$LOGCAT_PID" ]]; then
    kill "$LOGCAT_PID" 2>/dev/null || true
    wait "$LOGCAT_PID" 2>/dev/null || true
    LOGCAT_PID=""
  fi
}

fail() {
  local reason="$1"
  stop_logcat
  adb logcat -d -v threadtime > "$LOG_PATH" 2>/dev/null || true
  echo "ERROR: ${reason}"
  echo "--- NEXUS / APP FATAL LOGS ---"
  grep -Ei 'NexusStartup| NEXUS |com\.nexus\.racing|Shader compilation failed|Program link failed|Unable to initialize scene mesh buffers|GLB rejected|texture .*decode failed' "$LOG_PATH" | tail -n 220 || true
  echo "--- JAVA FATAL EXCEPTION FOR THIS APP ---"
  grep -A12 -B2 -E 'FATAL EXCEPTION|Fatal signal|SIGSEGV|SIGABRT|OutOfMemoryError|UnsatisfiedLinkError' "$LOG_PATH" | grep -E 'com\.nexus\.racing|FATAL EXCEPTION|Fatal signal|SIGSEGV|SIGABRT|OutOfMemoryError|UnsatisfiedLinkError' | tail -n 100 || true
  echo "--- ACTIVITY STATE ---"
  adb shell dumpsys activity activities 2>/dev/null | grep -E 'mResumedActivity|topResumedActivity|com\.nexus\.racing' | tail -n 30 || true
  echo "--- PROCESS STATE ---"
  adb shell pidof "$PACKAGE" 2>/dev/null || true
  exit 1
}
trap stop_logcat EXIT

: > "$LOG_PATH"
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

# Do not use am start -W: it times out while this game's native assets are still loading.
adb logcat -v threadtime > "$LOG_PATH" 2>&1 &
LOGCAT_PID=$!
start_output="$(adb shell am start -n "$ACTIVITY" 2>&1)" || fail "Activity start command failed"
printf '%s\n' "$start_output"
grep -q 'Starting:' <<< "$start_output" || fail "Android did not accept the Activity start request"

pid=""
for ((attempt=1; attempt<=60; attempt++)); do
  pid="$(adb shell pidof "$PACKAGE" 2>/dev/null | tr -d '\r' | xargs || true)"
  [[ -n "$pid" ]] && break
  sleep 1
done
[[ -n "$pid" ]] || fail "Game process did not appear after the Activity start request"

READY=0
for ((attempt=1; attempt<=240; attempt++)); do
  if grep -Fq 'NEXUS Racing 3D scene initialized' "$LOG_PATH" && \
     grep -Fq 'NEXUS Racing 3D engine ready' "$LOG_PATH"; then
    READY=1
    break
  fi

  pid="$(adb shell pidof "$PACKAGE" 2>/dev/null | tr -d '\r' | xargs || true)"
  [[ -n "$pid" ]] || fail "Game process exited before the 3D engine became ready"

  if grep -Eq 'Shader compilation failed|Program link failed|Unable to initialize scene mesh buffers|Failed to load native renderer|Native engine initialization failed|Could not create OpenGL surface' "$LOG_PATH"; then
    fail "The NEXUS app reported a fatal Java/JNI/OpenGL initialization error"
  fi
  if grep -A12 -B2 'FATAL EXCEPTION' "$LOG_PATH" | grep -q 'Process: com.nexus.racing'; then
    fail "The NEXUS app threw a fatal Java exception"
  fi
  if grep -E 'Fatal signal.*\(com\.nexus\.racing\)|ANR in com\.nexus\.racing' "$LOG_PATH" >/dev/null; then
    fail "The NEXUS app crashed or entered an ANR"
  fi
  sleep 1
done

[[ "$READY" == "1" ]] || fail "Native 3D scene and Java ready callbacks were not both observed within 240 seconds"
sleep 5
pid="$(adb shell pidof "$PACKAGE" 2>/dev/null | tr -d '\r' | xargs || true)"
[[ -n "$pid" ]] || fail "Game process exited immediately after the ready callback"

stop_logcat
adb logcat -d -v threadtime > "$LOG_PATH"
echo "PASS: $PACKAGE installed, Activity started, native 3D scene initialized, Java engine-ready callback received, and process remained alive."
