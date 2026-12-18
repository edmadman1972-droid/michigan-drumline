# Profiles isolated hits (one sound, gaps between hits): pitch, bends, decay, click, brightness.
# usage: hit_profile.py file.wav kind     kind = bass | cymbal
import sys, numpy as np, scipy.io.wavfile as wf, scipy.signal as ss
sr, x = wf.read(sys.argv[1]); m = x.astype(float).mean(axis=1) / 32768.0; kind = sys.argv[2]
D = 48; fs = sr / D
def benv(lo, hi):
    sos = ss.butter(4, [lo / (sr / 2), min(hi, sr / 2 - 100) / (sr / 2)], 'band', output='sos')
    e = np.abs(ss.hilbert(ss.sosfiltfilt(sos, m))); sl = ss.butter(2, 120 / (sr / 2), output='sos')
    return np.maximum(ss.sosfiltfilt(sl, e), 1e-9)[::D]
full = benv(30, 16000); d = np.maximum(0, np.diff(full))
on, _ = ss.find_peaks(d, height=d.max() * 0.1, distance=int(0.5 * fs))
on = on[on < len(full) - int(0.5 * fs)]
def fall(e, k, level, maxs=4.0):
    k = k + int(np.argmax(e[k:k + int(0.02 * fs)]))
    seg = 20 * np.log10(e[k:k + int(maxs * fs)] / e[k] + 1e-12); c = np.convolve((seg < level).astype(int), np.ones(3, int), 'valid'); w = np.where(c == 3)[0]
    return 1000 * w[0] / fs if len(w) else float('nan')
def spec(ms0, ms1, n=1 << 16):
    fr = np.fft.rfftfreq(n, 1 / sr); acc = 0
    for k in on:
        a = k * D + int(ms0 * sr / 1000); b = k * D + int(ms1 * sr / 1000)
        if b <= len(m): acc = acc + np.abs(np.fft.rfft(m[a:b] * np.hanning(b - a), n))
    return fr, acc
if kind == "bass":
    low = benv(40, 200)
    fr, acc = spec(5, 150); r = (fr > 35) & (fr < 250); p, _ = ss.find_peaks(acc[r], distance=30, prominence=acc[r].max() * 0.08)
    top = sorted(sorted(p, key=lambda i: -acc[r][i])[:3]); ref = acc[r][top].max()
    print("tone: " + ", ".join(f"{fr[r][i]:.0f} Hz ({20*np.log10(acc[r][i]/ref):.0f} dB)" for i in top))
    f1, a1 = spec(2, 30, 1 << 15); f2, a2 = spec(40, 140, 1 << 15); rr = (f1 > 35) & (f1 < 250)
    print(f"pitch at the attack {f1[rr][np.argmax(a1[rr])]:.0f} Hz -> settles at {f2[rr][np.argmax(a2[rr])]:.0f} Hz")
    print(f"boom falls 12 dB in {np.nanmedian([fall(low, k, -12) for k in on]):.0f} ms, 24 dB in {np.nanmedian([fall(low, k, -24) for k in on]):.0f} ms")
    click = benv(2000, 6000); print(f"beater click vs boom: {20*np.log10(np.median([click[k+1]/low[k+3] for k in on])):.0f} dB")
else:
    hi = benv(5000, 14000); fr, acc = spec(10, 300)
    E = lambda a, b: (acc[(fr >= a) & (fr < b)] ** 2).sum(); tot = E(300, 16000)
    cen = (fr * acc ** 2)[(fr > 300) & (fr < 16000)].sum() / tot
    print(f"brightness {cen:.0f} Hz; 300-2k {100*E(300,2000)/tot:.0f}%, 2-6k {100*E(2000,6000)/tot:.0f}%, 6-16k {100*E(6000,16000)/tot:.0f}%")
    print(f"wash falls 12 dB in {np.nanmedian([fall(hi, k, -12) for k in on]):.0f} ms, 24 dB in {np.nanmedian([fall(hi, k, -24) for k in on]):.0f} ms")
