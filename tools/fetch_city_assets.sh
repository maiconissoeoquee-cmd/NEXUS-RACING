#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
OUT="$ROOT/app/src/main/assets/models/city"
REV="4545073dfe82620e6ebaf4173121d79f39f48e3f"
BASE="https://raw.githubusercontent.com/kayquer/kit-cidade-lowpoly/$REV/models"

mkdir -p "$OUT"

download() {
    local output="$1"
    local source="$2"
    local destination="$OUT/$output"
    curl --fail --silent --show-error --location --retry 3 \
        "$BASE/$source" --output "$destination"
    test -s "$destination"
}

download apartment_block.glb residencial/predio_apartamentos.glb
download highrise.glb residencial/predio_alto.glb
download corner_shop.glb comercial/loja_esquina.glb
download traffic_light.glb mobiliario/semaforo.glb
download street_light.glb mobiliario/poste_luz.glb
download bench.glb mobiliario/banco_praca.glb
download trash_bin.glb mobiliario/lixeira.glb
download bus_stop.glb mobiliario/ponto_onibus.glb

TRAFFIC_OUT="$ROOT/app/src/main/assets/models/traffic"
mkdir -p "$TRAFFIC_OUT"
download_traffic() {
    local output="$1"
    local source="$2"
    curl --fail --silent --show-error --location --retry 3 \
        "$BASE/veiculos/$source" --output "$TRAFFIC_OUT/$output"
    test -s "$TRAFFIC_OUT/$output"
}
download_traffic car.glb carro.glb
download_traffic electric_car.glb carro_eletrico.glb
download_traffic taxi.glb taxi.glb
download_traffic ambulance.glb ambulancia.glb
download_traffic bus.glb onibus.glb
download_traffic truck.glb caminhao.glb

printf 'Downloaded %s CC0 city GLBs and %s CC0 traffic vehicle GLBs\n' \
    "$(find "$OUT" -maxdepth 1 -name '*.glb' | wc -l)" \
    "$(find "$TRAFFIC_OUT" -maxdepth 1 -name '*.glb' | wc -l)"
