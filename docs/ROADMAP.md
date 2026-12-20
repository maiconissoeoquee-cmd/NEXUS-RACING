# Roadmap

- [x] Foundation 0.1: Android shell, native OpenGL ES startup, CI baseline.
- [x] Foundation 0.2: perspective camera, initial procedural 3D vehicle blockout, touch input.
- [x] Foundation 0.3: aligned NEXUS menu, region selector, garage/vehicle selector, driving HUD, km/h speedometer, gear indicator, multi-touch controls, handbrake drift model, host physics regression tests.
- [x] Driving 0.4: four-corner suspension spring/damper response, front/rear tire slip curves with grip saturation, longitudinal and lateral load transfer, drivable-boundary collision response, per-vehicle handling profiles, and chassis pitch/roll rendering.
- [ ] World 0.5: continuous streamed map, authored city/beach/mountain routes, terrain meshes, road junctions, landmarks, saveable region progress.
- [ ] Content 0.6: verified licensed detailed car models with interiors, PBR materials, LODs, audio, customization parts.
- [ ] Gameplay 0.7: traffic AI, race events, checkpoints, minimap from world data, garage economy and upgrades.
- [ ] Atmosphere 0.8: dynamic weather, wet-road response, day/night cycle, shadows, reflections and device quality tiers.
- [ ] Online 0.9: server-authoritative sessions, matchmaking, state replication, interpolation, reconnect and anti-cheat boundaries.
- [ ] Release 1.0: device matrix testing, profiling, crash reporting, signed release build, asset attribution audit and Play Store compliance.

## Driving 0.4 scope

The current collision response covers the bounded drivable test region and its road edges. It is not yet a general mesh-based collision system for buildings, traffic, barriers, or other world objects. Vehicle dimensions, tire curves, and suspension constants are initial simulation tunings and still need real-device playtesting and calibration.
