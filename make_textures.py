"""make_textures.py - render Nebula's factory textures into Content/Textures/ (1.20, Phase 28).

Every texture is synthesised here from sine partials and noise (numpy, fixed seeds), so the
files carry no third-party material: they are part of Nebula (same licence as the code, see LICENSE). Re-running the
script writes the same bytes.

    python plugins/Nebula/make_textures.py

Format: 44.1 kHz, mono, 16-bit PCM, 12 s, peak -1 dBFS. Pitch: C2 as the MPC names notes
(MIDI 48, 130.81 Hz) - the note Nebula assumes when a file name has no note suffix. Nebula
crossfades the loop and level-matches every texture itself, so none of that is baked in here.
"""
import os
import struct
import sys

import numpy as np

SR = 44100
SEC = 12.0
N = int(SR * SEC)
F0 = 440.0 * 2.0 ** ((48 - 69) / 12.0)   # MIDI 48 = C2 (MPC) = 130.81 Hz
HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "Content", "Textures")
t = np.arange(N) / SR


def smooth_noise(rng, n_points, length=N):
    """Slow random curve (-1..1): n_points random values joined by cosine interpolation."""
    pts = rng.uniform(-1.0, 1.0, n_points + 1)
    x = np.linspace(0.0, n_points, length, endpoint=False)
    i = x.astype(int)
    f = x - i
    w = 0.5 - 0.5 * np.cos(np.pi * f)
    return pts[i] * (1.0 - w) + pts[i + 1] * w


def stft_filter(x, gain_fn, nfft=2048, hop=512):
    """Filter x with a time-varying magnitude response gain_fn(freqs, time_s) (overlap-add)."""
    win = np.hanning(nfft)
    freqs = np.fft.rfftfreq(nfft, 1.0 / SR)
    pad = np.concatenate([np.zeros(nfft), x, np.zeros(nfft)])
    out = np.zeros_like(pad)
    norm = np.zeros_like(pad)
    for s in range(0, len(pad) - nfft, hop):
        spec = np.fft.rfft(pad[s:s + nfft] * win)
        spec *= gain_fn(freqs, (s - nfft + nfft / 2) / SR)
        out[s:s + nfft] += np.fft.irfft(spec, nfft) * win
        norm[s:s + nfft] += win * win
    out /= np.maximum(norm, 1e-6)
    return out[nfft:nfft + len(x)]


def partial(freq, amp, phase=0.0, vib=None):
    """Sine partial; vib = optional pitch deviation curve in cents."""
    if vib is None:
        return amp * np.sin(2.0 * np.pi * freq * t + phase)
    inst = freq * 2.0 ** (vib / 1200.0)
    ph = 2.0 * np.pi * np.cumsum(inst) / SR + phase
    return amp * np.sin(ph)


def bump(f, centre, width):
    return np.exp(-0.5 * ((f - centre) / width) ** 2)


def choir():
    """Soft vowel pad: harmonic partials under formants moving 'ah' -> 'oh' -> 'oo', 3 detuned
    choir copies, breath noise through the same formants."""
    rng = np.random.default_rng(101)
    morph = 0.5 + 0.5 * smooth_noise(rng, 3)          # 0 = ah, 1 = oo
    vowels = np.array([[730.0, 1090.0, 2440.0], [570.0, 840.0, 2410.0], [300.0, 870.0, 2240.0]])
    def formants(f, m):
        a = np.interp(m, [0, 0.5, 1], vowels[:, 0])
        b = np.interp(m, [0, 0.5, 1], vowels[:, 1])
        c = np.interp(m, [0, 0.5, 1], vowels[:, 2])
        return bump(f, a, 90) + 0.6 * bump(f, b, 110) + 0.25 * bump(f, c, 160) + 0.02
    x = np.zeros(N)
    for copy, cents in enumerate((-7.0, 0.0, 6.0)):
        vib = cents + 4.0 * smooth_noise(rng, 10) + 3.0 * np.sin(2 * np.pi * (4.7 + copy * 0.4) * t)
        for k in range(1, 40):
            fk = F0 * k
            if fk > 7000:
                break
            m = morph
            amp = formants(fk, m) / k ** 0.3
            x += partial(fk, 1.0, rng.uniform(0, 2 * np.pi), vib) * amp
    breath = rng.standard_normal(N)
    breath = stft_filter(breath, lambda f, s: formants(f, float(np.interp(s, t, morph))) * 0.5)
    return x / 3.0 + 0.8 * breath


