# NEXUS RACING — Asset credits

This file records third-party assets considered for inclusion. Only assets with a documented license may enter a distributable build. Required attribution must also appear in the in-game Credits screen.

## Vehicle and garage assets

### Lamborghini Centenario LP-770 Interior SDC
- Author: SDC PERFORMANCE
- Source: https://sketchfab.com/3d-models/lamborghini-centenario-lp-770-interior-sdc-d679af35b5694301a185c7454a700c73
- License recorded in the downloaded GLB: CC BY 4.0
- Attribution: "Lamborghini Centenario LP-770 Interior SDC — SDC PERFORMANCE — CC BY 4.0"
- Planned use: primary detailed player vehicle, after conversion, optimization, and runtime validation.

### Fictional supercar — V12 Goblin
- Author: ollitei
- Source: https://sketchfab.com/3d-models/fictional-supercar-v12-goblin-0a20e49ad5774d778567cb5c3f345786
- License recorded in the downloaded GLB: CC BY 4.0
- Attribution: "Fictional supercar — V12 Goblin — ollitei — CC BY 4.0"
- Planned use: secondary vehicle and wheel/suspension animation test. The author's model description says it has no interior.

### Car Engine
- Author: Davetheconqueror
- Source: https://sketchfab.com/3d-models/car-engine-c85c6c4fbf9e43cf8a71d2280a841d29
- License recorded in the downloaded GLB and source listing: CC BY 4.0
- Attribution: "Car Engine — Davetheconqueror — CC BY 4.0"
- Planned use: optional close-up garage/showcase detail only; its geometry is too dense for repeated track-side placement.

### Race Steering wheel — Lamborghini Essenza SCV12
- Author recorded in the downloaded GLB: SDC PERFORMANCE
- Source: https://sketchfab.com/3d-models/race-steering-wheel-lamborghini-essenza-scv12-7fd7543c58994fd09344d761978eecfa
- License recorded in the downloaded GLB: CC BY 4.0
- Attribution, subject to final source-page check: "Race Steering wheel — Lamborghini Essenza SCV12 — SDC PERFORMANCE — CC BY 4.0"
- Planned use: cockpit detail after attribution confirmation and geometry optimization.

## Environment asset packs

### Downtown City MegaKit — Standard FREE version
- Creator: Quaternius
- License: CC0 1.0 Universal, as stated in License_Standard.txt inside the supplied ZIP.
- Planned use: selected city buildings and props. The Standard package is a subset of the creator's larger paid/source package; only files present in the supplied archive are available.

### Kenney City Kit Roads 1.1
- Creator: Kenney
- License: CC0, as stated in License.txt inside the supplied ZIP.
- Planned use: road props, signs, barriers, and other appropriate roadside assets.

## Environment asset provenance

### Docklands 02 4K EXR
- Creator: Savva Zakharov
- Source: https://polyhaven.com/a/docklands_02
- License: CC0, as listed on the original Poly Haven asset page.
- Status: inspected and license verified; not yet converted to a runtime panorama or packaged in the Android asset bundle.
- Planned use: optional background/environment reference for the urban region after conversion to a compact mobile-friendly texture.

## Distribution rules

- Keep this file and the in-game Credits screen synchronized.
- Preserve author names, source links, and license notices when modifying assets.
- CC BY assets require appropriate attribution and an indication of changes when modified.
- CC0 assets do not require attribution, but creator credit is retained here for provenance.
- Do not ship a file whose license or origin is unclear.


## Runtime code dependencies

- cgltf 1.15 — MIT; see app/src/main/cpp/third_party/CGLTF_LICENSE.txt.
- stb_image v2.34 — public domain; see app/src/main/cpp/third_party/STB_IMAGE_NOTICE.txt and the retained upstream header.


## Static arsenal showcase models
- **Bren Mk 2** — author Shorty_Digitan; CC BY 4.0; source: https://sketchfab.com/3d-models/bren-mk-2-49cdc2f6f7054083a448fe54b9c07123
- **Gewehr 43** — author Losss; CC BY-SA 4.0; source: https://sketchfab.com/3d-models/gewehr-43-0e0b22d20bc2468f8429735b73fdc6ea
- **Low Poly MP40-Gun for Mobile & Indie Games** — author nanan; CC BY 4.0; source: https://sketchfab.com/3d-models/low-poly-mp40-gun-for-mobile-indie-games-236289b1fd994a7988bdf09715708417

The packaged copies preserve mesh geometry, node hierarchy and base-color appearance. Opaque base-color textures are reduced to 512 px / JPEG quality 82 for mobile package size. Unsupported normal, occlusion and metallic-roughness texture maps are omitted because the current renderer does not implement those channels. The models are displayed as static collection items only; no combat mechanics are present.


## CC0 Brazilian city kit — runtime GLB assets
- Creators/authors: Kayque Rotondo and Cláudia Dias Roxinol.
- Source: https://github.com/kayquer/kit-cidade-lowpoly
- Pinned source revision: 4545073dfe82620e6ebaf4173121d79f39f48e3f
- License: CC0 1.0 Universal (verified in the repository LICENSE and CITATION.cff).
- Runtime models: apartment block, high-rise, corner shop, traffic light, street light, park bench, sidewalk bin and bus stop shelter.
- Build integration: tools/fetch_city_assets.sh downloads these eight GLBs from the pinned revision into app/src/main/assets/models/city. The renderer converts their GLB material colors and triangle geometry into streamed city-chunk meshes and retains procedural fallbacks.

## CC0 traffic vehicles — Brazilian city kit
- Source: https://github.com/kayquer/kit-cidade-lowpoly
- Pinned source revision: 4545073dfe82620e6ebaf4173121d79f39f48e3f
- License: CC0 1.0 Universal.
- Runtime GLBs: hatchback, electric car, taxi, ambulance, bus and truck.


## NEXUS RACING beta — supplied V12 and Downtown City MegaKit
- **Fictional supercar — V12 Goblin** — author ollitei; source: https://sketchfab.com/3d-models/fictional-supercar-v12-goblin-0a20e49ad5774d778567cb5c3f345786; CC BY 4.0. Packaged as a mobile-optimized GLB: unused texture channels removed, body diffuse map resampled and converted to JPEG, tire/body/glass/trim materials mapped to glTF metallic-roughness PBR. Wheel nodes are retained for steering and rolling animation.
- **Downtown City MegaKit — Building Large 2, Building Medium 2, Building Small 1** — creator Quaternius; Standard FREE pack; CC0 1.0 Universal, license included in the user-supplied archive. Models are packaged as optimized GLBs with base-color-only textures and compact vertex attributes.
- Changes: model geometry and source hierarchy retained; unused shadow mesh and unsupported material maps omitted from the beta car, and unsupported normal/ORM maps omitted from the city building exports. The game uses the optimized copies in the beta build.
