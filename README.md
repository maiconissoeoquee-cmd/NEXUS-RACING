# NEXUS RACING

Open-world Android racing game in development, built around a native C++17 engine and OpenGL ES 3.0 renderer.

## Current milestone

**Foundation 0.2 — 3D driving foundation**

- Android landscape shell with independent touchscreen steering, throttle, brake, and camera controls.
- Native OpenGL ES 3.0 rendering with perspective projection, depth testing, camera view matrix, and shader compile/link checks.
- Separate chase and cockpit camera transforms.
- A low-poly 3D vehicle blockout with body, cabin glass, bumpers, wheels, and wheel hubs.
- Delta-time-based acceleration, braking, drag, steering, and road-edge response.
- A bounded 3D test track with lane markings, barriers, ground, and a simple roadside city blockout.

This is an incremental engineering milestone, **not** a finished open-world game or production-quality vehicle model. Large-world streaming, licensed detailed car assets, suspension/tire simulation, traffic, weather, day/night, garage, and multiplayer remain future work.

## Build

The GitHub Actions workflow builds a debug APK on pushes to `main` and can also be started manually from the Actions tab.

Requirements for a local Android Studio build:

- JDK 17
- Android SDK platform 35 and build-tools 35.0.0
- Android NDK 27.2.12479018
- CMake 3.22.1
- Gradle 8.11.1

Run `gradle assembleDebug` from the project root when Gradle is installed, or use Android Studio's Gradle integration.

## Controls

- Bottom-left arrows: steer left/right.
- Bottom-right buttons: brake and accelerate.
- Top-right camera button: switch between chase and cockpit views.

## Architecture

- `app/src/main/java/com/nexus/racing/`: Android lifecycle and touch UI.
- `app/src/main/cpp/`: native simulation and OpenGL ES renderer.
- `docs/ARCHITECTURE.md`: engine boundaries, world streaming, and performance tiers.
- `docs/ROADMAP.md`: staged delivery plan.

## Asset policy

Only ship assets with verified redistribution rights. Record each asset's source, author, license, and attribution in `ASSET_CREDITS.md`.