def glass():
    """Glassy drone: partials on C with slightly stretched upper ratios, each with its own slow
    shimmer, plus a faint airy noise."""
    rng = np.random.default_rng(202)
    ratios = [1.0, 2.0, 3.0, 4.0, 5.04, 6.06, 8.1, 10.2, 12.3]
    amps = [1.0, 0.7, 0.45, 0.4, 0.3, 0.25, 0.2, 0.12, 0.08]
    x = np.zeros(N)
    for r, a in zip(ratios, amps):
        for det in (-3.0, 3.0):
            am = 0.6 + 0.4 * smooth_noise(rng, 6)
            vib = det + 2.0 * smooth_noise(rng, 8)
            x += partial(F0 * 2 * r, a, rng.uniform(0, 2 * np.pi), vib) * am
    air = stft_filter(rng.standard_normal(N), lambda f, s: bump(f, 6000, 2500) * 0.04)
    return x + air


def wind():
    """Wind: noise through a slowly sweeping band-pass, gusts, and a low hum on C and G."""
    rng = np.random.default_rng(303)
    centre = 900.0 * 2.0 ** (1.3 * smooth_noise(rng, 5))
    gust = 0.55 + 0.45 * smooth_noise(rng, 7)
    def g(f, s):
        c = float(np.interp(s, t, centre))
        q = float(np.interp(s, t, gust))
        return (bump(np.log2(np.maximum(f, 20.0)), np.log2(c), 0.7) * q
                + 0.15 * bump(np.log2(np.maximum(f, 20.0)), np.log2(c * 3.1), 0.4))
    x = stft_filter(rng.standard_normal(N), g)
    hum = partial(F0, 0.05) + partial(F0 * 1.5, 0.025) + partial(F0 * 2, 0.02)
    return x + hum


def organ():
    """Dark organ: drawbar-like harmonics in two slightly detuned ranks (slow beating), a soft
    saturation and a gentle tape wobble."""
    rng = np.random.default_rng(404)
    bars = {0.5: 0.8, 1: 1.0, 2: 0.6, 3: 0.35, 4: 0.3, 6: 0.15, 8: 0.1}
    wob = 6.0 * smooth_noise(rng, 9)
    x = np.zeros(N)
    for rank, det in ((0, -2.5), (1, 2.5)):
        for k, a in bars.items():
            x += partial(F0 * k, a, rng.uniform(0, 2 * np.pi), wob + det)
    x = np.tanh(0.6 * x) / 0.6
    swell = 0.8 + 0.2 * smooth_noise(rng, 4)
    return x * swell


def bells():
    """Distant bells: random pings on the C major pentatonic (3 octaves) with inharmonic bell
    partials and long decays, over a quiet noise bed and a low C."""
    rng = np.random.default_rng(505)
    penta = [0, 2, 4, 7, 9]
    x = np.zeros(N)
    tt = 0.2
    while tt < SEC - 0.1:
        st = penta[rng.integers(0, 5)] + 12 * rng.integers(1, 4)
        f = F0 * 2.0 ** (st / 12.0)
        dec = rng.uniform(1.5, 4.0)
        a = rng.uniform(0.3, 1.0)
        s = int(tt * SR)
        n = N - s
        tl = np.arange(n) / SR
        env = np.exp(-tl / dec) * (1.0 - np.exp(-tl / 0.004))
        for r, pa, pd in ((1.0, 1.0, 1.0), (2.76, 0.4, 0.5), (5.4, 0.2, 0.3), (0.5, 0.3, 1.4)):
            if f * r < 12000:
                x[s:] += a * pa * np.sin(2 * np.pi * f * r * tl) * env ** (1.0 / pd)
        tt += rng.uniform(0.35, 1.1)
    bed = stft_filter(rng.standard_normal(N), lambda fr, s: 0.05 / np.sqrt(np.maximum(fr, 50.0) / 50.0))
    return 0.5 * x + bed + partial(F0, 0.15) + partial(F0 * 2, 0.05)


TEXTURES = [("01 Choir", choir), ("02 Glass", glass), ("03 Wind", wind), ("04 Organ", organ), ("05 Bells", bells)]


def write_wav(path, x):
    x = x - np.mean(x)
    x = x / np.max(np.abs(x)) * 10 ** (-1.0 / 20.0)
    pcm = np.clip(np.round(x * 32767.0), -32768, 32767).astype("<i2").tobytes()
    hdr = b"RIFF" + struct.pack("<I", 36 + len(pcm)) + b"WAVE"
    hdr += b"fmt " + struct.pack("<IHHIIHH", 16, 1, 1, SR, SR * 2, 2, 16)
    hdr += b"data" + struct.pack("<I", len(pcm))
    with open(path, "wb") as fh:
        fh.write(hdr + pcm)


def main():
    os.makedirs(OUT, exist_ok=True)
    for name, fn in TEXTURES:
        path = os.path.join(OUT, name + ".wav")
        write_wav(path, fn())
        print("wrote", os.path.relpath(path, HERE), "%.0f KB" % (os.path.getsize(path) / 1024))
    return 0


if __name__ == "__main__":
    sys.exit(main())
