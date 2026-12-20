# Roadmap

- [x] Foundation 0.1: Android shell, native OpenGL ES startup, CI baseline.
- [x] Foundation 0.2: perspective camera, initial procedural 3D vehicle blockout, touch input.
- [x] Foundation 0.3: aligned NEXUS menu, region selector, garage/vehicle selector, driving HUD, km/h speedometer, gear indicator, multi-touch controls, handbrake drift model, host physics regression tests.
- [x] Driving 0.4: four-corner suspension spring/damper response, front/rear tire slip curves with grip saturation, longitudinal and lateral load transfer, drivable-boundary collision response, per-vehicle handling profiles, and chassis pitch/roll rendering.
- [ ] World 0.5 (core implemented; junction work remains): three separate 5.4 km closed circuits, deterministic curved route profiles, rolling 10-slot terrain/road chunk streaming, city/coast/mountain scenery and landmarks, track-edge collision, lap rollover, and locally saved per-track distance/laps. Physical branch/junction roads and seamless travel between regions remain open.
- [ ] Content 0.6: verified licensed detailed car models with interiors, PBR materials, LODs, audio, customization parts.
- [ ] Gameplay 0.7: traffic AI, race events, checkpoints, minimap from world data, garage economy and upgrades.
- [ ] Atmosphere 0.8: dynamic weather, wet-road response, day/night cycle, shadows, reflections and device quality tiers.
- [ ] Online 0.9: server-authoritative sessions, matchmaking, state replication, interpolation, reconnect and anti-cheat boundaries.
- [ ] Release 1.0: device matrix testing, profiling, crash reporting, signed release build, asset attribution audit and Play Store compliance.

## Driving 0.4 scope

The vehicle model is a deterministic game-oriented approximation. It is not a validated real-vehicle simulator. Arbitrary collision against buildings, traffic and detailed world meshes remains future work. Vehicle dimensions, tire curves and suspension constants still need device playtesting and calibration.

## World 0.5 implementation notes

- Cidade Neon, Costa Dourada and Serra Veloz each have a distinct deterministic 5,400 m closed centerline profile.
- The renderer keeps a rolling 10-slot window of 180 m chunks (one chunk behind and nine ahead). Terrain, road surface, markings, shoulders, barriers and themed props are generated as the window advances.
- City chunks contain building blocks and an overhead landmark; coastal chunks contain water/beach bands, palms, huts and a lighthouse; mountain chunks contain raised terrain, rock formations and a tunnel landmark.
- Curved road edges are sampled by the same track profile used by native vehicle collision handling.
- Lap count and current route progress are exposed through JNI. The Android overlay stores best cumulative distance/laps per region and the selected region/vehicle in SharedPreferences.
- The circuits are still procedural prototype content. They are not authored production environments, and the three regions are not connected into one seamless open world.
- Physical road junctions/branch routes, general object collision, and real-device visual/performance review are not yet complete.