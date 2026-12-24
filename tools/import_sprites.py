"""Turns pictures made by an image generator into sprite sheets for the game.

Usage: python tools/import_sprites.py <folder with pictures> [--out <folder>] [--only cat_sit] [--size 1.1]
       python tools/import_sprites.py --guides     redraws docs/gemini/guides from assets/sprites

Each picture is named after its sprite (cat_sit.png, .jpg or .webp) and holds the frames in the grid of
its guide, on flat green or on a transparent background. Size and position are taken from the guide.
The cat always comes out in pure black and white. ref_pot and ref_ball in the same folder give the
colours of the pot and the ball.
icon_large and icon_small become the app icon files.
"""
import argparse
import sys
from pathlib import Path

import numpy as np
from PIL import Image

from check_art import ANIM, ROOT

GUIDES = ROOT / "docs/gemini/guides"
GREEN = (0, 255, 0)
SS = 4  # samples per sprite pixel and axis
# frames: columns, rows, picture width, height
GRIDS = {1: (1, 1, 1024, 1024), 2: (2, 1, 1536, 1024), 3: (3, 1, 1680, 720), 4: (2, 2, 1024, 1024),
         5: (3, 2, 1536, 1024), 6: (3, 2, 1536, 1024), 8: (4, 2, 1792, 1008)}
BLACK_WHITE = np.array([[0.0, 0.0, 0.0], [255.0, 255.0, 255.0]])
COLOURS = {"pot": 12, "ball": 5}
FREE = ("smoke", "sparkle", "laser_dot")  # centred in the frame, no outline
MIXED = {"cat_hold_ball": "ball", "pot_peek": "pot"}  # the cat together with something in colour


def table():
    text = (ROOT / "src/core/anims.def").read_text(encoding="utf-8")
    return {m[2]: (int(m[3]), float(m[4]), int(m[6])) for m in ANIM.finditer(text)}


def zoom(cw, ch, cell):
    return int(min(cw, ch) * 0.86) // cell  # leaves a gap between the frames


