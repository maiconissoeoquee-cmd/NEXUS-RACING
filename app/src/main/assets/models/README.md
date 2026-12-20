# Vehicle model assets

The native renderer supports two optional GLB vehicle slots:

1. models/lamborghini_centenario_lp-770_interior_sdc.glb — primary Centenario LP-770 (slot 0).
2. models/fictional_supercar_-_v12_goblin.glb — secondary V12 Goblin (slot 1). The importer recognizes its car_wheel_FL, car_wheel_FR, car_wheel_BL, and car_wheel_BR wheel nodes for rolling animation and front steering.

Place the licensed files in this directory using the exact names above. The renderer loads only the currently selected detailed model to limit simultaneous CPU/GPU memory use. If a file is absent, malformed, or fails GPU upload, the matching procedural vehicle remains available as a fallback.

The supplied Centenario and V12 models are recorded as CC BY 4.0 in the repository-level ASSET_CREDITS.md. Preserve creator/source attribution and indicate modifications in release credits before distributing builds. Keep source ZIP archives and unrelated assets outside the runtime asset bundle.

## Beta packaging status

The GLB importer and Android AssetManager bridge are present, but the licensed Centenario and V12 binary files must be included at the exact paths above for the detailed models to appear in a build. Without those files, the game intentionally shows its procedural fallbacks. Do not treat the optional engine-only GLB as a complete vehicle model.


## Optional arsenal showcase

The garage can also display three static models under `models/arsenal/`:
- `bren_mk_2.glb`
- `gewehr_43.glb`
- `low_poly_mp40-gun_for_mobile__indie_games.glb`

The optimized archive is distributed separately as `nexus-racing-arsenal-0.3.zip`. Copy its three GLBs into this directory before building. The garage's ARSENAL button only displays the models; no firing or combat features are implemented. See repository `ASSET_CREDITS.md`.


## Beta package
The prepared beta archive (not yet committed to this repository) contains the optimized V12 Goblin exterior to models/fictional_supercar_-_v12_goblin.glb and three Downtown City buildings to models/city/mega_building_large.glb, mega_building_medium.glb, and mega_building_small.glb from tools/assets/NEXUS-RACING-BETA-ASSETS.tar.xz. Run bash tools/prepare_beta_assets.sh before a local Android build. The V12 is selected as the first-run default; it preserves the four named wheel nodes for rolling and front-steering animation.
