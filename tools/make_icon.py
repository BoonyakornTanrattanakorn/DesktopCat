"""Builds res/app.ico from assets/icon/icon_{16,32,48,256}.png and reads it back.

Usage: python tools/make_icon.py

The container is written by hand so that every size is exactly its own drawing, never a resample:
32-bit bitmaps for the small sizes, PNG for 256.
"""
import io
import struct
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parent.parent
SIZES = (16, 32, 48, 256)


def source(size):
    img = Image.open(ROOT / f"assets/icon/icon_{size}.png").convert("RGBA")
    if img.size != (size, size):
        raise SystemExit(f"icon_{size}.png is {img.width}x{img.height}, must be {size}x{size}")
    return img


def payload(img):
    size = img.width
    if size == 256:
        buf = io.BytesIO()
        img.save(buf, "PNG", optimize=True)
        return buf.getvalue()
    # header (height covers colour and mask), pixels bottom up, then the 1-bit mask
    header = struct.pack("<IiiHHIIiiII", 40, size, size * 2, 1, 32, 0, 0, 0, 0, 0, 0)
    pixels = img.transpose(Image.FLIP_TOP_BOTTOM).tobytes("raw", "BGRA")
    row = (size + 31) // 32 * 4
    mask = bytearray(row * size)
    for y in range(size):
        for x in range(size):
            if img.getpixel((x, size - 1 - y))[3] == 0:
                mask[y * row + x // 8] |= 0x80 >> (x % 8)
    return header + pixels + bytes(mask)


def main():
    images = [source(s) for s in SIZES]
    data = [payload(i) for i in images]
    out = struct.pack("<HHH", 0, 1, len(SIZES))
    offset = 6 + 16 * len(SIZES)
    for size, blob in zip(SIZES, data):
        out += struct.pack("<BBBBHHII", size % 256, size % 256, 0, 0, 1, 32, len(blob), offset)
        offset += len(blob)
    path = ROOT / "res/app.ico"
    path.write_bytes(out + b"".join(data))

    ico = Image.open(path)
    assert ico.info["sizes"] == {(s, s) for s in SIZES}, ico.info["sizes"]
    for size, img in zip(SIZES, images):
        back = ico.ico.getimage((size, size)).convert("RGBA")
        same = all(a == b or (a[3] == b[3] == 0)
                   for a, b in zip(back.get_flattened_data(), img.get_flattened_data()))
        assert back.size == img.size and same, f"{size}px differs after reading back"
    print(f"res/app.ico: {', '.join(map(str, SIZES))} px, {path.stat().st_size} bytes, verified")


if __name__ == "__main__":
    main()
