"""Synthesises the placeholder sounds listed in src/core/sounds.def.

    python tools/gen_sounds.py                      write assets/sounds/*.wav and check them
    python tools/gen_sounds.py --sheet out.png      also draw waveforms and spectrograms (needs Pillow)

Output is deterministic: every random number comes from a seed derived from the file name.
"""
import argparse
import re
import sys
import wave
import zlib
from pathlib import Path

import numpy as np

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "assets" / "sounds"
SR = 44100
PEAK = 10 ** (-3 / 20)


# ---------------------------------------------------------------- building blocks
def times(seconds):
    return np.arange(int(round(seconds * SR))) / SR


def curve(t, points):
    """Smooth interpolation through (position 0..1, value) points over the length of t."""
    x = t / t[-1]
    px, py = zip(*points)
    y = np.interp(x, px, py)
    k = min(len(t) // 8 * 2 + 1, 1323)  # round off the corners (30 ms)
    padded = np.pad(y, k // 2, mode="edge")
    w = np.hanning(k + 2)[1:-1]
    return np.convolve(padded, w / w.sum(), "valid")


def decay(t, tau, attack=0.001):
    return np.minimum(t / attack, 1) * np.exp(-t / tau)


def fft_filter(x, response, circular=False):
    """Zero-phase filter with the gain given by response(frequencies)."""
    n = len(x) if circular else len(x) * 2
    spectrum = np.fft.rfft(x, n)
    f = np.fft.rfftfreq(n, 1 / SR)
    return np.fft.irfft(spectrum * response(f), n)[: len(x)]


def lowpass(x, cutoff, order=4, **kw):
    return fft_filter(x, lambda f: 1 / np.sqrt(1 + (f / cutoff) ** (2 * order)), **kw)


def highpass(x, cutoff, order=4, **kw):
    return fft_filter(x, lambda f: 1 - 1 / np.sqrt(1 + (f / cutoff) ** (2 * order)), **kw)


def bandpass(x, lo, hi, **kw):
    return lowpass(highpass(x, lo, **kw), hi, **kw)


def resonance(f, centre, width):
    return 1 / np.sqrt(1 + ((f - centre) / (width / 2)) ** 2)


def sweep_filter(x, cutoff, q):
    """State variable band-pass whose centre frequency changes per sample."""
    g = np.tan(np.pi * np.minimum(cutoff, SR * 0.45) / SR)
    k = 1 / q
    a1 = 1 / (1 + g * (g + k))
    out = np.empty_like(x)
    s1 = s2 = 0.0
    for i, (v0, gi, ai) in enumerate(zip(x.tolist(), g.tolist(), a1.tolist())):
        v1 = ai * (s1 + gi * (v0 - s2))
        v2 = s2 + gi * v1
        s1 = 2 * v1 - s1
        s2 = 2 * v2 - s2
        out[i] = v1 * k
    return out


def tone(freq):
    """Sine with a time-varying frequency."""
    return np.sin(2 * np.pi * np.cumsum(freq) / SR)


def add(target, at, sound):
    i = int(at * SR)
    n = min(len(sound), len(target) - i)
    target[i : i + n] += sound[:n]


def voice(t, f0, formants, tilt=1.0, breath=0.04, rng=None):
    """Sawtooth-like harmonics weighted by moving formants.

    formants is a list of (frequency curve, bandwidth, gain curve or number).
    """
    phase = 2 * np.pi * np.cumsum(f0) / SR
    out = np.zeros_like(t)
    for k in range(1, int(9000 / f0.min()) + 1):
        hz = k * f0
        shape = 0.03
        for centre, width, gain in formants:
            shape = shape + gain * resonance(hz, centre, width)
        out += np.sin(k * phase) * shape / k ** tilt * np.clip((10000 - hz) / 1500, 0, 1)
    if breath and rng is not None:
        def mouth(f):
            return sum(np.mean(g) * resonance(f, np.mean(c), w * 3) for c, w, g in formants)

        noise = fft_filter(rng.standard_normal(len(t)), mouth)
        out += noise * breath * np.std(out) / (np.std(noise) + 1e-12)
    return out


# Vowel shapes of a small throat: first three formants and how open the mouth is.
VOWELS = {
    "m": (450, 1300, 3200, 0.25),
    "e": (750, 2300, 3600, 0.75),
    "a": (1150, 1900, 3700, 1.0),
    "o": (850, 1350, 3300, 0.8),
    "w": (550, 1000, 3000, 0.3),
}


def mouth_path(t, path):
    """path: (position, vowel) points. Returns formants and the loudness that goes with them."""
    tracks = [curve(t, [(p, VOWELS[v][i]) for p, v in path]) for i in range(4)]
    f1, f2, f3, openness = tracks
    formants = [(f1, 220, 1.0), (f2, 320, 0.8 * openness), (f3, 500, 0.35 * openness)]
    return formants, 0.35 + 0.65 * openness


def envelope(t, attack, release, shape=((0, 1), (1, 1))):
    end = t[-1]
    a = np.clip(t / attack, 0, 1)
    r = np.clip((end - t) / release, 0, 1)
    return np.sin(a * np.pi / 2) ** 2 * np.sin(r * np.pi / 2) ** 2 * curve(t, list(shape))


# ---------------------------------------------------------------- the sounds
def meow(rng, variant):
    # length, pitch contour, mouth movement, vibrato depth, breath, roughness
    length, pitch, path, vib, breath, rough = [
        (0.40, [(0, 560), (0.35, 800), (1, 600)],
         [(0, "m"), (0.2, "e"), (0.5, "a"), (1, "w")], 0.010, 0.05, 0.0),
        (0.69, [(0, 520), (0.3, 760), (0.65, 690), (1, 470)],
         [(0, "m"), (0.15, "e"), (0.4, "a"), (0.7, "o"), (1, "w")], 0.022, 0.06, 0.0),
        (0.52, [(0, 570), (0.3, 640), (0.55, 590), (1, 880)],
         [(0, "m"), (0.25, "e"), (0.6, "a"), (1, "e")], 0.012, 0.05, 0.0),
        (0.60, [(0, 380), (0.3, 500), (1, 310)],
         [(0, "m"), (0.25, "a"), (0.6, "o"), (1, "w")], 0.015, 0.16, 0.45),
    ][variant % 4]
    t = times(length)
    jitter = lowpass(rng.standard_normal(len(t)), 30)
    jitter *= 0.006 / np.std(jitter)
    f0 = curve(t, pitch) * (1 + vib * np.sin(2 * np.pi * 6.3 * t) * np.clip(t / 0.15, 0, 1) + jitter)
    formants, loud = mouth_path(t, path)
    x = voice(t, f0, formants, tilt=0.9, breath=breath, rng=rng)
    if rough:
        x *= 1 - rough * (0.5 + 0.5 * tone(np.full_like(t, 47)))
    return x * loud * envelope(t, 0.06, 0.13)


def mrrp(rng, variant):
    t = times(0.26 if variant == 0 else 0.29)
    lo, hi, rate = [(430, 760, 27), (480, 880, 29)][variant % 2]
    f0 = curve(t, [(0, lo), (0.45, lo * 1.12), (1, hi)])
    formants, _ = mouth_path(t, [(0, "m"), (0.5, "o"), (1, "e")])
    x = voice(t, f0, formants, tilt=1.1, breath=0.07, rng=rng)
    roll = 0.5 - 0.5 * np.cos(2 * np.pi * rate * t)
    depth = curve(t, [(0, 0.85), (0.7, 0.75), (1, 0.3)])
    return x * (1 - depth * roll) * envelope(t, 0.025, 0.06, [(0, 0.7), (0.6, 1), (1, 0.85)])


def purr(rng, variant):
    # Everything here is periodic in the clip length and filtered circularly: a seamless loop.
    length = 2.4
    t = times(length)
    n = len(t)
    breathing = 2 * np.pi * t / length
    cycles = 60 * t / length + 0.45 * np.sin(breathing)  # about 29 Hz in, 21 Hz out
    index = np.floor(cycles).astype(int)
    starts = np.flatnonzero(np.diff(index, prepend=index[0] - 1))
    excitation = np.zeros(n)
    pulse_t = times(0.022)
    for s in starts:
        pulse = decay(pulse_t, 0.005, 0.002) * (rng.standard_normal(len(pulse_t)) * 0.55 + 1.0)
        np.add.at(excitation, (s + np.arange(len(pulse_t))) % n, pulse * rng.uniform(0.8, 1.15))

    def body(f):
        r = 0.5 * resonance(f, 55, 40) + resonance(f, 130, 70) + 1.1 * resonance(f, 270, 120)
        r += 0.7 * resonance(f, 560, 220)
        return r / np.sqrt(1 + (f / 900) ** 6) * (f ** 4 / (f ** 4 + 35 ** 4))

    x = fft_filter(excitation, body, circular=True)
    hiss = bandpass(rng.standard_normal(n), 250, 1100, circular=True)
    hiss *= 0.25 * np.std(x) / np.std(hiss)
    pulses = fft_filter(excitation, lambda f: 1 / (1 + (f / 60) ** 2), circular=True)
    x += hiss * np.clip(pulses / pulses.max(), 0, 1) * 2
    # Inhale (first 45 %) is a little louder; both ends of each breath dip.
    u = t / length
    swell = np.where(u < 0.45,
                     0.45 + 0.55 * np.abs(np.sin(np.pi * u / 0.45)) ** 0.6,
                     0.45 + 0.35 * np.abs(np.sin(np.pi * (u - 0.45) / 0.55)) ** 0.6)
    x *= swell
    x -= x.mean()
    # Start the file at its quietest point so that even a cut there is inaudible.
    quiet = np.abs(x) + np.abs(np.roll(x, 1)) + np.abs(np.roll(x, -1))
    return np.roll(x, -int(np.argmin(quiet)))


def yelp(rng, variant):
    t = times(0.27)
    f0 = curve(t, [(0, 750), (0.2, 1150), (0.55, 950), (1, 620)])
    formants, _ = mouth_path(t, [(0, "e"), (0.3, "a"), (1, "o")])
    x = voice(t, f0, formants, tilt=0.65, breath=0.22, rng=rng)
    x *= 1 - 0.3 * (0.5 + 0.5 * tone(np.full_like(t, 70)))
    return x * envelope(t, 0.012, 0.11, [(0, 1), (0.6, 0.9), (1, 0.5)])


def noise_band(rng, t, lo, hi):
    x = bandpass(rng.standard_normal(len(t)), lo, hi)
    return x / (np.abs(x).max() + 1e-12)


def land_soft(rng, variant):
    t = times(0.11)
    x = tone(70 + 110 * np.exp(-t / 0.02)) * decay(t, 0.025, 0.003)
    x += 0.55 * noise_band(rng, t, 80, 700) * decay(t, 0.016, 0.002)
    return x


def land_heavy(rng, variant):
    t = times(0.42)
    x = tone(40 + 80 * np.exp(-t / 0.04)) * decay(t, 0.11, 0.004)
    x += 0.35 * tone(85 + 120 * np.exp(-t / 0.03)) * decay(t, 0.05, 0.002)
    x += 0.6 * noise_band(rng, t, 60, 900) * decay(t, 0.035, 0.002)
    grain = times(0.018)
    for at in np.sort(rng.uniform(0.07, 0.33, 14)):
        g = noise_band(rng, grain, 900, 3800) * decay(grain, 0.003)
        add(x, at, g * rng.uniform(0.06, 0.16) * (1 - at / 0.42))
    return x


def paw_step(rng, variant):
    t = times(0.05)
    pitch = [210, 250][variant % 2]
    x = 0.7 * tone(pitch * (1 + 0.6 * np.exp(-t / 0.006))) * decay(t, 0.008, 0.002)
    x += noise_band(rng, t, 500, 2600 + 700 * variant) * decay(t, 0.006, 0.0015)
    return x


def whoosh(rng, length, path, q=1.6):
    t = times(length)
    x = sweep_filter(rng.standard_normal(len(t)), curve(t, path), q)
    x /= np.abs(x).max()
    return x * np.sin(np.pi * np.clip(t / t[-1], 0, 1) ** 0.8) ** 2


def swat(rng, variant):
    out = np.zeros(int(0.19 * SR))
    add(out, 0, 0.6 * whoosh(rng, 0.13, [(0, 900), (0.7, 3200), (1, 2200)]))
    t = times(0.07)
    tap = tone(180 + 250 * np.exp(-t / 0.008)) * decay(t, 0.014)
    tap += 0.6 * noise_band(rng, t, 700, 3500) * decay(t, 0.007)
    add(out, 0.11, tap)
    return out


def pounce(rng, variant):
    return whoosh(rng, 0.3, [(0, 350), (0.55, 1900), (1, 600)])


def ball_bounce(rng, variant):
    t = times(0.2)
    f = 190 + 190 * (1 - np.exp(-t / 0.035)) + 14 * np.sin(2 * np.pi * 28 * t) * np.exp(-t / 0.08)
    x = tone(f) * decay(t, 0.05, 0.003) + 0.3 * tone(f * 2.3) * decay(t, 0.025, 0.002)
    x += 0.5 * noise_band(rng, t, 150, 1400) * decay(t, 0.007)
    return x


def modes(t, partials):
    """Sum of decaying sines: (frequency, amplitude, decay seconds)."""
    return sum(a * np.sin(2 * np.pi * f * t) * decay(t, tau, 0.0008) for f, a, tau in partials)


def pot_enter(rng, variant):
    t = times(0.36)
    x = modes(t, [(196, 1.0, 0.09), (412, 0.7, 0.06), (687, 0.35, 0.04), (1130, 0.2, 0.025), (1780, 0.1, 0.012)])
    x += 0.6 * noise_band(rng, t, 300, 2500) * decay(t, 0.008)
    return x


def pot_rattle(rng, variant):
    out = np.zeros(int(0.4 * SR))
    t = times(0.08)
    at = 0.0
    for i in range(7):
        k = rng.uniform(0.92, 1.1) * (1.0 if i % 2 == 0 else 1.13)
        clink = modes(t, [(640 * k, 0.8, 0.018), (1510 * k, 0.7, 0.014), (2630 * k, 0.35, 0.008)])
        clink += 0.4 * noise_band(rng, t, 900, 5000) * decay(t, 0.004)
        add(out, at, clink * rng.uniform(0.55, 1.0))
        at += rng.uniform(0.035, 0.065)
    return out


def pot_pop(rng, variant):
    out = np.zeros(int(0.82 * SR))
    t = times(0.14)
    pop = tone(140 + 650 * np.exp(-t / 0.018)) * decay(t, 0.035)
    pop += 0.8 * noise_band(rng, t, 200, 5000) * decay(t, 0.012)
    add(out, 0, pop)
    notes = [1047, 1319, 1568, 2093, 1760, 2637]
    for i, f in enumerate(notes):
        c = times(0.4)
        chime = modes(c, [(f, 1.0, 0.13), (f * 2.76, 0.25, 0.05)])
        add(out, 0.07 + 0.065 * i, chime * 0.28)
    return out * np.clip((len(out) - np.arange(len(out))) / (0.2 * SR), 0, 1)


def shrink(rng, variant):
    t = times(0.6)
    f = curve(t, [(0, 980), (0.25, 620), (1, 170)]) * (1 + 0.07 * np.sin(2 * np.pi * 17 * t))
    x = (tone(f) + 0.3 * tone(f * 2) + 0.12 * tone(f * 3)) * envelope(t, 0.02, 0.2, [(0, 1), (1, 0.6)])
    poof = lowpass(rng.standard_normal(len(t)), 1600, 2)
    poof /= np.abs(poof).max()
    x = 0.75 * x + 0.9 * poof * decay(t, 0.09, 0.012)
    return x


def bonk(rng, variant):
    t = times(0.23)
    drop = 1 + 0.25 * np.exp(-t / 0.012)
    x = tone(340 * drop) * decay(t, 0.055)
    x += 0.55 * tone(815 * drop) * decay(t, 0.028)
    x += 0.25 * tone(1540 * drop) * decay(t, 0.012)
    x += 0.5 * noise_band(rng, t, 800, 4000) * decay(t, 0.003)
    return x


# ---------------------------------------------------------------- finishing and checks
def finish(x, loops):
    if not loops:
        x = highpass(x, 30, 2)
        loud = np.flatnonzero(np.abs(x) > np.abs(x).max() * 10 ** (-48 / 20))
        x = x[max(loud[0] - 44, 0) : loud[-1] + 220].copy()
        window = np.ones(len(x))
        fade_in, fade_out = 88, min(441, len(x) // 4)
        window[:fade_in] = np.sin(np.linspace(0, np.pi / 2, fade_in)) ** 2
        window[-fade_out:] = np.cos(np.linspace(0, np.pi / 2, fade_out)) ** 2
        x *= window
        x -= window * (x.sum() / window.sum())  # no DC, and the ends stay at zero
    x = x * (PEAK / np.abs(x).max())
    return np.round(x * 32767).astype("<i2")


def measure(pcm):
    x = pcm / 32768.0
    mag = np.abs(np.fft.rfft(x)) ** 2
    f = np.fft.rfftfreq(len(x), 1 / SR)
    return {
        "seconds": len(x) / SR,
        "peak_db": 20 * np.log10(np.abs(x).max()),
        "dc": x.mean(),
        "start": abs(x[0]),
        "end": abs(x[-1]),
        "centroid": (mag * f).sum() / mag.sum(),
    }


def sheet(path, sounds):
    from PIL import Image, ImageDraw

    row, wave_w, spec_w, label = 110, 520, 520, 190
    img = Image.new("RGB", (label + wave_w + spec_w + 20, row * len(sounds)), "white")
    d = ImageDraw.Draw(img)
    for i, (name, pcm, m) in enumerate(sounds):
        y = i * row
        d.text((6, y + 8), f"{name}\n{m['seconds']:.2f} s\n{m['peak_db']:.1f} dBFS\ncentroid {m['centroid']:.0f} Hz",
               fill="black")
        x = pcm / 32768.0
        mid = y + row // 2
        d.line([(label, mid), (label + wave_w, mid)], fill=(200, 200, 200))
        for col, chunk in enumerate(np.array_split(x, wave_w)):
            d.line([(label + col, mid - chunk.max() * 50), (label + col, mid - chunk.min() * 50)], fill=(30, 80, 160))
        size = 1024
        padded = np.pad(x, size // 2)
        starts = np.linspace(0, len(padded) - size, spec_w).astype(int)
        frames = np.stack([padded[s : s + size] for s in starts]) * np.hanning(size)
        db = 20 * np.log10(np.abs(np.fft.rfft(frames, axis=1)) + 1e-9)
        bins = int(8000 / SR * size)  # 0..8 kHz
        v = np.clip((db[:, :bins] - db.max() + 60) / 60, 0, 1).T[::-1]
        tile = Image.fromarray((255 - 255 * v).astype(np.uint8), "L").resize((spec_w, row - 6))
        img.paste(tile.convert("RGB"), (label + wave_w + 20, y + 3))
        d.line([(0, y), (img.width, y)], fill=(160, 160, 160))
    Path(path).parent.mkdir(parents=True, exist_ok=True)
    img.save(path)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--sheet", help="write a waveform/spectrogram PNG here")
    args = parser.parse_args()

    text = (ROOT / "src" / "core" / "sounds.def").read_text(encoding="utf-8")
    entries = re.findall(r'^SOUND\(\s*\w+\s*,\s*"(\w+)"\s*,\s*(\d+)\s*,[^,]+,[^,]+,\s*(true|false)\s*\)',
                         text, re.MULTILINE)
    missing = [name for name, _, _ in entries if name not in globals()]
    if not entries or missing:
        sys.exit(f"no synthesiser for: {', '.join(missing) or 'sounds.def could not be parsed'}")

    OUT.mkdir(parents=True, exist_ok=True)
    made, problems, total = [], [], 0
    for name, variants, loops in entries:
        loops = loops == "true"
        for v in range(int(variants)):
            label = f"{name}_{v + 1}"
            rng = np.random.default_rng(zlib.crc32(label.encode()))
            pcm = finish(globals()[name](rng, v), loops)
            file = OUT / f"{label}.wav"
            with wave.open(str(file), "wb") as w:
                w.setnchannels(1)
                w.setsampwidth(2)
                w.setframerate(SR)
                w.writeframes(pcm.tobytes())
            total += file.stat().st_size
            m = measure(pcm)
            made.append((label, pcm, m))
            line = (f"{label:14} {m['seconds']:5.2f} s  peak {m['peak_db']:6.2f}  dc {m['dc']:+.5f}  "
                    f"start {m['start']:.4f}  end {m['end']:.4f}  centroid {m['centroid']:6.0f} Hz")
            if loops:
                # The step across the loop point must be no larger than steps inside the clip.
                x = pcm / 32768.0
                seam, inner = abs(x[0] - x[-1]), np.percentile(np.abs(np.diff(x)), 99)
                line += f"  seam {seam:.4f} (99% step {inner:.4f})"
                if seam > inner:
                    problems.append(f"{label}: loop seam")
            elif m["start"] > 0.005 or m["end"] > 0.005:
                problems.append(f"{label}: does not start or end at silence")
            if abs(m["peak_db"] + 3) > 0.2 or abs(m["dc"]) > 0.002:
                problems.append(f"{label}: peak or DC")
            print(line)
    print(f"{len(made)} files, {total / 1024:.0f} KiB")
    if total > 1.5 * 1024 * 1024:
        problems.append("more than 1.5 MB in total")
    if args.sheet:
        sheet(args.sheet, made)
    if problems:
        sys.exit("PROBLEMS: " + "; ".join(problems))


if __name__ == "__main__":
    main()
