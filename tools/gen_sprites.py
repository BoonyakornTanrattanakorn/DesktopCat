"""Draws the placeholder sprites and icons of DesktopCat.

Usage: python tools/gen_sprites.py [--force]

Everything is drawn at 1x with hard pixels by a small pose rig. Files that this script did not
write itself (for example the artist's drawings) are kept, unless --force is given.
"""
import hashlib
import io
import json
import math
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageFilter

ROOT = Path(__file__).resolve().parent.parent
SPRITES = ROOT / "assets/sprites"
ICONS = ROOT / "assets/icon"
MANIFEST = SPRITES / ".generated.json"

# ---------------------------------------------------------------- palette
COLOURS = {
    # dark outline of everything but the cat
    "K": "3b1f1c",
    # cat: only black and white
    "N": "000000", "W": "ffffff",
    # laser dot
    "P": "f28a92",
    # pot
    "u": "3a1f55", "U": "5b3180", "v": "7d4ba6", "T": "2fa39a", "t": "8ff0d4", "g": "1b1030",
    # ball
    "B": "3b7fe0", "b": "24509f", "a": "8cc4ff",
    # smoke
    "1": "f4fbff", "2": "cde6fb", "3": "9cc3ee", "4": "6b8fc4",
    # effects
    "Y": "ffd93d", "y": "c98a12", "l": "fff0cf", "E": "e8263c", "e": "8e1224",
}
NAMES = list(COLOURS)
IDX = {n: i + 1 for i, n in enumerate(NAMES)}          # 0 is transparent
RGBA = np.array([(0, 0, 0, 0)] + [(*bytes.fromhex(h), 255) for h in COLOURS.values()], np.uint8)


# ---------------------------------------------------------------- canvas and shapes
class Canvas:
    """Shapes use the 64 px template of docs/ART_ASSETS.md; k is the number of pixels per unit."""
    def __init__(self, size=64, k=1):
        self.k, self.n = k, size * k
        self.a = np.zeros((self.n, self.n), np.uint8)
        y, x = np.mgrid[0:self.n, 0:self.n]
        self.x, self.y = (x + 0.5) / k, (y + 0.5) / k
        self.seam = "K"                             # colour of the lines between parts, None for the cat
        self.done = np.zeros_like(self.a, bool)     # pixels that already have their outline
        self.whiskers = []
        self.soft = 0.8                             # how much the cat's silhouette is rounded

    def ellipse(self, cx, cy, rx, ry, ang=0.0):
        t = math.radians(ang)
        dx, dy = self.x - cx, self.y - cy
        u = dx * math.cos(t) + dy * math.sin(t)
        v = -dx * math.sin(t) + dy * math.cos(t)
        return (u / rx) ** 2 + (v / ry) ** 2 <= 1.0

    def poly(self, pts):
        inside = np.zeros_like(self.a, bool)
        for (x0, y0), (x1, y1) in zip(pts, pts[1:] + pts[:1]):
            if y0 == y1:
                continue
            cross = (self.y >= min(y0, y1)) & (self.y < max(y0, y1))
            inside ^= cross & (self.x < x0 + (self.y - y0) * (x1 - x0) / (y1 - y0))
        return inside

    def stroke(self, pts, r0, r1=None):
        """Thick polyline, radius going from r0 to r1."""
        r1 = r0 if r1 is None else r1
        m = np.zeros_like(self.a, bool)
        seg = list(zip(pts, pts[1:])) or [(pts[0], pts[0])]
        total = sum(math.dist(p, q) for p, q in seg) or 1
        done = 0.0
        for p, q in seg:
            length = math.dist(p, q)
            steps = int(length * 3 * self.k) + 1
            for i in range(steps + 1):
                f = i / steps
                r = r0 + (r1 - r0) * (done + length * f) / total
                x, y = p[0] + (q[0] - p[0]) * f, p[1] + (q[1] - p[1]) * f
                m |= (self.x - x) ** 2 + (self.y - y) ** 2 <= r * r
            done += length
        return m

    def fill(self, mask, col, line=False):
        """Paints a part. With line, a seam separates it from what is already there."""
        if line is not False and self.seam:
            ring = grow(mask) & ~mask & (self.a > 0)
            if line is not True:
                ring &= line
            self.a[ring] = IDX[self.seam]
        self.a[mask] = IDX[col]

    def paint(self, mask, col, on=None):
        """Recolours existing pixels only (markings and shading)."""
        where = mask & (self.a > 0) & (self.a != IDX[self.seam])
        if on is not None:
            where &= on
        self.a[where] = IDX[col]

    def stamp(self, x, y, rows):
        for j, row in enumerate(rows):
            for i, ch in enumerate(row):
                if ch != "." and 0 <= y + j < self.n and 0 <= x + i < self.n:
                    self.a[y + j, x + i] = IDX[ch]

    def outline(self, col="K"):
        solid = self.a > 0
        solid &= neighbours(solid) > 0              # no single stray pixels
        self.a[~solid] = 0
        self.a[widen(solid & ~self.done, self.k) & ~solid] = IDX[col]
        return self

    def cat_outline(self):
        """Rounds the silhouette, then adds the white outline and the whiskers."""
        solid = blur(self.a > 0, self.soft * self.k) > 0.5
        self.a[~solid & ~self.done] = 0
        self.a[solid & (self.a == 0)] = IDX["N"]
        self.a[holes(self.a == 0, 40 * self.k ** 2)] = IDX["N"]
        self.outline("W")
        body = self.a > 0
        low, high = 2 * self.k, self.n - 2 * self.k
        for x0, y0, x1, y1 in self.whiskers:
            line = [(x0 + (x1 - x0) * i / 40, y0 + (y1 - y0) * i / 40) for i in range(41)]
            line = [(x, y) for x, y in line if low <= x * self.k < high and low <= y * self.k < high]
            free = [not body[int(y * self.k), int(x * self.k)] for x, y in line]
            start = free.index(True) if True in free else len(free)
            if len(free) - start < 14 or not all(free[start:]):    # hidden by a paw or the tail: leave it out
                continue
            self.a[self.stroke([line[start], line[-1]], 0.5) & ~body] = IDX["W"]
        return self

    def image(self):
        return picture(self.a)


def neighbours(m):
    p = np.pad(m, 1).astype(int)
    return p[:-2, 1:-1] + p[2:, 1:-1] + p[1:-1, :-2] + p[1:-1, 2:]


def picture(a):
    return Image.fromarray(RGBA[a], "RGBA")


def widen(m, r):
    """Grows a mask by r pixels in all directions."""
    out = m.copy()
    for dy in range(-r, r + 1):
        for dx in range(-r, r + 1):
            if dx * dx + dy * dy <= r * r + (r > 1):
                out |= shift(m, dx, dy)
    return out


def blur(m, sigma):
    img = Image.fromarray(m.astype(np.uint8) * 255).filter(ImageFilter.GaussianBlur(sigma))
    return np.asarray(img) / 255


