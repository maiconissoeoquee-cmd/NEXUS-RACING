# Roadmap

- [x] Foundation 0.1: Android shell, native OpenGL ES startup, CI baseline.
- [x] Foundation 0.2: perspective camera, initial procedural 3D vehicle blockout, touch input.
- [x] Foundation 0.3: aligned NEXUS menu, region selector, garage/vehicle selector, driving HUD, km/h speedometer, gear indicator, multi-touch controls, handbrake drift model, host physics regression tests.
- [x] Driving 0.4: four-corner suspension spring/damper response, front/rear tire slip curves with grip saturation, longitudinal and lateral load transfer, drivable-boundary collision response, per-vehicle handling profiles, and chassis pitch/roll rendering.
- [ ] World 0.5 (core implemented; junction work remains): three separate 5.4 km closed circuits, deterministic curved route profiles, rolling 10-slot terrain/road chunk streaming, city/coast/mountain scenery and landmarks, track-edge collision, lap rollover, and locally saved per-track distance/laps. Physical branch/junction roads and seamless travel between regions remain open.
- [x] Beta vehicle pass 0.56: three selectable vehicle identities with distinct procedural fallback silhouettes, matching in-game stats/handling profiles, automatic GLB bounds fitting, and a short fading "DESENVOLVIDO POR MAICON" startup credit.
- [x] Beta asset bridge 0.57: optional Centenario/V12 GLB slots, a one-active-model CPU/GPU cache, selected-model loading with procedural fallback, bounds fitting, and V12 named-node wheel roll/front steering.
- [x] Beta garage preview: native 3D showroom platform, orbiting camera, live selected-vehicle rendering, and translucent garage controls.
- [ ] Beta vehicle asset completion: package the licensed Centenario and V12 GLBs at their documented paths, add a third authored vehicle model, and visually verify scale/orientation/materials and wheel animation on Android. The two GLB binaries are not yet in the repository asset bundle, so runtime currently uses procedural fallbacks.
- [x] Driving UX 0.55: procedural car-shell refinements, separate animated/steering wheels, smooth three-mode camera, larger multi-touch zones, garage performance stats, three-lap race flow, countdown, timing, results and free drive.
- [ ] Content 0.6: glTF/GLB importer, verified detailed car models with interiors, PBR materials, LODs, audio, customization parts. Asset intake and license inventory started; see docs/ASSET_INTAKE.md.
- [ ] Gameplay 0.7: traffic AI, additional race events and checkpoints, minimap from world data, garage economy and upgrades.
- [x] Graphics 0.61: persistent Low/Medium/High/Extreme presets, internal-resolution framebuffer scaling with native-backbuffer fallback, quality-based streamed world draw distance, drift-effect density, and directional face lighting.
- [ ] Atmosphere 0.8: dynamic weather, wet-road response, day/night cycle, production shadow maps, reflections, PBR materials, and real-device profiling.
- [ ] Online 0.9: server-authoritative sessions, matchmaking, state replication, interpolation, reconnect and anti-cheat boundaries.
- [ ] Release 1.0: device matrix testing, profiling, crash reporting, signed release build, asset attribution audit and Play Store compliance.

## Driving UX 0.55 scope

- Each car has an expanded procedural shell with hood, glazing, grille, headlights, tail lamps, mirrors, side skirts and model-specific accents. Four independent low-poly wheel meshes rotate with forward travel; front wheels steer and wheel height follows suspension compression.
- Camera modes include close chase, wide chase and cockpit. Chase position and aim are smoothed toward the car; camera smoothing resets after a lap wrap.
- The garage shows maximum-speed, acceleration and grip figures that match native handling profiles. Race mode starts with a three-second countdown, runs three laps, tracks elapsed/lap/best-lap times, finishes with a results screen, and stores the best race/lap per region. Free drive remains available separately.
- These are procedural geometry and game systems, not production vehicle assets. Cars still lack detailed authored meshes/interiors/PBR materials; controls, camera comfort and performance require real-device testing.

## Driving 0.4 scope

The vehicle model is a deterministic game-oriented approximation. It is not a validated real-vehicle simulator. Arbitrary collision against buildings, traffic and detailed world meshes remains future work. Vehicle dimensions, tire curves and suspension constants still need device playtesting and calibration.

## World 0.5 implementation notes

