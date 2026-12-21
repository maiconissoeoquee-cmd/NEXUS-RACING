#!/usr/bin/env bash
# Extrai pacotes de assets enviados pelo usuario (assets-pack/*.zip, *.tar.xz, *.tar.gz)
# na raiz do repositorio. Os pacotes usam o layout app/src/main/assets/... e app/src/main/res/...
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
PACK_DIR="$ROOT/assets-pack"
count=0
if [ -d "$PACK_DIR" ]; then
  shopt -s nullglob
  for f in "$PACK_DIR"/*.zip; do
    echo "Extraindo $f"; unzip -q -o "$f" -d "$ROOT"; count=$((count+1))
  done
  for f in "$PACK_DIR"/*.tar.xz "$PACK_DIR"/*_tar.xz "$PACK_DIR"/*.tar.gz "$PACK_DIR"/*.tgz; do
    echo "Extraindo $f"; tar -xf "$f" -C "$ROOT"; count=$((count+1))
  done
fi
echo "Pacotes de assets extraidos: $count"
find "$ROOT/app/src/main/assets/models" -name '*.glb' -printf '%s %p\n' 2>/dev/null | sort -k2 | sed "s#$ROOT/##" || true