def holes(empty, most):
    """Enclosed empty spots of up to `most` pixels, too small to look like a gap."""
    def region(seed, within):
        while (more := grow(seed) & within).sum() > seed.sum():
            seed = more
        return seed

    corner = np.zeros_like(empty)
    corner[0, 0] = True
    left, out = empty & ~region(corner, empty), np.zeros_like(empty)
    while left.any():
        seed = np.zeros_like(empty)
        seed.flat[left.argmax()] = True
        spot = region(seed, left)
        left = left & ~spot
        if spot.sum() <= most:
            out |= spot
    return out


def double(a):
    """Twice the size with smoothed diagonals (Scale2x)."""
    p = np.pad(a, 1, mode="edge")
    up, down, left, right = p[:-2, 1:-1], p[2:, 1:-1], p[1:-1, :-2], p[1:-1, 2:]
    out = a.repeat(2, 0).repeat(2, 1)
    clear = (up != down) & (left != right)
    for y, x, v, h in ((0, 0, up, left), (0, 1, up, right), (1, 0, down, left), (1, 1, down, right)):
        out[y::2, x::2] = np.where(clear & (v == h), v, a)
    return out


def grow(m):
    return m | (neighbours(m) > 0)


def shift(m, dx, dy):
    out = np.zeros_like(m)
    h, w = m.shape
    out[max(dy, 0):h + min(dy, 0), max(dx, 0):w + min(dx, 0)] = \
        m[max(-dy, 0):h + min(-dy, 0), max(-dx, 0):w + min(-dx, 0)]
    return out


def bezier(pts, n=24):
    out = []
    for i in range(n + 1):
        t = i / n
        p = list(pts)
        while len(p) > 1:
            p = [(a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t) for a, b in zip(p, p[1:])]
        out.append(p[0])
    return out


# ---------------------------------------------------------------- cat parts
def cat_canvas(size=64, k=2):
    c = Canvas(size, k)
    c.seam = None                                      # one plain black shape
    return c


def eye(c, x, y, kind, side, tilt):
    """White with a black upright pupil; closed eyes are thin white curves."""
    co, si = math.cos(math.radians(tilt)), math.sin(math.radians(tilt))

    def at(u, v):
        return (x + u * co - v * si, y + u * si + v * co)

    if kind in ("open", "wide", "half"):
        r, px, py = {"open": (3.7, 1.35, 2.5), "wide": (4.3, 1.9, 2.8), "half": (3.7, 1.35, 2.5)}[kind]
        lid = (c.y - y) * co - (c.x - x) * si > (0.2 if kind == "half" else -9)
        c.a[c.ellipse(x, y, r, r) & lid] = IDX["W"]
        c.a[c.ellipse(x, y, px, py, tilt) & lid] = IDX["N"]
        return
    lines = {"shut": bezier([at(-3, -.4), at(0, 3), at(3, -.4)]),
             "happy": bezier([at(-3, 1.6), at(0, -2.2), at(3, 1.6)]),
             "tight": [at(side * 2, -2), at(-side * 1.6, 0), at(side * 2, 2)]}[kind]
    c.a[c.stroke(lines, 0.6)] = IDX["W"]


def head(c, x, y, turn=0.0, nod=0.0, tilt=0.0, eyes="open", mouth="closed", ears="up", back=False):
    """The head: centre (x, y), face moved by turn/nod towards where the cat looks."""
    co, si = math.cos(math.radians(tilt)), math.sin(math.radians(tilt))

    def at(u, v):
        return (x + u * co - v * si, y + u * si + v * co)

    def tri(*pts):
        return c.poly([at(*p) for p in pts])

    # outer tip, outer base, inner base for the right ear; the left one is mirrored
    tip, ob, ib = {"up": ((10, -15), (11.8, -2), (2.5, -9)),
                   "tall": ((9, -17), (11.8, -2), (2.5, -9)),
                   "side": ((14.5, -11), (11.5, -1), (3.5, -8.5)),
                   "flat": ((17, -5.5), (11, 1), (5, -8))}[ears]
    skull = c.ellipse(*at(0, 0), 12.4, 10.4, tilt) | c.ellipse(*at(0, 1.5), 13, 8.4, tilt)
    lean = -turn * 0.35
    both = []
    for s in (-1, 1):
        both.append(tri((s * tip[0] + lean, tip[1]), (s * ob[0], ob[1]), (s * ib[0] + lean, ib[1])))
    mask = skull | both[0] | both[1]
    c.fill(mask, "N", line=True)
    if back:
        return mask

    for s in (-1, 1):
        for v0, v1 in ((2.5, 0.5), (5, 6)):
            c.whiskers.append((*at(s * 10 + turn * .3, v0 + nod * .5), *at(s * 19 + turn * .3, v1 + nod * .5)))
    squeeze = 1.0 if abs(turn) < 3 else 0.88
    for s in (-1, 1):
        u = turn * 0.7 + s * 6.0 * (squeeze if s * turn > 0 else 1.0)
        eye(c, *at(u, 0.3 + nod), eyes, s, tilt)
    if mouth == "yawn":
        c.a[c.ellipse(*at(turn, 6 + nod), 2.4, 2.9, tilt) & mask] = IDX["W"]
    return mask


def leg(c, hip, paw, far=False, r=2.9, line=True):
    """A leg from hip to paw; paw is the centre of the foot (y = 56.5 stands on the floor)."""
    foot = c.ellipse(paw[0] + 0.5, paw[1], r + 0.7, 2.5)
    limb = c.stroke([hip, (paw[0], paw[1] - 0.5)], r + 0.3, r - 0.1)
    mask = limb | foot
    seam = (c.y > hip[1] + 1.5) if line is True else line
    c.fill(mask, "N", line=seam)
    return mask


def tail(c, pts, r=2.2, line=True, puff=False):
    path = bezier(pts, 30)
    mask = c.stroke(path, r, r * 0.85)
    if puff:
        for i in range(3, 31, 4):
            (px, py), (qx, qy) = path[i - 2], path[i]
            d = math.dist((px, py), (qx, qy)) or 1
            nx, ny = -(qy - py) / d, (qx - px) / d
            for s in (-1, 1):
                mask |= c.poly([(px + s * nx * r * .7, py + s * ny * r * .7),
                                (qx + s * nx * (r + 2.4), qy + s * ny * (r + 2.4)),
                                (qx + (qx - px) + s * nx * r * .7, qy + (qy - py) + s * ny * r * .7)])
    c.fill(mask, "N", line=line)
    return mask


