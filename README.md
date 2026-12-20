# NEXUS RACING

NEXUS RACING is an Android racing game in active development, built on the existing Java Android shell and native C++17 / OpenGL ES 3.0 renderer.

## Current playable slice — Foundation 0.3 + Driving 0.4 + World 0.5 core + Driving UX 0.55 + Vehicle pass 0.56

- Main menu with aligned NEXUS RACING styling.
- Three separate 5.4 km closed driving circuits: Cidade Neon, Costa Dourada and Serra Veloz, each with its own curved route profile.
- Rolling local world streaming with ten reusable 180 m chunks, curved road surfaces, shoulders, lane markings, barriers and track-specific terrain.
- Themed scenery: city GLB buildings, shops, street furniture and traffic lights with procedural fallback; tropical coastline with beach/water/palms/huts/lighthouse; mountain terrain/rocks/tunnel with reflectors and warning boards.
- Curved road-edge collision shared with the same track centerline used by the renderer.
- Lap rollover and route telemetry. Selected region/vehicle and best cumulative distance/laps per region are saved locally on Android.
- Three selectable vehicle configurations: optional Centenario LP-770 and V12 Goblin GLB models in slots 0/1, each with a procedural fallback, plus a procedural Muscle Classic. The V12 importer recognizes four named wheel nodes for wheel roll and front steering; all three slots retain matching handling/performance profiles.
- On-screen steering, accelerator, brake, and handbrake controls with multi-touch input.
- Three camera modes: close chase, wide chase and cockpit, with smoothed chase-camera movement.
- On-foot exploration in free drive with touch joystick, third-person look, building-footprint collision and re-entry within 4 m. The character is still a procedural placeholder.
- City free drive leaves the circuit lane inside a bounded 192 m-wide district with connected side avenues, cross streets, crosswalks, sidewalks, basic car/building collision, eight ambient traffic cars that stop at timed signals and eight sidewalk pedestrians. It is a streamed urban district, not an unrestricted infinite city.
- Live km/h speedometer, gear indicator, mini-map illustration, drift angle/status indicator, race countdown, lap progress and elapsed timer.
- Two play flows: a three-lap race with a three-second countdown, finish/results screen, elapsed time, best lap and per-track saved records; and unrestricted free drive.
- 3D garage showroom with an orbiting camera, rendered selected car, translucent controls and performance readouts for maximum speed, acceleration and grip matched to native car tuning.
- Startup credit screen: “NEXUS RACING — DESENVOLVIDO POR MAICON”, which fades into the main menu.
- Imported GLB bounds are automatically centered and fitted into a safe vehicle envelope while preserving model proportions.
- Frame-rate-independent vehicle handling with tire slip curves, grip saturation, four-corner spring/damper suspension, load transfer, chassis roll/pitch and bounded collision response.
- Native C++ regression tests for vehicle handling, route continuity, curved road collision, suspension transfer, tire-force saturation, invalid-state recovery and race-session countdown/lap/finish behavior.

## Important scope notes

This remains an early exploration prototype, not a final high-fidelity open-world release. City free drive now leaves the main circuit lane inside a bounded streamed urban district, but the character is still a procedural blockout. Full character animation, combat and hostile NPCs, advanced traffic routing, production PBR materials, dynamic weather, production audio and multiplayer are not implemented. Ambient traffic and sidewalk pedestrians use lightweight scripted movement.

The coast and mountain routes remain separate circuits. The city now has connected side avenues and cross streets for free-drive exploration, with simple collision against generated building footprints. The three regions are still not seamlessly joined, and pedestrians/traffic use lightweight scripted paths with no advanced route planning or full building/interior collision. Suspension and tire constants are initial game tunings, not validated real-car data.

## Build requirements

- JDK 17
- Android SDK platform 35 and build-tools 35.0.0
- Android NDK 27.2.12479018
- CMake 3.22.1
- Gradle 8.11.1

Run ./gradlew assembleDebug from the repository root or open the project in Android Studio.

## CI policy

Pushes run native vehicle, track-world and race-session regression tests. Android APK build, signature verification, emulator installation, and launch smoke tests are reserved for a manual workflow_dispatch integration run rather than every development commit.

## Controls

