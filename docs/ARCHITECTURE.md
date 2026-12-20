# Architecture

## Runtime layers
1. Android shell: lifecycle, immersive landscape window, touch events.
2. Native core: frame loop, input state, camera state, world simulation.
3. Renderer: OpenGL ES 3.0; future passes for PBR materials, shadows, sky, reflections, post-processing.
4. Content: versioned vehicle, environment, audio, and UI assets.

## Large-world strategy
Use region-based streaming. Keep a compact active region around the player, asynchronously load neighboring regions, and release distant resources. Do not load the entire map into memory at once.

## Performance tiers
- Low: reduced resolution, short draw distance, baked lighting, limited traffic.
- Medium: dynamic shadows at reduced resolution, medium LOD distance.
- High: higher resolution, longer LOD distance, more traffic and effects.
- Ultra: highest supported settings, only when GPU and thermal headroom permit.

The selected design goal is high visual fidelity, not forcing every device to render Ultra. Thermal throttling and device capability checks are required.
