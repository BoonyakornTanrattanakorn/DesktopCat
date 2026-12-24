"""Draws the moving pictures for the README and the release page from assets/sprites into docs/images.

Usage: python tools/make_pictures.py
"""
import math

import numpy as np
from PIL import Image, ImageDraw

from check_art import ANIM, ROOT

OUT = ROOT / "docs/images"
STEP = 0.07  # seconds per picture; GIFs count in hundredths
W, H = 800, 380
TABLE = {m[2]: (int(m[3]), float(m[4]), m[5] == "true", int(m[6]))
         for m in ANIM.finditer((ROOT / "src/core/anims.def").read_text(encoding="utf-8"))}


def sprite(name, frame):
    cell = TABLE[name][3]
    strip = Image.open(ROOT / f"assets/sprites/{name}.png").convert("RGBA")
    return strip.crop((frame * cell, 0, (frame + 1) * cell, cell))


def at(name, t):
    """The frame shown t seconds after the start."""
    frames, fps, loops, _ = TABLE[name]
    i = int(max(0, t) * fps + 1e-6)
    return sprite(name, i % frames if loops else min(i, frames - 1))


def save(frames, path, ms):
    """Exact colours, and index 0 for transparent pixels."""
    a = np.stack([np.asarray(f.convert("RGBA")) for f in frames]).astype(np.uint32)
    solid = a[..., 3] > 127
    code = np.where(solid, (a[..., 0] << 16 | a[..., 1] << 8 | a[..., 2]) + 1, 0)
    colours, index = np.unique(code, return_inverse=True)
    if colours[0]:
        colours, index = np.concatenate([[0], colours]), index + 1
    assert len(colours) <= 256, f"{path.name}: {len(colours)} colours"
    palette = [v for c in colours for v in ((int(c) - 1 >> 16 & 255, int(c) - 1 >> 8 & 255, int(c) - 1 & 255) if c else (1, 2, 3))]
    pages = []
    for page in index.reshape(code.shape).astype(np.uint8):
        img = Image.fromarray(page, "P")
        img.putpalette(palette)
        pages.append(img)
    clear = {} if solid.all() else {"transparency": 0, "disposal": 2}
    pages[0].save(path, save_all=True, append_images=pages[1:], duration=ms, loop=0, optimize=False, **clear)
    print(f"{path.name}: {len(frames)} pictures, {path.stat().st_size // 1024} KB")


# ---------------------------------------------------------------- small pictures, one per action
def play(name, times=1):
    frames, fps, _, _ = TABLE[name]
    return [(sprite(name, i), round(100 / (fps or 2)) * 10) for _ in range(times) for i in range(frames)]


def add(shots, name, x, y):
    """An extra sprite on every picture."""
    out, t = [], 0
    for img, ms in shots:
        img = img.copy()
        img.alpha_composite(at(name, t), (x, y))
        out.append((img, ms))
        t += ms / 1000
    return out


def small_pictures():
    pictures = {
        "drag": play("cat_held"),
        "pet": add(play("cat_petted", 2), "emote_heart", 88, 8),
        "ball": play("cat_hold_ball"),
        "laser": add(play("cat_stalk", 3), "laser_dot", 111, 108) + play("cat_pounce") + [(sprite("cat_pounce", 4), 500)],
        "pot": play("pot_shake", 2) + play("pot_peek", 3) + play("pot_burst") + [(sprite("pot_idle", 0), 700)],
        "sleep": add(play("cat_sleep"), "emote_zzz", 92, 20),
    }
    for name, shots in pictures.items():
        save([i for i, _ in shots], OUT / f"{name}.gif", [ms for _, ms in shots])