# ---------------------------------------------------------------- views
def side(c, *, body=(29, 47, 14, 8.2, 0), hd=(42, 36), feet=None, hips=None, tl=None, turn=3.0,
         nod=0.0, tilt=0.0, eyes="open", mouth="closed", ears="up", puff=False, arch=None):
    """Facing right. feet: near front, far front, near back, far back."""
    bx, by, rx, ry, ang = body
    co, si = math.cos(math.radians(ang)), math.sin(math.radians(ang))

    def at(u, v):
        return (bx + u * co - v * si, by + u * si + v * co)

    feet = feet or [(39, 56.5), (43, 55.5), (20, 56.5), (25, 55.5)]
    hips = hips or [at(rx * .55, 2), at(rx * .75, 1), at(-rx * .65, 2), at(-rx * .4, 1)]
    for i in (1, 3):
        leg(c, hips[i], feet[i], far=True)
    tl = tl or [at(-rx + 3, -2), at(-rx - 7, -5), at(-rx - 6, -15), at(-rx - 1, -19)]
    tail(c, tl, puff=puff)
    if arch:
        mask = c.stroke(bezier(arch[0]), arch[1])
    else:
        mask = c.ellipse(bx, by, rx, ry, ang) | c.ellipse(*at(rx * .35, 1), rx * .62, ry * 1.02, ang)
    c.fill(mask, "N", line=True)
    leg(c, hips[2], feet[2])
    c.a[c.ellipse(hips[2][0], hips[2][1] - 1, 4.2, 3.6) & mask] = IDX["N"]
    leg(c, hips[0], feet[0])
    head(c, *hd, turn=turn, nod=nod, tilt=tilt, eyes=eyes, mouth=mouth, ears=ears)
    del c.whiskers[:2]                                 # the far ones would lie on the back


def sitting(c, *, hd=(34, 34), turn=1.5, nod=0.0, tilt=0.0, eyes="open", mouth="closed", ears="up",
            tip=(17, 44), drop=0, paw=None, squash=0.0):
    """Sitting, turned slightly to the right."""
    # tail first: from behind, curling up beside the haunch
    tail(c, [(26, 55), (13, 59.5), (11, 50), tip])
    body = c.ellipse(31, 49 + drop / 2, 11 + squash, 10 - drop / 2) | c.stroke([(33, 41 + drop), (32, 48)], 7.5, 9)
    c.fill(body, "N", line=True)
    haunch = c.ellipse(25, 52, 7.5 + squash, 6.8)
    c.fill(haunch, "N", line=c.y < 55)
    c.fill(c.ellipse(27.5, 56.6, 4.8, 2.5), "N", line=True)
    for hx, px in ((35, 35), (41, 41)):
        if px == 41 and paw is not None:
            continue
        leg(c, (hx, 47 + drop / 2), (px, 56.5), r=2.6)
    head(c, *hd, turn=turn, nod=nod, tilt=tilt, eyes=eyes, mouth=mouth, ears=ears)
    if paw is not None:                                # raised front paw, over the face
        px, py = paw
        arm = c.stroke([(41, 49), (px + 1.5, py + 3), (px, py)], 2.8, 2.6)
        c.fill(arm, "N", line=c.y < 49)


def front(c, *, y=0, feet=((26, 56.5), (38, 56.5)), rear=((20, 54), (44, 54)), ears="up", eyes="open",
          mouth="closed", body=(12, 9.5), tl=((38, 45), (52, 44), (55, 30), (49, 25)), by=46, hy=35):
    """Coming towards the viewer."""
    tail(c, [(tl[0][0], tl[0][1] + y), (tl[1][0], tl[1][1] + y), *tl[2:]])
    for s, p in zip((-1, 1), rear):
        leg(c, (32 + s * 8, by + y), p, far=True)
    mask = c.ellipse(32, by + y, *body)
    c.fill(mask, "N", line=True)
    for s, p in zip((-1, 1), feet):
        leg(c, (32 + s * 5.5, by + 2 + y), p, r=3.0)
    head(c, 32, hy + y, ears=ears, eyes=eyes, mouth=mouth)


def rear_view(c, *, y=0, feet=((25, 56.5), (39, 56.5)), fore=((21, 51), (43, 51)), ears="up",
              body=(13, 10.5), tip=(50, 24), by=46, hy=31):
    """Going away from the viewer: head behind the back, tail towards us."""
    for s, p in zip((-1, 1), fore):
        leg(c, (32 + s * 8, by - 4 + y), p, far=True)
    head(c, 32, hy + y, ears=ears, back=True)
    mask = c.ellipse(32, by + y, *body)
    c.fill(mask, "N", line=True)
    for s, p in zip((-1, 1), feet):
        leg(c, (32 + s * 7.5, by + 3 + y), p, r=3.4)
    tail(c, [(32, by + y), (42, by + 7 + y), (tip[0] + 9, tip[1] + 18), tip], line=c.x > 39)


def curled(c, breath=0.0, eyes="shut", up=0, ears="up"):
    """Lying curled into a ball."""
    mask = c.ellipse(29, 47 - breath / 2, 19, 11 + breath / 2) | c.ellipse(23, 47 - breath / 2, 13.5, 12 + breath / 2)
    c.fill(mask, "N")
    c.fill(c.ellipse(20, 51, 9, 7), "N", line=c.y < 54)
    head(c, 40, 44.5 - up - breath / 4, turn=0.5, tilt=11 - up, eyes=eyes, ears=ears, nod=0.5)
    tail(c, [(11, 47), (8, 58), (26, 56), (39, 54)])
    c.fill(c.ellipse(46, 56.3, 3.4, 2.4), "N", line=True)


# ---------------------------------------------------------------- animations
def walk_feet(i, n=6, stride=5, lift=4):
    """Near front, far front, near back, far back; diagonal pairs move together."""
    out = []
    for base, y, phase in ((39, 56.5, 0.0), (43, 55.5, 0.5), (20, 56.5, 0.5), (25, 55.5, 0.0)):
        t = (i / n + phase) % 1.0
        if t < 0.5:                                    # on the floor, moving back
            out.append((base + stride * (1 - 4 * t), y))
        else:                                          # swinging forward in the air
            s = (t - 0.5) * 2
            out.append((base - stride * math.cos(math.pi * s), y - lift * math.sin(math.pi * s)))
    return out


def cat_walk_side(c, i):
    bob = (0, -1, 0, 0, -1, 0)[i]
    sway = (0, 1, 2, 2, 1, 0)[i]
    side(c, body=(29, 44.5 + bob, 14, 7.6, 0), hd=(43, 34 + (0, 0, 1, 0, 0, 1)[i] + bob),
         feet=walk_feet(i), tl=[(18, 42 + bob), (8, 40), (8 + sway, 28), (14 + sway, 23)])


def cat_walk_toward(c, i):
    y = (0, -1, 0, 0, -1, 0)[i]
    up = (0, 3, 4.5, 0, 0, 0), (0, 0, 0, 0, 3, 4.5)
    l, r = up[0][i], up[1][i]
    front(c, y=y, feet=((26, 56.5 - l), (38, 56.5 - r)), rear=((20, 54 - r * .7), (44, 54 - l * .7)),
          tl=((38, 45), (52, 44), (55 - (0, 1, 2, 2, 1, 0)[i], 30), (49 - (0, 1, 2, 3, 2, 1)[i], 25)))


def cat_walk_away(c, i):
    y = (0, -1, 0, 0, -1, 0)[i]
    l, r = (0, 3, 4.5, 0, 0, 0)[i], (0, 0, 0, 0, 3, 4.5)[i]
    rear_view(c, y=y, feet=((25, 56.5 - l), (39, 56.5 - r)), fore=((20, 51 - r), (44, 51 - l)),
              tip=(50 + (0, 1, 3, 0, -1, -3)[i], 24 + y))


