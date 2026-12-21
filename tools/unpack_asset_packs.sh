#!/usr/bin/env bash
# Extrai pacotes de assets enviados pelo usuario (assets-pack/*.zip, *.tar.xz, *.tar.gz)
# na raiz do repositorio. Os pacotes usam o layout app/src/main/assets/... e app/src/main/res/...
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
PACK_DIR="$ROOT/assets-pack"
count=0
if [ -d "$PACK_DIR" ]; then
  shopt -s nullglob
  # Reassemble binary parts uploaded through the GitHub web UI (25 MB per-file limit).
  for first in "$PACK_DIR"/*.zip.part-00; do
    base="${first%.part-00}"
    joined="$(mktemp "${TMPDIR:-/tmp}/nexus-assets.XXXXXX.zip")"
    for part in "$base".part-*; do cat "$part" >> "$joined"; done
    unzip -tq "$joined"
    echo "Reassembled and extracting $(basename "$base")"
    unzip -q -o "$joined" -d "$ROOT"
    rm -f "$joined"
    count=$((count+1))
  done
  for f in "$PACK_DIR"/*.zip; do
    echo "Extraindo $f"; unzip -q -o "$f" -d "$ROOT"; count=$((count+1))
  done
  for f in "$PACK_DIR"/*.tar.xz "$PACK_DIR"/*_tar.xz "$PACK_DIR"/*.tar.gz "$PACK_DIR"/*.tgz; do
    echo "Extraindo $f"; tar -xf "$f" -C "$ROOT"; count=$((count+1))
  done
fi
echo "Pacotes de assets extraidos: $count"
find "$ROOT/app/src/main/assets/models" -name '*.glb' -printf '%s %p\n' 2>/dev/null | sort -k2 | sed "s#$ROOT/##" || true
