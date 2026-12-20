# NEXUS RACING

Open-world Android racing game foundation.

**Target:** Android APK, C++17 native core, OpenGL ES 3.0 renderer, Java Android shell.
**Selected direction:** realistic visuals, switchable chase/cockpit cameras, large multi-region world.

## Current milestone: Foundation 0.1
This is an engineering foundation, not a finished AAA game. It establishes an Android app shell, native renderer, touch input, camera-mode state toggle, basic road scene, and CI build workflow. The camera toggle is not yet connected to distinct 3D camera transforms. Vehicle physics, streamed world regions, production assets, audio, traffic AI, and full menus are subsequent milestones.

## Build
Open this project in Android Studio with Android SDK + NDK installed, or run the `Android APK` GitHub Actions workflow after pushing the repository.

Required: Android SDK platform 35, NDK 27.2.12479018, CMake 3.22.1, JDK 17.

## Controls
- Left/right screen: steer
- Lower-right: throttle
- Lower-left: brake
- Camera icon area (top-right): switch chase/cockpit view

## Structure
- `app/`: Android application shell
- `app/src/main/cpp/`: native game core and OpenGL ES renderer
- `.github/workflows/`: APK build pipeline
- `docs/`: architecture and milestone plan

## Asset policy
Only add assets with clear redistribution rights. Record source, license, and attribution in `ASSET_CREDITS.md`.
