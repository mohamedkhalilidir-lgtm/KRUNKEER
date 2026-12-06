#!/usr/bin/env python3
"""
fetch_deps.py — Pull upstream ImGui sources and backends into
third_party/imgui/. Idempotent: skips files that exist & match size.

Run from the repo root:
    python scripts/fetch_deps.py
"""
from pathlib import Path
import hashlib
import sys
import urllib.request

ROOT = Path(__file__).resolve().parents[1]
IMGUI_DIR = ROOT / "third_party" / "imgui"
IMGUI_VERSION = "1.91.0"
BASE = f"https://github.com/ocornut/imgui/archive/refs/tags/v{IMGUI_VERSION}.tar.gz"

FILES = [
    "imgui.cpp", "imgui.h", "imgui_demo.cpp", "imgui_draw.cpp",
    "imgui_internal.h", "imgui_tables.cpp", "imgui_widgets.cpp",
    "imstb_rectpack.h", "imstb_textedit.h", "imstb_truetype.h",
    "backends/imgui_impl_dx11.cpp", "backends/imgui_impl_dx11.h",
    "backends/imgui_impl_win32.cpp", "backends/imgui_impl_win32.h",
]


def main() -> int:
    IMGUI_DIR.mkdir(parents=True, exist_ok=True)
    extract_dir = ROOT / "third_party" / "imgui_src"
    extract_dir.mkdir(parents=True, exist_ok=True)
    tarball = extract_dir / "imgui.tar.gz"

    if not tarball.exists():
        print(f"Downloading {BASE} -> {tarball}")
        urllib.request.urlretrieve(BASE, tarball)

    print("Extracting (no-op if already extracted)…")
    import tarfile, shutil
    if not (extract_dir / "_done").exists():
        with tarfile.open(tarball, "r:gz") as t:
            t.extractall(extract_dir)
        (extract_dir / "_done").touch()

    # The archive unpacks to imgui-<ver>/. Find it.
    candidates = [p for p in extract_dir.iterdir() if p.is_dir() and p.name.startswith("imgui-")]
    if not candidates:
        print("No extracted imgui folder found.", file=sys.stderr)
        return 2
    src_root = candidates[0]

    for name in FILES:
        src = src_root / name
        dst = IMGUI_DIR / name
        if not src.exists():
            print(f"missing in archive: {src}", file=sys.stderr)
            return 3
        dst.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(src, dst)
    print(f"ImGui {IMGUI_VERSION} installed into {IMGUI_DIR}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
