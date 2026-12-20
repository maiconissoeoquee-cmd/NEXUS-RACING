# Stage 5 — Asset intake and rendering plan

## Current technical baseline

The renderer uses procedural geometry as a safe fallback and can optionally load one selected GLB vehicle through Android AssetManager. The Centenario and V12 Goblin have separate vehicle slots; the loader keeps only one imported model in CPU/GPU memory at a time, preserves active-scene node transforms, indexed geometry, normals, UV0 and base-color textures, and fits imported bounds into vehicle space. V12 wheel primitives are associated with named FL/FR/BL/BR pivot nodes for rolling animation and front steering. The two source GLB binaries have not yet been copied into the repository Android assets directory, so current builds still use procedural fallbacks until packaging is completed.

## Supplied asset audit

| Asset | Observed contents | Decision |
|---|---|---|
| Lamborghini Centenario LP-770 | 43.2 MB GLB; about 325.7k triangles; 81 meshes, 108 nodes, 44 materials, 7 embedded images, 1 animation | Primary detailed car candidate. Keep the interior and test the animation; build LODs before broad use. |
| V12 Goblin | 9.2 MB GLB; about 86.6k triangles; 16 meshes, 40 nodes, 5 materials, 9 embedded images; named wheel and suspension nodes; no interior | Secondary vehicle and first wheel/suspension rig test. Much lighter than the Centenario. |
| Car Engine | 35.2 MB GLB; about 422.9k triangles; 21 meshes, 25 nodes, 10 materials; no embedded textures | Garage/showcase detail only after optimization; do not repeat on the track. |
| Lamborghini Essenza SCV12 steering wheel | 27.0 MB GLB; about 328.1k triangles; 29 meshes, 46 nodes, 21 materials, 6 embedded images | Cockpit detail candidate; too dense for immediate use. Confirm source-page attribution before shipping. |
| Downtown City MegaKit Standard | ZIP contains 459 3D model files and 75 texture files; supplied license says CC0 1.0 | Select a small set of buildings/props and convert only those needed. |
| Kenney City Kit Roads 1.1 | ZIP contains 201 3D model files and 337 texture files; supplied license says CC0 | Strong source for road furniture and roadside props. |
| Docklands 02 4K EXR | 83.6 MB EXR environment image | HOLD until source and redistribution license are confirmed; convert to a runtime-friendly environment format only after approval. |

Triangle and mesh counts are an intake estimate from the supplied GLB metadata/accessors. They are not a GPU-performance benchmark.

## Integration order

1. **Importer foundation:** cgltf 1.15 (MIT) is vendored and a CPU-side GLB parser is host-tested. It extracts active-scene triangle primitives, indices, node world transforms, normals, UV0, base-color/metallic/roughness factors, texture references, and scene bounds. Embedded image decoding, base-color GPU texture upload, and indexed mesh submission are implemented.
2. **Material/render path:** current runtime support includes vertex color, UV0 and base-color factors/textures. Metallic/roughness PBR lighting, normal/emissive maps, alpha modes and authored animation clips remain pending; unsupported features must continue to fall back safely.
3. **First in-game cars:** package the Centenario and V12 at the documented Android asset paths. Bounds fitting and V12 wheel-node roll/front steering are implemented in code, but must be visually checked on an Android device. The Centenario authored animation clip and suspension-node motion are not yet played.
4. **Performance tiers:** produce high/medium/low LODs, use mipmaps, reduce draw calls by grouping compatible materials, and compress textures for the target GPU. OpenGL ES 3.0 guarantees ETC2/EAC; ASTC must be selected only after checking device support.
5. **City dressing:** convert a small, curated subset from the two city packs; prefer instancing for repeated props, add simple collision proxies, and keep distant scenery at lower detail.
6. **Audio and atmosphere:** add licensed engine, tire, road, and ambience sounds; then add environment lighting, day/night and weather as independent tested features.

## Acceptance gates

