# Measures a snare sound's character: tone modes, attack, how each band decays.
# usage: snare_profile.py file.wav t_start t_end
import sys, numpy as np, scipy.io.wavfile as wf, scipy.signal as ss
sr, x = wf.read(sys.argv[1]); x = x.astype(float) / 32768.0
m = x.mean(axis=1) if x.ndim > 1 else x
t0, t1 = float(sys.argv[2]), float(sys.argv[3])
m = m[int(t0 * sr):int(t1 * sr)]
def benv(lo, hi):
    sos = ss.butter(4, [lo / (sr / 2), min(hi, sr / 2 - 100) / (sr / 2)], 'band', output='sos')   # stable at low frequencies
    e = np.abs(ss.hilbert(ss.sosfiltfilt(sos, m)))
    bl, al = ss.butter(2, 120 / (sr / 2))          # smooth the envelope (~3 ms)
    return np.maximum(ss.filtfilt(bl, al, e), 1e-9)
full = benv(150, 12000); sm = ss.decimate(full, 48)
d = np.maximum(0, np.diff(sm)); pk, _ = ss.find_peaks(d, height=d.max() * 0.2, distance=90)
hits = pk * 48
# isolated hits: nothing else within 250 ms after
iso = [h for i, h in enumerate(hits) if i + 1 == len(hits) or hits[i + 1] - h > 0.25 * sr]
print(f"{len(hits)} hits, {len(iso)} with 250 ms free after them")
bands = [("body 150-400", 150, 400), ("crack 400-2k", 400, 2000), ("wires 2k-6k", 2000, 6000), ("air 6k-12k", 6000, 12000)]
envs = {n: benv(lo, hi) for n, lo, hi in bands}
res = {n: [] for n, _, _ in bands}; att = []
for h in iso:
    s = max(0, h - int(0.005 * sr))
    for n, _, _ in bands:
        e = envs[n][s:s + int(0.25 * sr)]
        if len(e) < int(0.25 * sr): continue
        k = int(np.argmax(e[:int(0.03 * sr)])); db = 20 * np.log10(e / e[k] + 1e-9)
        # ignore dips shorter than 3 ms: require the level to STAY below
        def tt(level):
            run = int(0.003 * sr); below = (db[k:] < level).astype(int)
            c = np.convolve(below, np.ones(run, int), 'valid')
            w = np.where(c == run)[0]; return 1000 * w[0] / sr if len(w) else 250
        res[n].append((tt(-12), tt(-24)))
    e = full[s:s + int(0.03 * sr)]; pkk = np.argmax(e); a10 = np.where(e > 0.1 * e[pkk])[0][0]
    att.append(1000 * (pkk - a10) / sr)
print(f"attack (10% -> peak): {np.median(att):.1f} ms")
for n, _, _ in bands:
    if res[n]:
        v = np.median(np.array(res[n]), axis=0); print(f"  {n:13s} falls 12 dB in {v[0]:5.0f} ms, 24 dB in {v[1]:5.0f} ms")
# tone modes from 10-80 ms after isolated hits
fr = np.fft.rfftfreq(1 << 16, 1 / sr); acc = 0
for h in iso:
    w = m[h + int(0.01 * sr):h + int(0.08 * sr)]
    if len(w) == int(0.07 * sr): acc = acc + np.abs(np.fft.rfft(w * np.hanning(len(w)), 1 << 16))
r = (fr > 120) & (fr < 1500)
p, _ = ss.find_peaks(acc[r], distance=60, prominence=acc[r].max() * 0.06)
top = sorted(sorted(p, key=lambda i: -acc[r][i])[:6])
f0 = fr[r][top[0]]
print("tone modes: " + ", ".join(f"{fr[r][i]:.0f} Hz ({fr[r][i]/f0:.2f}x, {20*np.log10(acc[r][i]/acc[r][top].max()):.0f} dB)" for i in top))
