"""Checks sprites against src/core/anims.def, and docs/ART_ASSETS.md against the same table.

Usage: python tools/check_art.py [folder with PNG files]
"""
import re
import sys
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parent.parent
ANIM = re.compile(r'^ANIM\((\w+),\s*"(\w+)",\s*(\d+),\s*([\d.]+),\s*(true|false),\s*(\d+),\s*(\d+),\s*(\d+)\)', re.M)


def table():
    text = (ROOT / "src/core/anims.def").read_text(encoding="utf-8")
    return {m[2]: {"frames": int(m[3]), "cell": int(m[6]), "foot": int(m[8])} for m in ANIM.finditer(text)}


def main():
    folder = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / "assets/sprites"
    anims = table()
    errors, warnings = [], []

    for name, a in anims.items():
        path = folder / f"{name}.png"
        if not path.exists():
            errors.append(f"{name}: missing")
            continue
        img = Image.open(path).convert("RGBA")
        want = (a["cell"] * a["frames"], a["cell"])
        if img.size != want:
            errors.append(f"{name}: is {img.size[0]}x{img.size[1]}, must be {want[0]}x{want[1]}")
            continue
        alpha = img.getchannel("A")
        if any(alpha.histogram()[1:255]):
            warnings.append(f"{name}: has half-transparent pixels")
        for i in range(a["frames"]):
            box = alpha.crop((i * a["cell"], 0, (i + 1) * a["cell"], a["cell"])).getbbox()
            if not box:
                warnings.append(f"{name}: frame {i + 1} is empty")
            elif name.startswith(("cat_", "pot_")) and box[3] > a["foot"]:
                warnings.append(f"{name}: frame {i + 1} goes below row {a['foot'] - 1}")

    doc = (ROOT / "docs/ART_ASSETS.md").read_text(encoding="utf-8")
    listed = {m[1]: (int(m[2]), int(m[3])) for m in re.finditer(r"- \[.\] `(\w+)\.png` (\d+)×(\d+)", doc)}
    for name, a in anims.items():
        if listed.get(name) != (a["cell"] * a["frames"], a["cell"]):
            errors.append(f"docs/ART_ASSETS.md: {name} is missing or has a different size")
    for name in listed.keys() - anims.keys():
        errors.append(f"docs/ART_ASSETS.md: {name} is not used by the game")

    for w in warnings:
        print("warning:", w)
    for e in errors:
        print("ERROR:  ", e)
    print(f"{len(anims)} files, {sum(a['frames'] for a in anims.values())} frames, "
          f"{len(errors)} errors, {len(warnings)} warnings")
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