def cat_run_side(c, i):
    # body: x, y, rx, ry, angle; feet: near front, far front, near back, far back; head
    poses = [
        ((29, 45, 15.5, 6.8, 0), [(56, 50), (52, 47), (7, 49), (11, 46)], (43, 34)),      # stretched
        ((30, 47, 15, 7.4, 8), [(46, 56.5), (49, 54), (14, 46), (17, 48)], (44, 39)),      # front down
        ((31, 45, 12, 8.6, 10), [(36, 56.5), (40, 55), (25, 46), (20, 47)], (44, 39)),     # passing
        ((30, 43, 11, 9.4, -4), [(31, 54), (35, 52), (35, 55), (39, 52)], (42, 33)),       # gathered
        ((29, 44, 12.5, 8.4, -12), [(43, 47), (40, 45), (23, 56.5), (28, 55)], (43, 32)),  # push off
        ((29, 43, 15, 7.4, -7), [(55, 45), (52, 42), (12, 55), (17, 53)], (43, 31)),       # flying
    ]
    body, feet, hd = poses[i]
    bx, by, rx = body[0], body[1], body[2]
    wave = (0, 2, 3, 1, -1, -2)[i]
    side(c, body=body, hd=hd, feet=feet, ears="side", turn=3.5,
         tl=[(bx - rx + 3, by - 2), (bx - rx - 4, by - 5), (9, by - 7 + wave), (7, by - 14 + wave)])


def cat_run_toward(c, i):
    y = (0, -2, -4, -3, -1, 1)[i]
    fy = (56.5, 54, 50, 52, 56.5, 56.5)[i]
    spread = (6, 5, 4, 5, 7, 8)[i]
    ry_ = (56, 52, 49, 49, 50, 54)[i]
    front(c, y=y, feet=((32 - spread, fy), (32 + spread, fy)),
          rear=((19, ry_ - 2), (45, ry_ - 2)), ears="side", by=45, hy=34 + (0, 0, -1, 0, 1, 2)[i],
          body=(12.5 + (0, 0, -1, -1, 0, 1)[i], 9.5 + (0, 0, 1, 1, 0, -1)[i]),
          tl=((38, 43), (50, 38), (52, 27), (46 + (0, 2, 3, 2, 0, -1)[i], 19 + (2, 1, 0, 1, 3, 4)[i])))


def cat_run_away(c, i):
    y = (0, -2, -4, -3, -1, 1)[i]
    fy = (56.5, 53, 49, 50, 54, 56.5)[i]
    spread = (8, 7, 6, 6, 8, 9)[i]
    fore = (48, 46, 49, 53, 52, 50)[i]
    rear_view(c, y=y, feet=((32 - spread, fy), (32 + spread, fy)), fore=((21, fore), (43, fore)),
              ears="side", body=(13 + (0, 0, -1, -1, 0, 1)[i], 10 + (0, 0, 1, 1, 0, -1)[i]),
              tip=(50 + (-2, 2, 5, 3, -3, -5)[i], 26 + y))


def cat_sit(c, i):
    sitting(c, eyes="shut" if i == 4 else "open",
            tip=[(17, 44), (17, 44), (16, 42), (19, 40), (16, 42), (17, 44)][i])


def cat_look(c, i):
    sitting(c, hd=[(34, 32), (34, 34), (34, 36.5)][i], turn=3.5, nod=(-3, 0, 2.5)[i], tilt=(-9, 0, 8)[i])


def cat_petted(c, i):
    lift = (0, 1, 2, 1)[i]
    sitting(c, hd=(34 + (0, 0, 1, 0)[i], 35 - lift), eyes="happy", nod=-0.5 - lift / 2, ears="side" if i in (1, 2) else "up",
            tip=[(17, 44), (15, 42), (14, 40), (15, 42)][i])


def cat_confused(c, i):
    t = (-14, 0, 14, 0)[i]
    sitting(c, hd=(34 + t / 7, 34 + abs(t) / 14), tilt=t, turn=0.5,
            tip=[(19, 41), (17, 44), (15, 46), (17, 44)][i])


def cat_groom(c, i):
    paw, hd, eyes, mouth, tilt, nod = [
        ((42, 49), (34, 35), "open", "closed", 0, 1),
        ((47, 41), (33, 35), "happy", "closed", 9, 1),
        ((47, 43), (34, 36), "happy", "closed", 11, 1.5),
        ((47, 41), (33, 35), "happy", "closed", 9, 1),
        ((48, 36), (33, 35), "shut", "closed", 12, 0),
        ((45, 27), (32, 35), "shut", "closed", 14, 0),
        ((48, 33), (33, 35), "shut", "closed", 10, 0),
        ((43, 47), (34, 35), "open", "closed", 0, 0.5),
    ][i]
    sitting(c, paw=paw, hd=hd, eyes=eyes, mouth=mouth, tilt=tilt, nod=nod, turn=1.0)


def cat_yawn(c, i):
    if i == 0:
        sitting(c, eyes="half")
    elif i == 1:
        sitting(c, hd=(34, 32.5), eyes="shut", mouth="yawn", nod=-1.5, tilt=-5, ears="side")
    elif i == 2:
        sitting(c, hd=(34, 31.5), eyes="tight", mouth="yawn", nod=-2.5, tilt=-9, ears="flat", tip=(16, 39))
    elif i == 3:
        side(c, body=(27, 49.5, 14, 8, -6), hd=(40, 42), turn=1.5, eyes="half", nod=0.5,
             feet=[(45, 56.5), (50, 55.5), (22, 56.5), (28, 55.5)],
             tl=[(16, 50), (6, 50), (7, 58), (20, 56)])
    elif i == 4:
        curled(c, 1.0, eyes="half", up=4)
    else:
        curled(c, 0.0)


def cat_sleep(c, i):
    curled(c, (0.0, 0.8, 1.6, 0.8)[i])


def stand(c, hd=(43, 34), body=(29, 45, 14, 7.8, 0), **kw):
    kw.setdefault("feet", [(39, 56.5), (44, 55.5), (20, 56.5), (25, 55.5)])
    side(c, body=body, hd=hd, **kw)


def cat_stretch(c, i):
    if i == 0:
        curled(c, 1.0, eyes="half", up=6)
    elif i == 1:
        side(c, body=(27, 47.5, 13, 8, 10), hd=(41, 41), eyes="half", turn=2,
             feet=[(48, 56.5), (52, 55.5), (20, 56.5), (25, 55.5)])
    elif i in (2, 3):
        d = i - 2
        side(c, body=(27 - d, 45.5 - d, 14, 7.6, 24 + d * 3), hd=(41, 42 + d), turn=2.5,
             eyes="tight", mouth="yawn" if d else "closed", nod=-1.5, tilt=-8, ears="side",
             hips=[(37, 52), (39, 50), (18 - d, 43), (22 - d, 43)],
             feet=[(53 + d, 56.5), (55 + d, 53.5), (19 - d, 56.5), (25 - d, 55.5)],
             tl=[(16 - d, 39), (8, 33), (10, 20), (17 + d, 20 - d)])
    elif i == 4:
        side(c, body=(29, 45, 13, 8.6, 6), hd=(43, 37), eyes="shut", turn=3,
             feet=[(43, 56.5), (47, 55.5), (20, 56.5), (25, 55.5)])
    else:
        stand(c)


