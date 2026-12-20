#!/usr/bin/env python3
"""Read-only GLB/ZIP asset inventory for NEXUS RACING.

Examples:
    python tools/audit_glb_assets.py car.glb city-kit.zip
    python tools/audit_glb_assets.py assets/models/*.glb
"""
from __future__ import annotations

import argparse
import json
import struct
import zipfile
from pathlib import Path
from typing import Any

GLB_MAGIC = b"glTF"
JSON_CHUNK = b"JSON"
MAX_JSON_CHUNK = 64 * 1024 * 1024
MODEL_SUFFIXES = {".glb", ".gltf", ".fbx", ".obj", ".blend", ".dae"}
TEXTURE_SUFFIXES = {".png", ".jpg", ".jpeg", ".tga", ".tif", ".tiff", ".webp", ".exr"}


def read_glb(path: Path) -> dict[str, Any]:
    size = path.stat().st_size
    with path.open("rb") as stream:
        header = stream.read(12)
        if len(header) != 12:
            raise ValueError("truncated GLB header")
        magic, version, declared_length = struct.unpack("<4sII", header)
        if magic != GLB_MAGIC or version != 2:
            raise ValueError("not a glTF 2.0 binary GLB")
        if declared_length != size:
            raise ValueError(f"declared length {declared_length} differs from file size {size}")

        gltf = None
        consumed = 12
        while consumed < size:
            chunk_header = stream.read(8)
            if len(chunk_header) != 8:
                raise ValueError("truncated GLB chunk header")
            chunk_length, chunk_type = struct.unpack("<I4s", chunk_header)
            consumed += 8
            if chunk_length > size - consumed:
                raise ValueError("GLB chunk exceeds file boundary")
            if chunk_type == JSON_CHUNK:
                if chunk_length > MAX_JSON_CHUNK:
                    raise ValueError("JSON chunk exceeds safety limit")
                raw = stream.read(chunk_length)
                gltf = json.loads(raw.decode("utf-8").rstrip("\x00 \t\r\n"))
            else:
                stream.seek(chunk_length, 1)
            consumed += chunk_length

        if consumed != size or not isinstance(gltf, dict):
            raise ValueError("GLB has no valid JSON chunk")

    accessors = gltf.get("accessors", [])
    triangle_count = 0
    for mesh in gltf.get("meshes", []):
        for primitive in mesh.get("primitives", []):
            if primitive.get("mode", 4) != 4:
                continue
            accessor_index = primitive.get("indices")
            if accessor_index is None:
                accessor_index = primitive.get("attributes", {}).get("POSITION")
            if isinstance(accessor_index, int) and 0 <= accessor_index < len(accessors):
                triangle_count += int(accessors[accessor_index].get("count", 0)) // 3

    asset = gltf.get("asset", {})
    extras = asset.get("extras", {}) if isinstance(asset, dict) else {}
    return {
        "file": path.name,
        "bytes": size,
        "version": asset.get("version"),
        "title": extras.get("title"),
        "author": extras.get("author"),
        "license": extras.get("license"),
        "source": extras.get("source"),
        "meshes": len(gltf.get("meshes", [])),
        "nodes": len(gltf.get("nodes", [])),
        "materials": len(gltf.get("materials", [])),
        "images": len(gltf.get("images", [])),
        "textures": len(gltf.get("textures", [])),
        "animations": len(gltf.get("animations", [])),
        "skins": len(gltf.get("skins", [])),
        "triangles_estimate": triangle_count,
        "extensions_used": gltf.get("extensionsUsed", []),
        "license_warning": not bool(extras.get("license")),
    }


def read_zip(path: Path) -> dict[str, Any]:
    with zipfile.ZipFile(path) as archive:
        members = archive.infolist()
        names = [item.filename for item in members if not item.is_dir()]
        models = [name for name in names if Path(name).suffix.lower() in MODEL_SUFFIXES]
        textures = [name for name in names if Path(name).suffix.lower() in TEXTURE_SUFFIXES]
        license_names = [
            name for name in names
            if any(token in Path(name).name.lower() for token in ("license", "licence", "readme", "eula"))
        ]
        license_previews = {}
        for name in license_names[:8]:
            info = archive.getinfo(name)
            if info.file_size <= 256_000:
                license_previews[name] = archive.read(name).decode("utf-8", errors="replace")[:5000]
        return {
            "file": path.name,
            "bytes": path.stat().st_size,
            "members": len(names),
            "model_files": len(models),
            "texture_files": len(textures),
            "license_documents": license_names,
            "license_previews": license_previews,
        }


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("paths", nargs="+", type=Path)
    args = parser.parse_args()
    failed = False
    for path in args.paths:
        try:
            if path.suffix.lower() == ".glb":
                report = read_glb(path)
            elif path.suffix.lower() == ".zip":
                report = read_zip(path)
            else:
                report = {"file": path.name, "bytes": path.stat().st_size,
                          "note": "format not parsed; check its source and license manually"}
            print(json.dumps(report, ensure_ascii=False, indent=2))
        except (OSError, ValueError, zipfile.BadZipFile, json.JSONDecodeError) as exc:
            failed = True
            print(json.dumps({"file": path.name, "error": str(exc)}, ensure_ascii=False))
    return 1 if failed else 0


if __name__ == "__main__":
    raise SystemExit(main())