- Cidade Neon, Costa Dourada and Serra Veloz each have a distinct deterministic 5,400 m closed centerline profile.
- The renderer keeps a rolling 10-slot window of 180 m chunks (one chunk behind and nine ahead). Terrain, road surface, markings, shoulders, barriers and themed props are generated as the window advances.
- City chunks contain building blocks and an overhead landmark; coastal chunks contain water/beach bands, palms, huts and a lighthouse; mountain chunks contain raised terrain, rock formations and a tunnel landmark.
- Curved road edges are sampled by the same track profile used by native vehicle collision handling.
- Lap count and current route progress are exposed through JNI. The Android overlay stores best cumulative distance/laps, best race time and best lap time per region, plus selected region/vehicle in SharedPreferences.
- Urban chunks add repeating lamp posts; coastal chunks add beach details; mountain chunks add reflective edge posts and warning boards. These are procedural set dressing, not full dynamic lighting or general mesh collision.
- The circuits are still procedural prototype content. They are not authored production environments, and the three regions are not connected into one seamless open world.
- Physical road junctions/branch routes, general object collision, and real-device visual/performance review are not yet complete.

## Asset intake — December 2026

- Uploaded models and environment packs have been inventoried before packaging. See ASSET_CREDITS.md for attribution and docs/ASSET_INTAKE.md for technical fit, rendering gaps, and acceptance gates.
- The current renderer is still procedural vertex color; no uploaded GLB is claimed as integrated until the importer, textures, materials, node transforms, and runtime behavior have been tested.
- The Lamborghini Centenario is the primary hero-car candidate; the lighter V12 Goblin is the first wheel/suspension rig test candidate. Source archives remain outside the runtime asset bundle.


## GLB importer foundation

- [x] Vendor cgltf 1.15 (MIT) and add a host-tested CPU loader for GLB triangle meshes, node world transforms, positions, normals, UV0, basic material factors, texture references, and scene bounds.
- [x] Android AssetManager bridge, embedded image decoding, base-color texture upload, indexed model GPU buffers, optional selected-vehicle rendering, and V12 named wheel-node roll/front steering are implemented. Runtime binary packaging, Android device visual validation, authored animation clip playback and PBR lighting remain open.


## GLB texture foundation

- [x] Preserve embedded image bytes and texture/image relationships during GLB CPU import.
- [x] Add a host-testable RGBA image decoder.
- [x] Upload decoded base-color textures to OpenGL ES and render imported materials in the driving scene when the optional GLB is packaged.
- [ ] Extend material support to metallic/roughness, normal/emissive maps, alpha modes, and physically based lighting.


## Android asset bridge foundation

- [x] Wire Java AssetManager to native renderer.
- [x] Add optional GLB mesh and base-color texture GPU upload, with procedural fallback and GL context-loss cleanup.
- [ ] Package the optimized licensed Lamborghini GLB at the documented asset path and verify its alignment on a device.
- [ ] Add node-based wheel animation and physically based material lighting.

## Graphics 0.61 — beta settings

- The settings screen exposes four persisted presets. Low/Medium/High/Extreme use progressively higher internal render scales (0.56, 0.72, 0.88 and 1.0), subject to a 4-megapixel render-target budget and 2560-pixel maximum dimension.
- The scene renders to a GLES 3 framebuffer and is upscaled to the display. If framebuffer allocation or completeness fails, rendering safely falls back to the native backbuffer.
- World chunk visibility and drift-smoke density respond to the selected preset. The shader applies a directional face-lighting pass and a subtle high-preset color treatment.
- This is an actual performance/quality selector, not a device benchmark. Exact FPS, thermal behavior, and visual quality still need to be checked on physical Android devices.
- The current renderer does not yet implement HDR environment sampling, PBR, shadow maps, screen-space reflections, or dynamic weather.

## Beta readiness — current handoff

- [x] Three selectable 5.4 km routes, free drive, three-lap race, results and local records.
- [x] Three selectable vehicle profiles, three camera modes, multitouch steering/throttle/brake/handbrake.
- [x] Persistent graphics presets and safe framebuffer fallback.
- [x] Startup credit screen: “DESENVOLVIDO POR MAICON”, fading into the menu.
- [ ] Add the two licensed GLB binaries to the Android models assets folder before calling detailed vehicle assets integrated. Until then the game keeps its procedural vehicle fallbacks.
- [ ] Complete the Android emulator build/launch workflow and physical-device playtest before distributing the beta.


## On-foot exploration — first vertical slice

- [x] Add a platform-independent third-person walking controller with bounded input, diagonal normalization, yaw control, speed smoothing and route-edge bounds.
- [x] Add a free-drive-only exit/re-enter vehicle loop, a third-person camera, a procedural placeholder character and touch joystick/look controls.
- [ ] Replace the placeholder character with a licensed humanoid GLB and authored animation clips; add weapon meshes, combat, NPCs, collision proxies and a connected streamed city before treating the project as a full open-world action game.