def cat_notice(c, i):
    stand(c, hd=(43, 34 - i), body=(29, 46 - i, 13.5, 8.2, -3), eyes="wide", ears="tall", turn=2.5,
          tl=[(18, 44), (9, 40), (10, 26 - i * 2), (12, 20)])


def cat_stalk(c, i):
    w = (-3, 0, 3, 0)[i]
    side(c, body=(29 + w / 2, 48.5 - abs(w) / 3, 14.5, 6.8, 9), hd=(43, 45), eyes="wide", ears="side", turn=3,
         hips=[(39, 51), (41, 50), (19 + w, 47), (23 + w, 46)],
         feet=[(48, 56.5), (52, 55.5), (21, 56.5), (26, 55.5)],
         tl=[(17 + w, 44), (8 + w, 42), (7 - w, 34), (12 - w * 2, 31)])


def cat_pounce(c, i):
    poses = [
        dict(body=(28, 46, 13.5, 8, -24), hd=(42, 32), feet=[(48, 43), (45, 40), (20, 56.5), (26, 55.5)],
             tl=[(17, 50), (6, 54), (5, 45), (9, 39)], eyes="wide", ears="side"),
        dict(body=(29, 38, 15, 7.2, -12), hd=(42, 26), feet=[(52, 40), (49, 37), (9, 49), (14, 49)],
             tl=[(16, 40), (8, 40), (7, 33), (6, 27)], eyes="wide", ears="side"),
        dict(body=(29, 37, 15, 7.2, 14), hd=(43, 33), feet=[(50, 50), (53, 46), (11, 40), (16, 41)],
             tl=[(17, 31), (9, 27), (9, 19), (16, 14)], eyes="wide", ears="side"),
        dict(body=(27, 42, 13.5, 8, 30), hd=(42, 40), feet=[(50, 56.5), (53, 54), (17, 47), (23, 47)],
             tl=[(18, 33), (10, 27), (12, 18), (19, 14)], ears="up", eyes="wide"),
        dict(body=(27, 48, 14, 7.8, 8), hd=(43, 45), feet=[(49, 56.5), (52, 55.5), (20, 56.5), (26, 55.5)],
             tl=[(15, 46), (6, 44), (6, 33), (12, 29)], ears="side", eyes="wide"),
    ]
    side(c, **poses[i])


def cat_swat(c, i):
    paw, hd, mouth, ears = [
        ((55, 29), (35, 36), "closed", "up"),
        ((56, 41), (38, 36), "small", "side"),
        ((54, 52), (40, 38), "small", "side"),
        ((49, 56), (41, 39), "small", "side"),
        ((43, 56.5), (40, 36), "closed", "up"),
    ][i]
    side(c, body=(27, 46.5, 13.5, 8.2, -5), hd=hd, turn=3, mouth=mouth, ears=ears,
         eyes="wide" if i in (1, 2, 3) else "open",
         hips=[(37, 47), (41, 48), (18, 49), (22, 48)],
         feet=[paw, (42, 55.5), (19, 56.5), (24, 55.5)],
         tl=[(16, 44), (6, 42), (6, 30), (12 + (0, 1, 3, 2, 1)[i], 25)])


def cat_fall(c, i):
    """Seen from the front, all four legs spread wide."""
    d = i * 2
    tail(c, [(34, 46), (55, 48), (44 + d * 2, 30), (52, 17 + d)])
    for s in (-1, 1):
        for start, end in (((32 + s * 6, 42), (32 + s * (22 - d / 2), 35 - d)),
                           ((32 + s * 6, 49), (32 + s * (17 + d / 2), 55 + d / 2))):
            leg(c, start, end, r=3.0)
    body = c.ellipse(32, 45, 10.5, 10)
    c.fill(body, "N", line=True)
    head(c, 32, 29 + i, eyes="wide", ears="side" if i else "up")


def cat_land(c, i):
    if i == 0:
        side(c, body=(28, 50.5, 16.5, 6.6, 0), hd=(43, 45), eyes="tight", ears="flat",
             feet=[(49, 56.5), (53, 55.5), (15, 56.5), (21, 55.5)],
             tl=[(14, 49), (5, 50), (4, 40), (10, 37)])
    elif i == 1:
        stand(c, hd=(43, 40), body=(29, 49, 14, 7.5, 0), eyes="half", ears="side",
              tl=[(17, 47), (8, 45), (7, 34), (13, 30)])
    else:
        stand(c)


def cat_hold_ball(c, i):
    kick = (0, 2.5, 4, 1.5)[i]
    hug = (0, 1, 1, 0)[i]
    tail(c, [(14, 52), (3, 54), (4, 40 + kick), (10, 38 + kick)])
    body = c.ellipse(24, 47, 13, 10, -15)
    c.fill(body, "N", line=True)
    leg(c, (30, 50), (36 + kick * .4, 49 - kick * .5), far=True)
    head(c, 32 - hug, 30 + hug, turn=3, nod=1, tilt=13, eyes=("open", "happy", "happy", "open")[i], ears="side" if i == 2 else "up")
    ball_at = (42, 43)
    ball = ball_frame((0, 0, 1, 1)[i])
    spot = tuple(slice(v * c.k, (v + 16) * c.k) for v in ball_at[::-1])
    ball = double(ball.a)
    c.a[spot] = np.where(ball, ball, c.a[spot])
    c.done[spot] |= ball > 0
    # front paw over the top of the ball, hind feet pushing from below
    arm = c.stroke([(30, 45), (40, 42 + hug), (50, 43 + hug)], 2.7, 2.5)
    c.fill(arm, "N", line=True)
    foot = leg(c, (20, 52), (38 + kick, 56.5), r=3.2)
    black = arm | foot
    c.done &= ~black
    c.a[widen(black, c.k) & c.done] = IDX["W"]


def cat_paws_up(c, i):
    l, r = (0, 2, 4, 2)[i], (4, 2, 0, 2)[i]
    tail(c, [(25, 54), (10, 58), (8, 46), (14 + (0, 1, 2, 1)[i], 40)])
    for s in (-1, 1):
        leg(c, (32 + s * 6, 49), (32 + s * 7, 56.5), r=3.3)
    body = c.ellipse(32, 45, 9.5, 11) | c.stroke([(32, 36), (32, 46)], 7.5, 9)
    c.fill(body, "N", line=c.y < 52)
    head(c, 33, 32, turn=1.5, nod=-2.5, eyes="wide")
    for s, up, start in ((-1, l, (26, 40)), (1, r, (39, 40))):
        px, py = 32 + s * 17, 17 + up
        arm = c.stroke([start, (32 + s * 14.5, 33), (px, py)], 2.9, 2.6)
        c.fill(arm, "N", line=c.y < 38)


