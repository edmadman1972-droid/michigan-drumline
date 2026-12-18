# Measures the character of kick, toms and cymbals in a drum-kit recording.
# usage: kit_profile.py file.wav [t_start t_end]
import sys, numpy as np, scipy.io.wavfile as wf, scipy.signal as ss
sr, x = wf.read(sys.argv[1]); x = x.astype(float) / 32768.0
m = x.mean(axis=1) if x.ndim > 1 else x
if len(sys.argv) > 3: m = m[int(float(sys.argv[2]) * sr):int(float(sys.argv[3]) * sr)]
D = 48; fs = sr / D
def benv(lo, hi):
    sos = ss.butter(4, [lo / (sr / 2), min(hi, sr / 2 - 100) / (sr / 2)], 'band', output='sos')   # stable at low frequencies
    e = np.abs(ss.hilbert(ss.sosfiltfilt(sos, m)))
    bl, al = ss.butter(2, 120 / (sr / 2)); return np.maximum(ss.filtfilt(bl, al, e), 1e-9)[::D]
def onsets(e, rel, gap):
    d = np.maximum(0, np.diff(e)); pk, _ = ss.find_peaks(d, height=np.percentile(d, 99) * rel, distance=int(gap * fs)); return pk
def fall(e, k, level, maxs=1.5):
    seg = 20 * np.log10(e[k:k + int(maxs * fs)] / e[k] + 1e-12); run = 3
    c = np.convolve((seg < level).astype(int), np.ones(run, int), 'valid'); w = np.where(c == run)[0]
    return 1000 * w[0] / fs if len(w) else float('nan')
def spectrum(idx, ms0, ms1, n=1 << 16):
    fr = np.fft.rfftfreq(n, 1 / sr); acc = 0
    for k in idx:
        a = k * D + int(ms0 * sr / 1000); b = k * D + int(ms1 * sr / 1000)
        if b <= len(m): acc = acc + np.abs(np.fft.rfft(m[a:b] * np.hanning(b - a), n))
    return fr, acc
def peaks(fr, acc, lo, hi, n=5, prom=0.08):
    r = (fr >= lo) & (fr < hi); p, _ = ss.find_peaks(acc[r], distance=30, prominence=acc[r].max() * prom)
    top = sorted(sorted(p, key=lambda i: -acc[r][i])[:n]); ref = acc[r][top].max()
    return [(fr[r][i], 20 * np.log10(acc[r][i] / ref)) for i in top]

# ---- kick: low band hits that dominate the snare band
low, mid, hi = benv(40, 120), benv(180, 1000), benv(5000, 14000)
k_on = [k for k in onsets(low, 0.35, 0.12) if low[k + 3] / (mid[k + 3] + 1e-9) > 0.8]
print(f"kick hits: {len(k_on)}")
if k_on:
    fr, acc = spectrum(k_on, 5, 150)
    print("  kick tone: " + ", ".join(f"{f:.0f} Hz ({d:.0f} dB)" for f, d in peaks(fr, acc, 35, 250, 3)))
    # pitch drop: dominant low frequency early vs later
    f1, a1 = spectrum(k_on, 2, 30, 1 << 15); f2, a2 = spectrum(k_on, 40, 140, 1 << 15)
    r = (f1 > 35) & (f1 < 200)
    print(f"  pitch at the attack {f1[r][np.argmax(a1[r])]:.0f} Hz -> settles at {f2[r][np.argmax(a2[r])]:.0f} Hz")
    t12 = np.nanmedian([fall(low, k + 2, -12) for k in k_on]); t24 = np.nanmedian([fall(low, k + 2, -24) for k in k_on])
    print(f"  boom falls 12 dB in {t12:.0f} ms, 24 dB in {t24:.0f} ms")
    beater = benv(2000, 6000)
    ratio = np.median([beater[k + 1] / low[k + 3] for k in k_on])
    print(f"  beater click (2-6 kHz) vs boom: {20*np.log10(ratio):.0f} dB")

# ---- toms: tonal hits 70-400 Hz that ring, excluding kick onsets
tb = benv(70, 400)
t_on = [k for k in onsets(tb, 0.5, 0.15) if all(abs(k - j) > 0.05 * fs for j in k_on)]
ring = [k for k in t_on if fall(tb, k + 2, -12) > 120]
print(f"ringing tom-like hits: {len(ring)}")
if ring:
    fr, acc = spectrum(ring, 20, 250)
    pk = peaks(fr, acc, 70, 450, 4, 0.12); f0 = pk[0][0]
    print("  tom tones: " + ", ".join(f"{f:.0f} Hz ({f/f0:.2f}x, {d:.0f} dB)" for f, d in pk))
    print(f"  tom ring falls 12 dB in {np.nanmedian([fall(tb, k + 2, -12) for k in ring]):.0f} ms, 24 dB in {np.nanmedian([fall(tb, k + 2, -24) for k in ring]):.0f} ms")

# ---- cymbals: high-band hits with long tails
c_on = [k for k in onsets(hi, 0.6, 0.25) if fall(hi, k + 1, -12) > 250]
print(f"cymbal crashes/rides with long tails: {len(c_on)}")
if c_on:
    fr, acc = spectrum(c_on, 10, 300)
    E = lambda a, b: (acc[(fr >= a) & (fr < b)] ** 2).sum(); tot = E(300, 16000)
    cen = (fr * acc ** 2)[(fr > 300) & (fr < 16000)].sum() / tot
    print(f"  cymbal brightness {cen:.0f} Hz; 300-2k {100*E(300,2000)/tot:.0f}%, 2-6k {100*E(2000,6000)/tot:.0f}%, 6-16k {100*E(6000,16000)/tot:.0f}%")
    print(f"  cymbal wash falls 12 dB in {np.nanmedian([fall(hi, k + 1, -12, 4) for k in c_on]):.0f} ms, 24 dB in {np.nanmedian([fall(hi, k + 1, -24, 4) for k in c_on]):.0f} ms")