# ---------------------------------------------------------------- the large picture: a short story
def desktop():
    img = Image.new("RGBA", (W, H), "#8fc1dc")
    d = ImageDraw.Draw(img)
    d.ellipse((610, 30, 680, 100), fill="#fdf0c4")
    d.ellipse((-260, 150, 460, 700), fill="#79b08f")
    d.ellipse((250, 190, 1150, 800), fill="#8dc09b")
    for y in (24, 106):  # two folders and two documents, as desktop icons
        d.rounded_rectangle((30, y, 52, y + 20), 4, fill="#dca63c")
        d.rounded_rectangle((30, y + 7, 78, y + 42), 4, fill="#f3c65c")
        d.rounded_rectangle((34, y + 50, 74, y + 55), 2, fill="#ffffff")
        d.rounded_rectangle((116, y, 150, y + 42), 3, fill="#ffffff")
        for k in range(4):
            d.rectangle((122, y + 9 + 8 * k, 144 - 6 * (k == 3), y + 11 + 8 * k), fill="#a9bccb")
        d.rounded_rectangle((113, y + 50, 153, y + 55), 2, fill="#ffffff")
    d.rectangle((0, H - 30, W, H), fill="#25303d")
    for k, c in enumerate(("#5aa9e6", "#e8edf2", "#f3c65c", "#79b08f")):
        d.rounded_rectangle((W // 2 - 70 + 38 * k, H - 24, W // 2 - 52 + 38 * k, H - 6), 4, fill=c)
    return img


def ease(t, a, b):
    s = min(1, max(0, (t - a) / (b - a)))
    return s * s * (3 - 2 * s)


def story():
    floor, pot_x, big_x = 318, 660, 430
    back = desktop()
    pages = []

    def shadow(img, x, half, y=floor):
        layer = Image.new("RGBA", img.size)
        ImageDraw.Draw(layer).ellipse((x - half, y - half * 0.22, x + half, y + half * 0.22), fill=(20, 40, 40, 70))
        img.alpha_composite(layer)

    def put(img, s, x, y, anchor, scale=1, flip=False):
        if flip:
            s = s.transpose(Image.FLIP_LEFT_RIGHT)
        s = s.resize((s.width * scale, s.height * scale), Image.NEAREST)
        x, y = round(x - anchor[0] * scale), round(y - anchor[1] * scale)
        img.alpha_composite(s.crop((max(0, -x), max(0, -y), s.width, s.height)), (max(0, x), max(0, y)))

    def cursor(img, x, y):
        shape = [(0, 0), (0, 17), (4, 13), (7, 20), (10, 19), (7, 12), (13, 12)]
        ImageDraw.Draw(img).polygon([(x + a, y + b) for a, b in shape], fill="#ffffff", outline="#000000")

    feet, mid = (64, 120), (64, 64)
    for n in range(round(14.7 / STEP)):
        t = n * STEP
        img = back.copy()

        # The ball rolls in, is hit at 3.25 s and rolls away
        bx = 850 - 500 * ease(t, 1.2, 2.9) + 170 * (1 - (1 - min(1, max(0, (t - 3.25) / 1.3))) ** 2)
        pot = ("pot_shake", t) if 7.0 < t < 7.7 else ("pot_peek", t - 7.7) if 7.7 <= t < 8.4 else \
              ("pot_burst", t - 8.4) if 8.4 <= t < 8.8 else ("pot_idle", 0)

        # The cat: walks, plays, is picked up, dropped into the pot, and comes back big
        x, y, scale, name, start = 300, floor, 1, "cat_sit", 0
        held = 4.9 <= t < 6.7
        if t < 1.6:
            x, name = 60 + 240 * t / 1.6, "cat_walk_side"
        elif t < 2.3:
            name, start = "cat_notice", 1.6
        elif t < 3.08:
            name, start = "cat_stalk", 2.3
        elif t < 3.5:
            name, start = "cat_swat", 3.08
        elif held:
            k = ease(t, 5.2, 6.5)
            x, y, name = 300 + (pot_x - 300) * k, floor - 60 * ease(t, 4.9, 5.2) - 70 * math.sin(math.pi / 2 * k), "cat_held"
        elif 6.7 <= t < 7.0:
            x, y, name = pot_x, floor - 130 + 300 * (t - 6.7), "cat_fall"
        elif 7.0 <= t < 8.75:
            name = None
        elif t >= 8.75:
            x, scale = big_x, 2
            if t < 9.05:
                y, name = floor - 70 * (1 - (t - 8.75) / 0.3), "cat_fall"
            elif t < 9.4:
                name, start = "cat_land", 9.05
            elif t > 12.65:
                scale, name = 1, "cat_confused"
            elif t > 10.6:
                name = "cat_petted"

        shadow(img, pot_x, 48)
        shadow(img, bx, 15)
        if name:
            shadow(img, x, (36 if name != "cat_held" else 28) * scale)
        put(img, at(*pot), pot_x, floor, feet)
        ball = sprite("ball_roll", int(bx / 23.5) % 4)
        if name != "cat_swat":
            put(img, ball, bx, floor + 2, (16, 30))
        if name:
            put(img, at(name, t - start), x, y, feet, scale)
        if name == "cat_swat":
            put(img, ball, bx, floor + 2, (16, 30))
        for begin, size, cx, cy in ((8.5, 2, big_x, floor - 90), (12.35, 2, big_x, floor - 60)):
            if begin <= t < begin + 8 / 12:
                put(img, at("smoke", t - begin), cx, cy, mid, size)
        if 8.4 <= t < 8.8:
            put(img, at("sparkle", t - 8.4), pot_x, floor - 110, (32, 32), 2)
        if 1.7 < t < 2.3:
            put(img, at("emote_alert", t), 318, floor - 88, (16, 32))
        if name == "cat_petted" and t < 12.3:
            put(img, at("emote_heart", t), big_x + 26, floor - 168, (16, 32), 2)
        if name == "cat_confused":
            put(img, at("emote_question", t), big_x + 18, floor - 86, (16, 32))

        if 4.0 < t < 8.2:
            cx = 520 - 220 * ease(t, 4.0, 4.8) + (pot_x - 300) * ease(t, 5.2, 6.5) if not held else x
            cy = 150 + 102 * ease(t, 4.0, 4.8) if t < 4.9 else y - 96 if held else floor - 226 - 40 * ease(t, 6.7, 7.4)
            cursor(img, round(cx), round(cy))
        elif 10.3 < t < 12.4:
            cursor(img, round(big_x + 40 * math.sin((t - 10.6) * 6)), floor - 150)
        pages.append(img)
    save(pages, OUT / "desktopcat.gif", round(STEP * 1000))
    return pages


if __name__ == "__main__":
    OUT.mkdir(parents=True, exist_ok=True)
    small_pictures()
    story()
