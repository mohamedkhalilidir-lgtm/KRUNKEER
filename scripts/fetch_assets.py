#!/usr/bin/env python3
"""
fetch_assets.py — Optional. Fetches a permissive-licensed sans-serif for
the UI text. If your network is offline, the project still builds; the UI
falls back to a system font via ImGui's "Fonts" subsystem.
"""
from pathlib import Path
import sys
import urllib.request

ROOT = Path(__file__).resolve().parents[1]
ASSETS = ROOT / "assets"
ASSETS.mkdir(parents=True, exist_ok=True)

SOURCES = {
    "Roboto-Regular.ttf":
        "https://github.com/google/fonts/raw/main/apache/roboto/Roboto%5Bwdth,wght%5D.ttf",
}


def main() -> int:
    for name, url in SOURCES.items():
        target = ASSETS / name
        if target.exists():
            print(f"{target} already present.")
            continue
        try:
            print(f"Downloading {name}…")
            urllib.request.urlretrieve(url, target)
        except Exception as e:
            print(f"Could not fetch {name}; UI will use fallback. ({e})")
    return 0


if __name__ == "__main__":
    sys.exit(main())
