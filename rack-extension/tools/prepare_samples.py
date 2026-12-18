#!/usr/bin/env python3
"""
Builds Michigan Drumline's factory sample kit from the CC0 Versilian Community Sample
Library (VCSL, https://github.com/sgossner/VCSL - "do whatever you want, even commercial
software, no credit required").

    python3 tools/prepare_samples.py /path/to/VCSL

Writes Private/Samples/*.wav (mono, 44.1 kHz, 16-bit, trimmed, attack-aligned, dynamics
kept), and tools/factory_kit.json which tools/generate.py turns into the Lua sample
properties and src/dsp/FactoryKit.h (which recording plays for which key, strength and pitch).
"""
import json, os, re, sys, warnings
import numpy as np, scipy.io.wavfile as wf, scipy.signal as ss
warnings.filterwarnings("ignore")

VCSL = sys.argv[1] if len(sys.argv) > 1 else "/home/claude/samples_src/vcsl"
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "Private", "Samples")
SR = 44100
M = "Membranophones/Struck Membranophones/"
I = "Idiophones/Struck Idiophones/"

# group name -> (folder, filename regex, max length s, fade s)
GROUPS = {
    "snare":  (M + "Legacy Snares/drum3_marching", r"snare3_(ppp|pp|p|mp|f|fff)_rr\d", 0.9, 0.3),
    "rim":    (M + "Legacy Snares/drum3_marching", r"snare3_rimshot_(f|ff)_rr\d", 1.0, 0.3),
    "click":  (M + "Legacy Snares/drum3_marching", r"snare3_click_rr\d", 0.3, 0.1),
    "tenorH": (M + "Legacy Toms/tenor_higher", r"tenorH_(pp|p|mp|mf|f|ff|fff)_rr\d", 1.2, 0.4),
    "tenorL": (M + "Legacy Toms/tenor_lower", r"tenor_(ppp|pp|mp|mf|f|ff|fff)_rr\d", 1.2, 0.4),
    "bass":   (M + "Bass Drum 3 - Legacy", r"bdrum_muted_(ppp|pp|mp|mf|ff|fff)_rr\d", 1.6, 0.6),
    "crash":  (I + "Clash Cymbals 1", r"cymbal_crash1_(pp|mp|mf|ff)\d", 4.5, 1.5),
    "choke":  (I + "Clash Cymbals 1", r"cymbal_crash1_short\d", 1.0, 0.2),
    "tap":    (I + "Suspended Cymbal 1", r"susCymb1_hit_stick_(pp|mp|f)\d", 1.6, 0.6),
}

def load(path):
    sr, x = wf.read(path)
    scale = {np.dtype("int16"): 32768.0, np.dtype("int32"): 2147483648.0}.get(x.dtype, 1.0)
    x = x.astype(np.float64) / scale
    m = x.mean(axis=1) if x.ndim > 1 else x
    if sr != SR:
        m = ss.resample_poly(m, SR, sr)
    return m

def prepare(m, max_s, fade_s):
    env = np.abs(m); thr = 0.04 * env.max()
    on = int(np.argmax(env > thr))
    start = max(0, on - int(0.0015 * SR))                 # keep 1.5 ms before the attack
    y = m[start:start + int(max_s * SR)].copy()
    f = int(fade_s * SR)
    if len(y) > f:
        y[-f:] *= np.cos(np.linspace(0, np.pi / 2, f)) ** 2   # smooth fade-out
    y[:int(0.0015 * SR)] *= np.linspace(0, 1, int(0.0015 * SR))
    y -= np.mean(y[:64]) * 0                               # (no DC correction needed)
    return y

def loudness(y):  # early energy decides the strength order
    n = int(0.06 * SR); return float(np.sqrt(np.mean(y[:n] ** 2)))

def pitch(y, lo, hi):
    w = y[int(0.015 * SR):int(0.15 * SR)]; sp = np.abs(np.fft.rfft(w * np.hanning(len(w)), 1 << 16))
    f = np.fft.rfftfreq(1 << 16, 1 / SR); r = (f > lo) & (f < hi); return float(f[r][np.argmax(sp[r])])

os.makedirs(OUT, exist_ok=True)
for old in os.listdir(OUT):
    os.remove(os.path.join(OUT, old))

kit = {"source": "Versilian Community Sample Library (VCSL), CC0 1.0", "groups": {}}
for g, (folder, pattern, max_s, fade_s) in GROUPS.items():
    files = sorted(f for f in os.listdir(os.path.join(VCSL, folder)) if re.fullmatch(pattern + r"\.wav", f))
    takes = []
    for f in files:
        y = prepare(load(os.path.join(VCSL, folder, f)), max_s, fade_s)
        dyn = re.search(r"_(ppp|pp|p|mp|mf|f|ff|fff)(?:_|\d|$)", f)
        takes.append(dict(file=f, y=y, loud=loudness(y), dyn=dyn.group(1) if dyn else "x"))
    # strength layers: group takes by dynamic marking, order layers by measured loudness
    order = {}
    for t in takes: order.setdefault(t["dyn"], []).append(t)
    layers = sorted(order.values(), key=lambda ts: np.mean([t["loud"] for t in ts]))
    peak = max(np.abs(t["y"]).max() for t in takes)
    # Soft layers of real drums can sit ~30 dB under the accents: true, but too quiet to play
    # with. Narrow the gap to roughly two thirds (in dB) while each layer keeps its own tone.
    layer_peak = [np.mean([np.abs(t["y"]).max() for t in ts]) for ts in layers]
    entries = []
    for li, ts in enumerate(layers):
        lift = (peak / layer_peak[li]) ** 0.35
        for ri, t in enumerate(ts):
            name = f"{g}_L{li + 1}_rr{ri + 1}.wav"
            y = t["y"] / peak * 0.9 * lift
            y *= min(1.0, 0.98 / np.abs(y).max())
            wf.write(os.path.join(OUT, name), SR, np.round(y * 32767).astype(np.int16))
            entries.append(dict(file=name, layer=li, source=t["file"], seconds=round(len(y) / SR, 3)))
    info = dict(layers=len(layers), takes=entries)
    if g in ("tenorH", "tenorL", "bass", "snare"):
        lo, hi = (30, 250) if g == "bass" else (70, 700)
        info["pitch_hz"] = round(float(np.median([pitch(t["y"], lo, hi) for t in takes])), 1)
    kit["groups"][g] = info
    print(f"{g:7s}: {len(entries):2d} takes in {len(layers)} strength layers" + (f", pitch {info['pitch_hz']} Hz" if "pitch_hz" in info else ""))

with open(os.path.join(ROOT, "tools", "factory_kit.json"), "w") as f:
    json.dump(kit, f, indent=1)
total = sum(os.path.getsize(os.path.join(OUT, f)) for f in os.listdir(OUT))
print(f"{len(os.listdir(OUT))} files, {total / 1e6:.1f} MB in Private/Samples")