def make_guides():
    GUIDES.mkdir(parents=True, exist_ok=True)
    for name, (frames, _, cell) in table().items():
        cols, rows, w, h = GRIDS[frames]
        cw, ch = w // cols, h // rows
        k = zoom(cw, ch, cell)
        strip = Image.open(ROOT / f"assets/sprites/{name}.png").convert("RGBA")
        page = Image.new("RGB", (w, h), GREEN)
        for i in range(frames):
            frame = strip.crop((i * cell, 0, (i + 1) * cell, cell)).resize((cell * k, cell * k), Image.NEAREST)
            page.paste(frame, (i % cols * cw + (cw - cell * k) // 2, i // cols * ch + (ch - cell * k) // 2), frame)
        page.save(GUIDES / f"{name}.png", optimize=True)


def guide_frames(name, frames, cell):
    """The guide's opaque pixels, back at sprite size."""
    cols, rows, w, h = GRIDS[frames]
    cw, ch = w // cols, h // rows
    k = zoom(cw, ch, cell)
    page = np.asarray(Image.open(GUIDES / f"{name}.png").convert("RGB")).astype(int)
    out = []
    for i in range(frames):
        x, y = i % cols * cw + (cw - cell * k) // 2, i // cols * ch + (ch - cell * k) // 2
        out.append((page[y + k // 2:y + cell * k:k, x + k // 2:x + cell * k:k] != GREEN).any(axis=2))
    return out


def inner(mask, n):
    for _ in range(n):
        p = np.pad(mask, 1)
        mask = mask & p[:-2, 1:-1] & p[2:, 1:-1] & p[1:-1, :-2] & p[1:-1, 2:]
    return mask


def load(path):
    """Colours and opaque mask. Green is removed unless the picture is transparent already."""
    img = Image.open(path).convert("RGBA")
    a = np.asarray(img).astype(np.float32)
    rgb, alpha = a[..., :3], a[..., 3]
    if (alpha < 128).mean() > 0.05:
        return rgb, alpha >= 128
    edge = np.concatenate([rgb[0], rgb[-1], rgb[:, 0], rgb[:, -1]])
    back = np.median(edge, axis=0)
    excess = rgb[..., 1] - np.maximum(rgb[..., 0], rgb[..., 2])
    back_excess = back[1] - max(back[0], back[2])
    if back_excess < 80:
        raise ValueError("the background is neither flat green nor transparent")
    mask = excess < back_excess * 0.4
    # Green that bled into the edges
    edge = mask & ~inner(mask, max(2, mask.shape[1] // 400))
    rgb[..., 1] = np.where(edge, np.minimum(rgb[..., 1], np.maximum(rgb[..., 0], rgb[..., 2])), rgb[..., 1])
    return rgb, mask


def cut(empty_count, near, reach):
    """The emptiest line around the expected border between two frames."""
    lo, hi = int(near - reach), int(near + reach)
    part = empty_count[lo:hi]
    best = np.flatnonzero(part == part.min()) + lo
    return int(best[np.argmin(abs(best - near))]), int(part.min())


def split(mask, frames):
    cols, rows, _, _ = GRIDS[frames]
    h, w = mask.shape
    notes = []

    def borders(count, n, size):
        lines = [0]
        for i in range(1, n):
            at, filled = cut(count, size * i / n, size / n * 0.25)
            if filled > size * 0.004:
                notes.append("frames touch each other, so something is cut off")
            lines.append(at)
        return lines + [size]

    ys = borders(mask.sum(axis=1), rows, h)
    boxes = []
    for r in range(rows):
        xs = borders(mask[ys[r]:ys[r + 1]].sum(axis=0), cols, w)
        boxes += [(xs[c], ys[r], xs[c + 1], ys[r + 1]) for c in range(cols)]
    for x0, y0, x1, y1 in boxes[frames:]:
        if mask[y0:y1, x0:x1].mean() > 0.01:
            notes.append(f"more than {frames} frames drawn, the extra ones are ignored")
    return boxes[:frames], notes


def merge(colour, count, i, j):
    colour[i] = (colour[i] * count[i] + colour[j] * count[j]) / (count[i] + count[j])
    count[i] += count[j]
    return np.delete(colour, j, 0), np.delete(count, j)


def make_palette(rgb, mask, n):
    """n colours or fewer. Small but distinct ones, such as the gold dots on the pot, survive."""
    step = max(2, mask.shape[1] // 800)  # less than half a sprite pixel
    core = inner(mask, step)
    soft = rgb.copy()
    # Only flat areas count: the blur between two colours is not a colour of its own
    flat = core.copy()
    for axis in (0, 1):
        for d in (-step, step):
            moved = np.roll(rgb, d, axis)
            flat &= abs(rgb - moved).max(axis=2) < 48
            soft += moved
    area = next(m for m in (flat, core, mask) if m.sum() > 500 or m is mask)
    px = (soft / 5 if area is flat else rgb)[area]

    bins = (px // 12).astype(int) @ (1, 32, 1024)
    _, index, count = np.unique(bins, return_inverse=True, return_counts=True)
    colour = np.stack([np.bincount(index, px[:, c]) for c in range(3)], axis=1) / count[:, None]
    keep = np.argsort(-count)[:400]
    colour, count = colour[keep], count[keep].astype(float)
    while len(colour) > 1:  # shades that look the same
        d = ((colour[:, None] - colour[None]) ** 2).sum(axis=2)
        np.fill_diagonal(d, np.inf)
        i, j = np.unravel_index(np.argmin(d), d.shape)
        if d[i, j] > 28 ** 2:
            break
        colour, count = merge(colour, count, i, j)
    keep = count > count.sum() * 0.0008
    colour, count = colour[keep], count[keep]
    while len(colour) > n:
        d = ((colour[:, None] - colour[None]) ** 2).sum(axis=2)
        d *= np.minimum(count[:, None], count[None]) ** 0.35
        np.fill_diagonal(d, np.inf)
        colour, count = merge(colour, count, *np.unravel_index(np.argmin(d), d.shape))
    return colour


def nearest(rgb, palette):
    out = np.empty(rgb.shape[:2], dtype=np.int32)
    for y in range(rgb.shape[0]):
        out[y] = ((rgb[y, :, None] - palette[None]) ** 2).sum(axis=2).argmin(axis=1)
    return out


def rim(mask, n):
    """The outermost n pixels of the shape."""
    h, w = mask.shape
    pad, core = np.pad(mask, n), mask
    for y in range(-n, n + 1):
        for x in range(-n, n + 1):
            if x * x + y * y <= n * n + 1:
                core = core & pad[n + y:n + y + h, n + x:n + x + w]
    return mask & ~core


def centre(mask, axis):
    n = mask.sum(axis=1 - axis)
    return float((n * (np.arange(len(n)) + 0.5)).sum() / n.sum())


def extent(mask):
    ys, xs = np.flatnonzero(mask.any(axis=1)), np.flatnonzero(mask.any(axis=0))
    return xs[0], ys[0], xs[-1] + 1, ys[-1] + 1


def draw(rgb, mask, scale, cell, palette, place, outline, line=2):
    """One frame at sprite size. `place` gets the scaled mask and returns its offset in samples.

    outline: "light" for the black cat, "dark" for the rest, "both" for the two together, or None.
    line: its thickness.
    """
    x0, y0, x1, y1 = extent(mask)
    size = (max(1, round((x1 - x0) * scale * SS)), max(1, round((y1 - y0) * scale * SS)))
    m = mask[y0:y1, x0:x1].astype(np.float32)
    small = [np.asarray(Image.fromarray(c).resize(size, Image.BOX))
             for c in [m] + [rgb[y0:y1, x0:x1, i] * m for i in range(3)]]
    solid = small[0] >= 0.5
    colour = np.stack(small[1:], axis=2) / np.maximum(small[0], 1e-3)[..., None]
    index = nearest(colour, palette)
    if outline == "both":  # blurred black and white is grey, and must not become a colour of the pot or ball
        grey = np.ptp(colour, axis=2) < 40
        index[grey] = nearest(colour[grey][None], BLACK_WHITE)[0]  # these two come first in the palette
    index[~solid] = -1

    page = np.full((cell * SS, cell * SS), -1, dtype=np.int32)
    ox, oy = place(solid)
    for y in range(max(0, -oy), min(size[1], cell * SS - oy)):
        a, b = max(0, -ox), min(size[0], cell * SS - ox)
        page[oy + y, ox + a:ox + b] = index[y, a:b]

    # Each sprite pixel takes the most common colour below it.
    blocks = page.reshape(cell, SS, cell, SS).transpose(0, 2, 1, 3).reshape(cell, cell, -1)
    votes = np.stack([(blocks == i).sum(axis=2) for i in range(len(palette))], axis=2).astype(float)
    sums = palette.sum(axis=1)
    dark, light = int(sums.argmin()), int(sums.argmax())
    on = votes.sum(axis=2) >= SS * SS / 2
    share = votes[..., palette.min(axis=1) > 165].sum(axis=2)
    # Thin lines: light ones on the black cat, dark ones on everything else
    votes[..., sums > 200 if outline in ("light", "both") else sums == sums[dark]] *= 1.4
    best = votes.argmax(axis=2)

    pad = np.pad(on, 1)
    around = np.stack([pad[:-2, 1:-1], pad[2:, 1:-1], pad[1:-1, :-2], pad[1:-1, 2:]])
    on &= around.any(axis=0)  # lone pixels
    if outline:
        edge = rim(on, line)
        if outline == "dark":  # shapes as small as sparks keep their colour
            edge &= rim(~(on & ~edge), line + 1)
        best[edge] = light if outline == "light" else dark
        if outline == "both":  # white where the picture has a white line nearby
            pad = np.pad(share, 2)
            near = sum(pad[y:cell + y, x:cell + x] for y in range(5) for x in range(5))
            best[edge & (near > SS * SS * 1.6)] = light
    out = np.zeros((cell, cell, 4), dtype=np.uint8)
    out[on, :3] = np.round(palette[best[on]])
    out[on, 3] = 255
    return out


def find(folder, name):
    return next((p for p in (folder / f"{name}{e}" for e in (".png", ".jpg", ".jpeg", ".webp")) if p.exists()), None)


def palette_for(name, folder, rgb, mask):
    if name.startswith("cat_") and name not in MIXED:
        return BLACK_WHITE, []
    kind = MIXED.get(name) or next((k for k in COLOURS if name.startswith(k + "_")), None)
    if not kind:
        return make_palette(rgb, mask, 10), []
    ref = find(folder, f"ref_{kind}")
    notes = [] if ref else [f"no ref_{kind} picture, so its colours may differ from the other files"]
    shared = make_palette(*(load(ref) if ref else (rgb, mask)), COLOURS[kind])
    if name in MIXED:
        return np.concatenate([BLACK_WHITE, shared]), notes
    # Colours that the reference does not have, such as the flash from the pot
    own = make_palette(rgb, mask, 16)
    new = ((own[:, None] - shared[None]) ** 2).sum(axis=2).min(axis=1) > 70 ** 2
    return np.concatenate([shared, own[new]]), notes


def convert(name, path, folder, frames, cell, size):
    rgb, mask = load(path)
    boxes, notes = split(mask, frames)
    parts = [(rgb[y0:y1, x0:x1], mask[y0:y1, x0:x1]) for x0, y0, x1, y1 in boxes]
    for i, (_, m) in enumerate(parts):
        if m.sum() < 20:
            raise ValueError(f"frame {i + 1} is empty")
    guides = guide_frames(name, frames, cell)
    # The same amount of cat as in the guide, with one scale for all frames.
    scale = (sum(g.sum() for g in guides) / sum(m.sum() for _, m in parts)) ** 0.5 * size
    room = cell - (8 if cell == 128 else 0)
    for (_, m), g in zip(parts, guides):
        x0, y0, x1, y1 = extent(m)
        tall = room if name in FREE else extent(g)[3] - (cell - room) // 2
        scale = min(scale, room / (x1 - x0), tall / (y1 - y0))
    palette, more = palette_for(name, folder, rgb, mask)
    outline = None if name in FREE else "both" if name in MIXED else "light" if name.startswith("cat_") else "dark"

    strip = np.zeros((cell, cell * frames, 4), dtype=np.uint8)
    for i, ((c, m), g) in enumerate(zip(parts, guides)):
        gx0, gy0, gx1, gy1 = extent(g)

        def place(solid):
            h, w = solid.shape
            x = round(centre(g, 1) * SS - centre(solid, 1))
            edge = (cell - room) // 2 * SS
            x = min(max(x, edge), cell * SS - edge - w) if w <= room * SS else (cell * SS - w) // 2
            if name in FREE:
                y = round(centre(g, 0) * SS - centre(solid, 0))
                y = min(max(y, 0), max(0, cell * SS - h))
            elif name == "cat_held":
                y = min(gy0 * SS, 120 * SS - h)  # hangs from its back
            else:
                y = gy1 * SS - h
            return x, y

        strip[:, i * cell:(i + 1) * cell] = draw(c, m, scale, cell, palette, place, outline)
    return Image.fromarray(strip), notes + more


def convert_icon(path, side):
    rgb, mask = load(path)
    x0, y0, x1, y1 = extent(mask)
    scale = side / max(x1 - x0, y1 - y0)
    middle = lambda solid: ((side * SS - solid.shape[1]) // 2, (side * SS - solid.shape[0]) // 2)
    return Image.fromarray(draw(rgb, mask, scale, side, BLACK_WHITE, middle, "light", max(1, side // 32)))


def preview(strip, frames, fps, path):
    cell = strip.height
    k = 256 // cell
    pages = []
    for i in range(frames):
        frame = strip.crop((i * cell, 0, (i + 1) * cell, cell)).resize((cell * k, cell * k), Image.NEAREST)
        page = Image.new("RGB", frame.size, (120, 150, 175))
        page.paste(frame, (0, 0), frame)
        pages.append(page)
    pages[0].save(path, save_all=True, append_images=pages[1:], duration=round(1000 / (fps or 2)), loop=0)


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("folder", nargs="?", type=Path)
    p.add_argument("--out", type=Path, default=ROOT / "build/assets", help="gets sprites, icon and preview folders")
    p.add_argument("--only", help="convert one sprite")
    p.add_argument("--size", type=float, default=1, help="1.1 makes the result 10%% larger")
    p.add_argument("--guides", action="store_true")
    a = p.parse_args()
    if a.guides:
        return make_guides()
    if not a.folder or not a.folder.is_dir():
        p.error("give the folder with the pictures")
    for sub in ("sprites", "icon", "preview"):
        (a.out / sub).mkdir(parents=True, exist_ok=True)

    done = failed = 0
    for name, (frames, fps, cell) in table().items():
        path = find(a.folder, name)
        if not path or (a.only and a.only != name):
            continue
        try:
            strip, notes = convert(name, path, a.folder, frames, cell, a.size)
        except ValueError as e:
            print(f"FAILED  {name}: {e}")
            failed += 1
            continue
        strip.save(a.out / f"sprites/{name}.png", optimize=True)
        preview(strip, frames, fps, a.out / f"preview/{name}.gif")
        done += 1
        print(f"ok      {name}" + "".join(f"\n        note: {n}" for n in dict.fromkeys(notes)))
    if not a.only:
        for source, sides in (("icon_large", (32, 48, 256)), ("icon_small", (16,))):
            path = find(a.folder, source)
            if not path:
                continue
            for side in sides:
                icon = convert_icon(path, side)
                icon.save(a.out / f"icon/icon_{side}.png")
            print(f"ok      {source}")
            done += 1
    print(f"{done} converted, {failed} failed. Sheets and moving previews are in {a.out}")
    return 1 if failed or not done else 0


if __name__ == "__main__":
    sys.exit(main())