def cat_hop(c, i):
    if i == 0:
        front(c, y=4, feet=((25, 56.5), (39, 56.5)), rear=((19, 55), (45, 55)), eyes="wide",
              ears="side", body=(13.5, 8), by=45, hy=36,
              tl=((38, 46), (52, 50), (56, 38), (51, 34)))
        return
    up = (0, 5, 9)[i]
    tail(c, [(32, 46 - up), (13, 56 - up), (9, 46 - up), (13, 36 - up)])
    for s in (-1, 1):
        leg(c, (32 + s * 6, 49 - up), (32 + s * (8 - i), 56.5 - up + (i == 2) * 1.5), r=3.0)
    body = c.ellipse(32, 45 - up, 9.5, 10.5)
    c.fill(body, "N", line=True)
    head(c, 32, 35 - up, eyes="wide", nod=-1.5)
    for s in (-1, 1):
        px, py = 32 + s * (17 - i), 40 - up - i * 7
        arm = c.stroke([(32 + s * 7, 43 - up), (32 + s * 13, 41 - up - i * 2), (px, py)], 2.8, 2.6)
        c.fill(arm, "N", line=True)


def dangle(c, hip, knee, paw, far=False):
    """A limp leg: bent a little, toes pointing down."""
    foot = c.ellipse(paw[0], paw[1], 2.9, 3.4)
    limb = c.stroke(bezier([hip, knee, paw]), 3.2, 2.4) | foot
    c.fill(limb, "N", line=c.y > hip[1] + 2)


def cat_held(c, i):
    sw = (-2, 0, 2, 0)[i]
    tail(c, [(17, 38), (6, 38), (12 - sw, 50), (8 - sw, 56)])
    dangle(c, (23, 37), (26, 45), (26 + sw * 1.5, 49), far=True)
    dangle(c, (37, 30), (36, 42), (34 + sw * 1.5, 47), far=True)
    # the body hangs in an arch from the pinched skin of the back
    arch = c.stroke(bezier([(19, 40), (18, 19), (32, 20)]), 6.6, 5.6) \
        | c.stroke(bezier([(32, 20), (42, 19), (41, 34)]), 5.6, 7)
    arch |= c.poly([(25, 17), (30.5, 13), (33.5, 13), (39, 17)])
    c.fill(arch, "N", line=True)
    dangle(c, (18, 40), (13, 47), (15 - sw, 55.5))
    dangle(c, (41, 43), (44, 49), (40 - sw, 55.5))
    dangle(c, (49, 42), (54, 45), (52 - sw, 51))
    head(c, 44, 34, turn=0.5, tilt=14 + sw * 2, eyes="half", nod=1, ears="side")


def cat_startled(c, i):
    h = (0, 3, 2)[i]
    c.soft = 0.4                                       # keeps the spikes
    j = (0, 1, 0)[i]
    side(c, body=(29, 40 - h, 14, 8, 0), hd=(43 + j, 40 - h / 2), turn=2, eyes="wide", puff=True,
         ears="side" if i == 0 else "flat",
         arch=([(16, 48), (18, 29 - h * 2), (38, 29 - h * 2), (40, 48)], 6.5),
         hips=[(38, 45), (41, 43), (18, 46), (23, 43)],
         feet=[(43, 56.5), (48, 55.5), (14, 56.5), (21, 55.5)],
         tl=[(15, 42), (6, 36), (9 - j, 22), (13, 15 - h)])
    fur = np.zeros_like(c.a, bool)                     # raised fur along the back
    for x in (20, 24, 28, 32):
        col = np.nonzero(c.a[:, x * c.k])[0]
        if len(col):
            top = col[0] / c.k
            fur |= c.poly([(x - 2, top + 2), (x - 1.0, top - 2.5), (x + 2.5, top + 2)])
    c.fill(fur & (c.a == 0), "N")


CATS = {f.__name__: f for f in (
    cat_sit, cat_walk_side, cat_walk_toward, cat_walk_away, cat_run_side, cat_run_toward,
    cat_run_away, cat_yawn, cat_sleep, cat_stretch, cat_groom, cat_look, cat_notice, cat_stalk,
    cat_pounce, cat_swat, cat_hold_ball, cat_paws_up, cat_hop, cat_held, cat_fall, cat_land,
    cat_startled, cat_petted, cat_confused)}


# ---------------------------------------------------------------- ball
def ball_frame(turn):
    """The blue yarn ball, 16x16, turned by quarter turns clockwise."""
    c = Canvas(16)
    disc = c.ellipse(8.5, 8.5, 6.6, 6.6)
    threads = Canvas(16)
    threads.a[:] = IDX["B"]
    for pts, col in (([(2, 7), (7, 8), (11, 3)], "b"), ([(2.5, 10.5), (9, 11), (14, 5)], "b"),
                     ([(5, 14), (11, 13), (15, 8)], "b"), ([(3, 5), (6, 5.5), (8, 2.5)], "a"),
                     ([(3, 9), (8, 9.5), (13, 3.5)], "a"), ([(6, 3), (11, 9), (10, 15)], "b")):
        threads.a[threads.stroke(bezier(pts), 0.55)] = IDX[col]
    pattern = threads.a.copy()
    pattern[2:15, 2:15] = np.rot90(pattern[2:15, 2:15], -turn)
    c.a[disc] = pattern[disc]
    c.paint(disc & ~shift(disc, -2, -2), "b", c.a == IDX["B"])
    c.stamp(5, 4, ["aW", "a."])
    return c.outline()


def ball_roll(c, i):
    c.a[:] = ball_frame(i).a


# ---------------------------------------------------------------- pot
def pot(c, sq=0, lean=0, glow=1, peek=None):
    """sq: positive squashes (wider, lower). lean: moves the upper half sideways."""
    top = 20 + sq
    wide = sq * 0.6
    tx = 32 + lean
    for s in (-1, 1):
        c.fill(c.ellipse(32 + s * 15, 56, 6, 3), "u")
    belly = c.ellipse(32 + lean * .5, 41.5 + sq / 2, 26.5 + wide, 16 - sq / 2)
    neck = c.poly([(tx - 17 - wide, top), (tx + 17 + wide, top), (tx + 21 + wide, top + 11), (tx - 21 - wide, top + 11)])
    body = belly | neck
    c.fill(body, "U", line=True)
    c.paint(body & ~shift(body, -4, -3), "u")
    c.paint(c.ellipse(19 + lean * .5 - wide, 36 + sq, 4, 7.5, 28), "v", body)
    c.stamp(int(17 + lean * .5 - wide), 32 + sq, ["W", "W"])
    band = c.ellipse(32 + lean * .4, 34 + sq * .7, 34, 13) & ~c.ellipse(32 + lean * .4, 29.5 + sq * .7, 34, 13) & (c.y > 36)
    c.paint(band, "T", body)
    for x in (18, 32, 46):                             # charms on the band
        cy = 46 + int(sq * .7) - (2 if x != 32 else 0)
        c.stamp(int(x + lean * .4) - 2, cy - 2, ["..t..", ".tYt.", "tYWYt", ".tYt.", "..t.."])
    rim = c.ellipse(tx, top, 21 + wide, 7.2)
    c.fill(rim, "T", line=True)
    c.paint(rim & ~shift(rim, 0, 1), "t")
    hole = c.ellipse(tx, top + .3, 17.5 + wide, 4.8)
    c.fill(hole, "g", line=True)
    c.paint(c.ellipse(tx, top + 3, 13 + wide, 3), "u", hole)
    c.paint(c.ellipse(tx, top + 4.2, 8 + wide, 2), "U" if glow < 2 else "t", hole)
    if glow:
        for dx, dy in ((-8, 0), (6, -1), (1, 1)):
            c.stamp(int(tx + dx), int(top + dy), ["t"])
    if peek is not None:                               # the cat looks out of the opening
        c.outline()
        c.a = double(c.a)
        cat = cat_canvas()
        head(cat, tx, top + peek, eyes="wide", ears="up")
        cat.cat_outline()
        rim, hole = (m.repeat(2, 0).repeat(2, 1) for m in (rim, hole))
        show = ((cat.y < top) | hole) & (cat.a > 0)
        c.a[show] = cat.a[show]
        lip = rim & ~hole & (cat.y > top + 1)
        c.a[widen(lip, 2) & show & ~lip] = IDX["K"]
        if peek < 6:                                   # paws hooked over the rim
            for s in (-1, 1):
                paw = cat.ellipse(tx + s * 13, top + 4.5, 3.4, 2.6)
                c.a[widen(paw, 2)] = IDX["W"]
                c.a[paw] = IDX["N"]


