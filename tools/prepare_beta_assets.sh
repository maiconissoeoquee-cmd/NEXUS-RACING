#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
ARCHIVE="$ROOT/tools/assets/NEXUS-RACING-BETA-ASSETS.tar.xz"
test -s "$ARCHIVE"
tar -xJf "$ARCHIVE" -C "$ROOT"
CAR="$ROOT/app/src/main/assets/models/fictional_supercar_-_v12_goblin.glb"
test -s "$CAR"
for model in mega_building_large mega_building_medium mega_building_small; do
  test -s "$ROOT/app/src/main/assets/models/city/$model.glb"
done
printf "Beta assets ready: V12 Goblin + 3 Downtown City building variants\\n"