- A valid packaged GLB loads without crashing and reports useful parser errors for malformed files; a missing/invalid model leaves the procedural fallback playable.
- Scene node transforms and mesh bounds are preserved; the car is upright, correctly scaled, and aligned with the existing vehicle coordinate system.
- Base-color textures appear correctly; missing/unsupported texture or material features use a documented fallback.
- V12 named wheel meshes rotate and front wheels steer around their imported pivots without breaking the source model hierarchy; validate pivot placement visually on a device.
- GL resources are released and rebuilt correctly on EGL context loss.
- Low/Medium/High/Extreme settings change real renderer budgets (LOD, texture resolution, view distance, shadows/effects), not just labels.
- Native regression tests remain green; Android/device visual and thermal checks happen before the next APK milestone.

## Packaging policy

Do not add all source ZIPs or every raw model to the application. Keep source archives outside the runtime asset bundle; convert only selected assets into optimized game-ready files. A large APK is acceptable when its content is genuinely used, but APK size is not itself a quality target. Intermediate feature commits do not require an APK build.


## Implemented importer foundation

The GLB parser is in app/src/main/cpp/gltf_asset.* and its upstream dependency/license are in app/src/main/cpp/third_party. It is deliberately a CPU data layer at this stage: it does not decode embedded image bytes, upload GPU textures, render PBR materials, or play animation clips. Native regression coverage builds a synthetic binary GLB and verifies indexed geometry, node translation, material factors, bounds, generated normals, and rejection of invalid input.


## Embedded image stage

- [x] GLB CPU import preserves embedded image bytes, MIME types, texture-to-image mapping, and base-color texture references.
- [x] Vendor stb_image v2.34 (public domain) and add a bounds-checked RGBA decoder with host tests.
- [x] Connect decoded base-color textures to Android OpenGL ES 3.0 GPU resources and the vehicle material shader.
- [ ] Add PBR lighting, alpha modes, normal/emissive maps and authored animation playback.


## Android runtime bridge

- [x] Java passes a retained Android AssetManager handle into native code before the GL surface starts.
- [x] Native code supports the Centenario (slot 0) and V12 Goblin (slot 1) at their documented Android assets paths, reads the selected model with a 128 MiB size guard, parses it through cgltf, decodes embedded images, uploads indexed mesh buffers/base-color textures, and draws it in the selected slot.
- [x] V12 named wheel nodes are mapped to GPU primitives for pivot-based wheel roll and front steering.
- [x] The current procedural vehicle remains the fallback whenever the GLB is absent or fails parsing/upload. EGL context recreation releases GPU buffers/textures and re-uploads from retained CPU data.
- [ ] The Centenario and V12 binary files are not yet committed under their Android assets paths; until those binaries are packaged, the game will continue to show procedural fallbacks. Android/device visual verification is still required.

## User-supplied NEXUS Racing asset intake (integration targets)

The Android renderer uses a bounded single-GLB cache for detailed vehicles and the garage showcase. Place optimized binary models at these exact paths before packaging:

| User model | Runtime path | Intended use |
|---|---|---|
| Lamborghini Centenario | `app/src/main/assets/models/lamborghini_centenario_lp-770_interior_sdc.glb` | Detailed vehicle slot 0 |
| V12 Goblin supercar | `app/src/main/assets/models/fictional_supercar_-_v12_goblin.glb` | Detailed vehicle slot 1; named wheel nodes are used where recognized |
| Bren MK II | `app/src/main/assets/models/arsenal/bren_mk_2.glb` | 3D garage arsenal showcase |
| Gewehr 43 | `app/src/main/assets/models/arsenal/gewehr_43.glb` | On-foot held weapon model and garage showcase; procedural weapon remains as fallback |
| MP40 | `app/src/main/assets/models/arsenal/low_poly_mp40-gun_for_mobile__indie_games.glb` | 3D garage arsenal showcase |
| V6 engine | `app/src/main/assets/models/vehicle/car_engine.glb` | 3D garage component showcase; not yet a simulated engine part |
| Essenza steering wheel | `app/src/main/assets/models/vehicle/race_steering_wheel_-_lamborghini_essenza_scv12.glb` | 3D garage component showcase; not yet attached to cockpit steering animation |

The renderer switches the cached imported model on the OpenGL render thread: it loads the selected car while driving and the Gewehr 43 while on foot. It keeps the procedural car/weapon fallback if an optional file is absent or rejected. The two component models are currently preview assets only; attaching them to a vehicle interior requires model-specific anchor transforms and is not claimed by this intake step. Large source archives are not copied wholesale into the APK: only selected, validated, optimized runtime assets should ship.