def pot_idle(c, i):
    pot(c)


def pot_shake(c, i):
    sq, lean = ((0, -2), (2, 0), (0, 2), (-2, 0))[i]
    pot(c, sq, lean, glow=1)
    if i in (0, 2):
        s = -1 if i == 0 else 1
        for y in (15, 24):
            mark = ["t..", ".t.", ".tt", "..t"]
            c.stamp(int(32 + s * 27 - 1), y, mark if s > 0 else [r[::-1] for r in mark])


def pot_peek(c, i):
    sq, lean, peek = ((2, -1, 8), (-1, 1, 0), (1, -1, 1))[i]
    pot(c, sq, lean, peek=peek)


def pot_burst(c, i):
    if i == 0:
        pot(c, 4, 0, glow=2)
    elif i == 1:
        pot(c, -2, 0, glow=2)
        star = []
        for k in range(16):
            a = math.pi * k / 8 - math.pi / 2
            r = (26, 11)[k % 2] if k % 4 != 2 else 19
            star.append((32 + r * math.cos(a), 18 + r * math.sin(a) * (0.55 if math.sin(a) > 0 else 0.56)))
        flash = c.poly(star)
        c.fill(flash, "Y", line=True)
        c.paint(c.ellipse(32, 18, 14, 7), "l", flash)
        c.paint(c.ellipse(32, 18, 9, 4.5), "W", flash)
    else:
        pot(c, 2, 0, glow=2)
        for x, y in ((14, 9), (30, 5), (49, 11), (40, 13)):
            c.stamp(x, y, [".Y.", "YWY", ".Y."])


POTS = {f.__name__: f for f in (pot_idle, pot_shake, pot_peek, pot_burst)}


# ---------------------------------------------------------------- effects and emotes
def puff(c, x, y, r):
    mask = c.ellipse(x, y, r, r)
    c.fill(mask, "2")
    c.a[grow(mask) & ~mask & ((c.a == IDX["1"]) | (c.a == IDX["2"]))] = IDX["3"]
    c.paint(mask & ~shift(mask, -2, -2), "3")
    c.paint(c.ellipse(x - r * .2, y - r * .25, r * .62, r * .55), "1", mask)


def smoke(c, i):
    ring = [(math.cos(k * math.pi / 4 + .3), math.sin(k * math.pi / 4 + .3)) for k in range(8)]
    if i < 5:
        dist, r, core = ((5, 5, 8), (11, 9, 14), (18, 11, 21), (19, 11, 22), (19.5, 10.5, 22))[i]
        twist = i * .12
        if i:
            puff(c, 32, 32, core)
        if 2 <= i:                                     # the corners, so that a whole cat is hidden
            for x, y in ((14, 17), (50, 17), (14, 49), (50, 49)):
                puff(c, x, y, 10)
        order = sorted(range(8), key=lambda k: ring[k][1])
        for k in order:
            a = k * math.pi / 4 + .3 + twist
            puff(c, 32 + dist * math.cos(a), 32 + dist * math.sin(a), r + (k % 3) - 1)
        for dx, dy, s in ((-.2, -.15, .55), (.3, .2, .5), (-.25, .35, .42)):
            puff(c, 32 + dx * core, 32 + dy * core, core * s)
    else:
        dist, r, keep = ((17, 8, 7), (21, 5, 6), (24, 3, 5))[i - 5]
        for k in range(keep):
            a = k * 2 * math.pi / keep + i * .35
            d = dist + (k % 2) * 3 - 1
            size = max(2.0, r + (k % 3) - 1.5)
            # a wisp: a puff trailing two smaller ones along the circle
            for n, (back, scale) in enumerate(((.42, .5), (.22, .72), (0, 1))):
                if i < 7 or n:
                    puff(c, 32 + d * math.cos(a - back), 32 + d * math.sin(a - back), size * scale + .6)
        if i == 5:
            puff(c, 28, 34, 9)
            puff(c, 37, 29, 7)
            puff(c, 36, 39, 5)
            puff(c, 31, 24, 6)
            puff(c, 39, 34, 6)
    c.outline("4")


def star(c, x, y, size):
    if size >= 3:
        mask = c.stroke([(x, y - size), (x, y + size)], .6) | c.stroke([(x - size, y), (x + size, y)], .6) \
            | c.ellipse(x, y, size * .55, size * .55)
        c.fill(mask, "Y")
        c.paint(c.ellipse(x, y, 1.2, 1.2), "W")
    else:
        c.fill(c.ellipse(x, y, size * .8 + .3, size * .8 + .3), "Y")


def sparkle(c, i):
    d, size = ((3.5, 3), (8, 4), (11, 3), (12, 1))[i]
    for k in range(5):
        a = k * 2 * math.pi / 5 - math.pi / 2 + i * .15
        star(c, math.floor(16 + d * math.cos(a)) + .5, math.floor(16 + d * math.sin(a)) + .5,
             size if k % 2 == 0 else max(1, size - 1))
    if i == 0:
        star(c, 16.5, 16.5, 4)
    c.outline("y")


def laser_dot(c, i):
    c.stamp(1, 1, [".eEEe.", "eEPPEe", "EPWPEE", "EPPEEE", "eEEEEe", ".eEEe."] if i == 0 else
            [".eeee.", "eEEEEe", "eEPPEe", "eEPEEe", "eEEEEe", ".eeee."])


