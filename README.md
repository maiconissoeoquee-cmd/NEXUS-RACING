# NEXUS RACING

NEXUS RACING is an Android racing game in active development, built on the existing Java Android shell and native C++17 / OpenGL ES 3.0 renderer.

## Current playable slice — Foundation 0.3

- Main menu with aligned NEXUS RACING styling.
- Three selectable driving regions: Cidade Neon, Costa Dourada, and Serra Veloz. The selected region changes the native scene palette and scenery blockout.
- Three selectable vehicle configurations with different body colors, proportions, handling, and top speeds.
- On-screen steering, accelerator, brake, and handbrake controls with multi-touch input.
- Third-person chase and cockpit camera toggle.
- Live km/h speedometer, gear indicator, mini-map illustration, and drift angle/status indicator.
- Delta-time vehicle handling with acceleration, braking, drag, steering response, rear-grip reduction under handbrake, lateral velocity, and drift angle.
- Android host C++ tests for acceleration, braking, drift initiation, and lateral recovery.
- CI builds, verifies the APK signature/package metadata, installs it on an Android emulator, launches the activity, and uploads the artifact.

## Important scope notes

This milestone is a playable prototype slice, not the final high-fidelity open-world release. The scenery and cars are procedural low-poly blockouts; there are no verified detailed production vehicle meshes, interiors, PBR textures, full open-world streaming, traffic AI, weather system, or online multiplayer in this milestone. The three selectable regions are distinct test-scene layouts, not yet a large continuous map. These systems remain tracked in `docs/ROADMAP.md`.

## Build requirements

- JDK 17
- Android SDK platform 35 and build-tools 35.0.0
- Android NDK 27.2.12479018
- CMake 3.22.1
- Gradle 8.11.1

Run `gradle assembleDebug` from the repository root or open the project in Android Studio.

## Controls

- Bottom-left arrows: steer left/right.
- Bottom-right `ACEL.`: accelerator.
- `FREIO`: service brake.
- `DRIFT`: handbrake; steer while holding it to initiate a slide.
- Top-right `CÂMERA`: switch chase/cockpit view.
- Top-right pause icon: pause and return to menu.

## Project structure

- `app/src/main/java/com/nexus/racing/`: Android lifecycle, OpenGL surface, responsive Canvas HUD/menu.
- `app/src/main/cpp/engine.cpp`: OpenGL ES renderer, region scenery, car mesh blockout, JNI entry points.
- `app/src/main/cpp/vehicle_physics.*`: frame-rate-independent vehicle handling and drift model.
- `tests/native/`: host-compiled physics regression tests.
- `docs/ARCHITECTURE.md`: runtime boundaries and performance direction.
- `docs/ROADMAP.md`: staged feature plan.

## Asset policy

Only ship art/audio assets with verified redistribution rights. Record each source, author, license, and attribution in `ASSET_CREDITS.md` before adding it to a distributable build.
