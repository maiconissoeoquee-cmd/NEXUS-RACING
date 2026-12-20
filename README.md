# NEXUS RACING

NEXUS RACING is an Android racing game in active development, built on the existing Java Android shell and native C++17 / OpenGL ES 3.0 renderer.

## Current playable slice — Foundation 0.3 + Driving 0.4

- Main menu with aligned NEXUS RACING styling.
- Three selectable driving test regions: Cidade Neon, Costa Dourada, and Serra Veloz. The selected region changes the native scene palette and scenery blockout.
- Three selectable vehicle configurations with different body proportions and handling profiles.
- On-screen steering, accelerator, brake, and handbrake controls with multi-touch input.
- Third-person chase and cockpit camera toggle.
- Live km/h speedometer, gear indicator, mini-map illustration, and drift angle/status indicator.
- Frame-rate-independent vehicle handling with acceleration, braking, drag, tire slip curves, rear-grip reduction under handbrake, and drift telemetry.
- Four-corner spring/damper suspension, braking/acceleration load transfer, cornering body roll, chassis pitch, and drivable-edge collision response.
- Native C++ regression tests for acceleration, braking, drifting/recovery, vehicle profiles, suspension load transfer, tire-force saturation, collision response, and invalid-state recovery.

## Important scope notes

This is a playable prototype slice, not the final high-fidelity open-world release. Scenery and cars are still procedural low-poly blockouts. There are no verified detailed production vehicle meshes, interiors, PBR textures, full open-world streaming, traffic AI, weather system, or online multiplayer in this milestone. The three selectable regions are distinct test-scene layouts, not yet one large continuous map.

The current collision model handles the bounded drivable area and road edges. It does not yet collide against arbitrary building, traffic, or detailed environment meshes. Suspension and tire values are starting calibrations and need real-device playtesting.

## Build requirements

- JDK 17
- Android SDK platform 35 and build-tools 35.0.0
- Android NDK 27.2.12479018
- CMake 3.22.1
- Gradle 8.11.1

Run ./gradlew assembleDebug from the repository root or open the project in Android Studio.

## CI policy

Pushes run the native physics regression tests. Android APK build, signature verification, emulator installation, and launch smoke tests are reserved for a manual workflow_dispatch integration run rather than every development commit.

## Controls

- Bottom-left arrows: steer left/right.
- Bottom-right ACEL.: accelerator.
- FREIO: service brake.
- DRIFT: handbrake; steer while holding it to initiate a slide.
- Top-right CÂMERA: switch chase/cockpit view.
- Top-right pause icon: pause and return to menu.

## Project structure

- app/src/main/java/com/nexus/racing/: Android lifecycle, OpenGL surface, responsive Canvas HUD/menu.
- app/src/main/cpp/engine.cpp: OpenGL ES renderer, region scenery, car mesh blockout, JNI entry points.
- app/src/main/cpp/vehicle_physics.*: frame-rate-independent vehicle dynamics and tire/suspension model.
- tests/native/: host-compiled physics regression tests.
- docs/ARCHITECTURE.md: runtime boundaries and performance direction.
- docs/ROADMAP.md: staged feature plan.

## Asset policy

Only ship art/audio assets with verified redistribution rights. Record each source, author, license, and attribution in ASSET_CREDITS.md before adding it to a distributable build.