def emote(c, big, small, i):
    rows = (big, small)[i]
    c.stamp((16 - len(rows[0])) // 2, 15 - len(rows) - i, rows)
    c.outline()


def emote_zzz(c, i):
    a = ["......22222", ".........2.", "........2..", ".......22222", "............",
         "..22222.....", ".....2......", "....2.......", "...2........", "..22222....."]
    b = [".......2222.", "..........2.", ".........2..", "........2222",
         "............", ".222222.....", ".....22.....", "....22......", "...22.......",
         "..22........", ".222222....."]
    rows = [r.ljust(12, ".").replace("2", "a") for r in (a, b)[i]]
    c.stamp(2, 2 if i == 0 else 1, rows)
    c.outline()


def emote_heart(c, i):
    emote(c, [".EEE...EEE.", "EWWEE.EEEEE", "EWEEEEEEEEE", "EEEEEEEEEEE", "EEEEEEEEEEe",
              ".EEEEEEEEe.", "..EEEEEEe..", "...EEEEe...", "....EEe....", ".....e....."],
          [".EE...EE.", "EWEE.EEEE", "EEEEEEEEE", "EEEEEEEEe", ".EEEEEEe.", "..EEEEe..",
           "...EEe...", "....e...."], i)


def emote_alert(c, i):
    emote(c, ["YYYYY", "YWYYY", "YWYYY", "YYYYY", "YYYYy", ".YYy.", ".YYy.", ".....", ".YYy.", "YYYyy",
              ".yyy."],
          ["YYYY", "YWYY", "YYYy", "YYYy", ".Yy.", ".Yy.", "....", "YYYy", "Yyyy"], i)


def emote_question(c, i):
    emote(c, ["..aaaaa..", ".aaaaaaa.", "aaa...aaa", "aa....aaa", ".....aaa.", "....aaa..", "...aaa...",
              "...aaa...", ".........", "...aaa...", "...aaa..."],
          ["..aaaa..", ".aaaaaa.", "aa....aa", "......aa", ".....aa.", "....aa..", "...aa...",
           "........", "...aa...", "...aa..."], i)


OTHERS = {f.__name__: (f, size) for f, size in (
    (ball_roll, 16), (smoke, 64), (sparkle, 32), (laser_dot, 8), (emote_zzz, 16), (emote_heart, 16),
    (emote_alert, 16), (emote_question, 16))}

FRAMES = {
    "cat_sit": 6, "cat_walk_side": 6, "cat_walk_toward": 6, "cat_walk_away": 6, "cat_run_side": 6,
    "cat_run_toward": 6, "cat_run_away": 6, "cat_yawn": 6, "cat_sleep": 4, "cat_stretch": 6,
    "cat_groom": 8, "cat_look": 3, "cat_notice": 2, "cat_stalk": 4, "cat_pounce": 5, "cat_swat": 5,
    "cat_hold_ball": 4, "cat_paws_up": 4, "cat_hop": 3, "cat_held": 4, "cat_fall": 2, "cat_land": 3,
    "cat_startled": 3, "cat_petted": 4, "cat_confused": 4, "pot_peek": 3, "pot_idle": 1,
    "pot_shake": 4, "pot_burst": 3, "ball_roll": 4, "smoke": 8, "sparkle": 4, "laser_dot": 2,
    "emote_zzz": 2, "emote_heart": 2, "emote_alert": 2, "emote_question": 2,
}


def frame(name, i):
    """The pixels of one frame. The cat is drawn at full size, everything else at half and doubled."""
    if name in CATS:
        c = cat_canvas()
        CATS[name](c, i)
        return c.cat_outline().a
    draw, size = OTHERS[name] if name in OTHERS else (POTS[name], 64)
    c = Canvas(size)
    draw(c, i)
    if name == "pot_peek":
        return c.a
    return double(c.outline().a if name in POTS else c.a)


def strip(name):
    frames = [picture(frame(name, i)) for i in range(FRAMES[name])]
    size = frames[0].width
    out = Image.new("RGBA", (size * len(frames), size))
    for i, f in enumerate(frames):
        out.paste(f, (i * size, 0))
    return out


# ---------------------------------------------------------------- icons
ICON16 = [
    ".WW..........WW.",
    "WNNW........WNNW",
    "WNNNW......WNNNW",
    "WNNNNWWWWWWNNNNW",
    "WNNNNNNNNNNNNNNW",
    "WNNNNNNNNNNNNNNW",
    "WNNWWNNNNNNWWNNW",
    "WNWWWWNNNNWWWWNW",
    "WNWNNWNNNNWNNWNW",
    "WNWNNWNNNNWNNWNW",
    "WNWWWWNNNNWWWWNW",
    "WNNWWNNNNNNWWNNW",
    "WNNNNNNNNNNNNNNW",
    ".WNNNNNNNNNNNNW.",
    "..WWNNNNNNNNWW..",
    "....WWWWWWWW....",
]


def face48(c):
    """The 48 px face, drawn at its own size."""
    ears = [c.poly([(24 + s * 20, 2.5), (24 + s * 21, 26), (24 + s * 4, 12)]) for s in (-1, 1)]
    skull = c.ellipse(24, 27, 20, 16.5) | c.ellipse(24, 31, 21, 12)
    c.fill(skull | ears[0] | ears[1], "N")
    eye = ["..WWWWW..", ".WWWWWWW.", "WWWNNNWWW", "WWWNNNWWW", "WWWNNNWWW", "WWWNNNWWW", "WWWNNNWWW",
           ".WWWWWWW.", "..WWWWW.."]
    c.stamp(10, 22, eye)
    c.stamp(29, 22, eye)


def icons():
    c = Canvas(16)
    c.stamp(0, 0, ICON16)
    out = {16: c.image()}
    big = cat_canvas(48, 1)
    face48(big)
    out[48] = big.outline("W").image()
    for size, k in ((32, 1), (256, 8)):
        c = cat_canvas(32, k)
        head(c, 16, 19.5)
        out[size] = c.cat_outline().image()
    return out


# ---------------------------------------------------------------- writing
def digest(data):
    return hashlib.sha256(data).hexdigest()


def write(path, img, manifest, force):
    """Writes a PNG unless an existing one is not our own work."""
    buf = io.BytesIO()
    img.save(buf, "PNG", optimize=True)
    data = buf.getvalue()
    key = path.relative_to(ROOT).as_posix()
    if path.exists() and not force:
        old = digest(path.read_bytes())
        if old != digest(data) and old != manifest.get(key):
            print(f"kept {key}: not written by this script (use --force to replace it)")
            return 0
    path.write_bytes(data)
    manifest[key] = digest(data)
    return 1


def main():
    force = "--force" in sys.argv[1:]
    SPRITES.mkdir(parents=True, exist_ok=True)
    ICONS.mkdir(parents=True, exist_ok=True)
    manifest = json.loads(MANIFEST.read_text()) if MANIFEST.exists() else {}
    written = 0
    for name in FRAMES:
        written += write(SPRITES / f"{name}.png", strip(name), manifest, force)
    for size, img in icons().items():
        written += write(ICONS / f"icon_{size}.png", img, manifest, force)
    MANIFEST.write_text(json.dumps(manifest, indent=1, sort_keys=True) + "\n")
    print(f"{written} of {len(FRAMES) + 4} files written")


if __name__ == "__main__":
    main()
