# Architecture

## Runtime layers

1. **Android shell** — landscape activity lifecycle, immersive window, touch delivery, and a single overlay view for menu, garage, region selection, pause, and driving HUD.
2. **OpenGL surface** — `GLSurfaceView` owns the GLES context and serializes native scene mutations through `queueEvent`.
3. **Native core** — JNI input/configuration/telemetry bridge, vehicle state protected by a mutex, frame-time integration, camera transforms, and render-thread scene selection.
4. **Vehicle handling** — platform-independent C++ module for throttle, service brake, rolling/aerodynamic drag, steering response, rear-grip reduction, lateral speed, and drift telemetry. Host regression tests exercise the module without an Android device.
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
