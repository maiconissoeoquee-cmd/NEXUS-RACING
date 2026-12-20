# Architecture

## Runtime layers

1. **Android shell** — landscape activity lifecycle, immersive window, touch delivery, and a single overlay view for menu, garage, region selection, pause, and driving HUD.
2. **OpenGL surface** — `GLSurfaceView` owns the GLES context and serializes native scene mutations through `queueEvent`.
3. **Native core** — JNI input/configuration/telemetry bridge, vehicle state protected by a mutex, frame-time integration, camera transforms, and render-thread scene selection.
4. **Vehicle dynamics** — platform-independent C++ module with per-car mass/power/wheelbase/grip tuning, front/rear tire slip curves with force saturation, four independent spring-damper corners, longitudinal/lateral load transfer, chassis pitch/roll, and bounded road-edge collision response. Host regression tests exercise the module without an Android device.
5. **Content** — current map and vehicle meshes are procedural placeholders. Future authored assets must have versioned metadata and verified redistribution licenses.

## Threading rules

- All OpenGL calls and map/vehicle scene rebuilds run on the `GLSurfaceView` renderer thread.
- Java UI input/configuration changes are posted with `queueEvent`.
- The simulation and telemetry snapshot share a mutex; the Android UI reads a compact telemetry array without issuing GL calls.
- Telemetry polling is stopped while the Activity is backgrounded and resumed with the Activity lifecycle.
- Static world and vehicle meshes use separate VAO/VBO pairs and are uploaded only when their selected region or vehicle changes. Drift smoke uses its own dynamic buffer.
- UI drawing remains on the Android main thread and never mutates renderer data directly.

## World strategy

The current three selectable regions are separate bounded test scenes. The production direction is region/chunk streaming: load nearby cells asynchronously, keep only a compact active neighborhood, and release distant render resources. Do not attempt to hold the entire final map in memory.

## Performance tiers

- **Low:** shorter draw distance, fewer traffic agents, reduced effects and resolution scale.
- **Medium:** moderate LOD range and dynamic effects.
- **High:** higher-quality shadows, more traffic and longer LOD distance.
- **Ultra:** only when GPU and thermal headroom permit.

Thermal throttling, sustained frame-time measurement, and device capability checks are release requirements. The current procedural renderer is a foundation, not a PBR/high-end visual pipeline. Low, Medium, High and Extreme graphics presets remain a beta requirement; they are not exposed as working settings in this foundation milestone.


## Driving dynamics

- Tire slip is calculated separately for the front and rear axle. Lateral tire acceleration is limited by the configured grip envelope; the handbrake reduces rear-axle grip to initiate a controllable slide.
- Suspension compression is tracked independently for front-left, front-right, rear-left, and rear-right corners. Braking/acceleration shift load longitudinally, while cornering shifts load across the vehicle.
- The resulting body pitch and roll are applied to the rendered vehicle transform. Wheel geometry is still part of the procedural blockout; individual wheel animation and authored suspension rigs are future content work.
- TrackBounds resolves contact with the current drivable area's edges, applies normal restitution and tangential damping, and reports the latest impact impulse. This is not yet arbitrary collision against buildings, vehicles, or detailed world meshes.
- Three vehicle profiles have separate mass, acceleration, braking, wheelbase, weight bias, tire grip, steering and maximum-speed values. These are baseline calibrations; real-device handling and tire/suspension tuning remain open playtest items.