- Bottom-left arrows: steer left/right.
- Bottom-right ACEL.: accelerator.
- FREIO: service brake.
- DRIFT: handbrake; steer while holding it to initiate a slide.
- Top-right CÂMERA: cycle close chase, wide chase and cockpit view.
- Home menu: CORRIDA starts a three-lap event; TREINO LIVRE starts an unrestricted session.
- Top-right pause icon: pause and return to menu.

## Project structure

- app/src/main/java/com/nexus/racing/: Android lifecycle, OpenGL surface, responsive Canvas HUD/menu and local progress persistence.
- app/src/main/cpp/engine.cpp: OpenGL ES renderer, streamed track chunks, procedural scenery, vehicle/wheel meshes, camera and JNI entry points.
- app/src/main/cpp/race_session.*: testable race countdown, lap timing, best-lap and finish state machine.
- app/src/main/cpp/vehicle_physics.*: frame-rate-independent vehicle dynamics and tire/suspension model.
- app/src/main/cpp/track_world.*: shared route definitions and track sampling.
- app/src/main/cpp/player_controller.*: bounded third-person walking controller, movement smoothing and yaw input.
- tests/native/: host-compiled vehicle and track-world regression tests.
- docs/ARCHITECTURE.md: runtime boundaries and performance direction.
- docs/ROADMAP.md: staged feature plan.

## Asset policy

Only ship art/audio assets with verified redistribution rights. Record each source, author, license, and attribution in ASSET_CREDITS.md before adding it to a distributable build.

## Asset intake

The city runtime now uses a pinned selection of eight CC0 Brazilian low-poly city GLBs. The Android CI downloads them before building; local builds should run `bash tools/fetch_city_assets.sh` first. Detailed player vehicle GLBs and weapon showcase files remain optional and still need to be added separately. See ASSET_CREDITS.md and docs/ASSET_INTAKE.md. Use python tools/audit_glb_assets.py <asset.glb|asset.zip> to inspect model structure, embedded license metadata, and archive contents without extracting ZIP files.


GLB importer foundation: app/src/main/cpp/gltf_asset.* extracts active-scene triangle meshes, node world transforms, normals, UV0, basic material factors, embedded images and scene bounds. The Android renderer can submit the selected optional vehicle and its base-color textures when the binary asset is present.


The GLB CPU importer uses upstream cgltf 1.15; its MIT notice is kept in app/src/main/cpp/third_party/CGLTF_LICENSE.txt. It parses scene geometry and metadata for runtime rendering as well as host tests.


The GLB CPU importer also preserves embedded images and maps base-color texture references. The gltf_texture module decodes image bytes to RGBA using upstream stb_image v2.34; the Android renderer uploads base-color textures and renders them when a model asset is present.


The Android renderer supports optional detailed vehicles at app/src/main/assets/models/lamborghini_centenario_lp-770_interior_sdc.glb and app/src/main/assets/models/fictional_supercar_-_v12_goblin.glb. It loads only the selected model, fits its bounds into the game vehicle space, and uses the V12 named wheel nodes for roll/front steering. The GLB binaries are still outside the repository asset bundle, so the procedural fallbacks remain active until the two files are packaged and visually validated on Android. The third Muscle Classic remains procedural.

## Beta graphics and play modes

The beta menu now includes a graphics-settings screen with four persistent presets: Low, Medium, High and Extreme. The presets adjust internal GLES render resolution, streamed world draw distance, camera far clipping and drift-effect density. A native-resolution backbuffer fallback is used if the offscreen framebuffer cannot be created.

The current world slice contains three separate 5.4 km circuits, a three-lap race, free drive, three camera modes, multi-touch steering/throttle/brake/handbrake, a 3D garage preview and locally saved records. The current lighting is stylized directional GLES lighting; it is not a production PBR/HDR pipeline.

The Centenario and V12 GLB importer slots are implemented, but the two binary models are not yet packaged in the repository's Android assets. Until they are added under app/src/main/assets/models with the exact names listed in that folder's README, the game uses procedural fallback vehicles. The uploaded engine-only model is not a complete exterior car model.


## Arsenal showcase
The garage can switch from vehicles to a static visual collection of Bren Mk II, Gewehr 43 and MP40 GLB models. Place the three files from `nexus-racing-arsenal-0.3.zip` under `app/src/main/assets/models/arsenal/` before building. This does not add weapon firing or combat mechanics.


City traffic now uses six CC0 GLB vehicle types from the pinned Brazilian city kit (hatchback, electric car, taxi, ambulance, bus and truck), with procedural fallback if a model cannot be loaded.
