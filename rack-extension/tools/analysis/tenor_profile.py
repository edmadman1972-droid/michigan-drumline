# Finds the individual tenor drums in a recording and measures each one:
# pitch, ringing tones, how long it rings, stick attack and brightness.
# usage: tenor_profile.py file.wav [t_start t_end]
import sys, numpy as np, scipy.io.wavfile as wf, scipy.signal as ss
sr, x = wf.read(sys.argv[1]); x = x.astype(float) / 32768.0
m = x.mean(axis=1) if x.ndim > 1 else x
if len(sys.argv) > 3: m = m[int(float(sys.argv[2]) * sr):int(float(sys.argv[3]) * sr)]
D = 48; fs = sr / D
def benv(sig, lo, hi):
    sos = ss.butter(4, [lo / (sr / 2), min(hi, sr / 2 - 100) / (sr / 2)], 'band', output='sos')
    e = np.abs(ss.hilbert(ss.sosfiltfilt(sos, sig))); sl = ss.butter(2, 120 / (sr / 2), output='sos')
    return np.maximum(ss.sosfiltfilt(sl, e), 1e-9)[::D]
full = benv(m, 120, 12000); d = np.maximum(0, np.diff(full))
on, _ = ss.find_peaks(d, height=np.percentile(d, 99.5) * 0.12, distance=int(0.06 * fs))
gaps = np.diff(np.r_[on, len(full)]) / fs
fr = np.fft.rfftfreq(1 << 15, 1 / sr)
hits = []
for k, g in zip(on, gaps):
    a = k * D + int(0.012 * sr); b = k * D + int(min(0.12, max(0.05, g - 0.005)) * sr)
    if b > len(m): continue
    sp = np.abs(np.fft.rfft(m[a:b] * np.hanning(b - a), 1 << 15)); r = (fr > 140) & (fr < 1200)
    f0 = fr[r][np.argmax(sp[r])]; hits.append((k, f0, g, full[k + 2]))
hits = np.array(hits)
print(f"{len(hits)} hits found")
# cluster pitches (semitone-close hits are the same drum)
pitch = np.sort(hits[:, 1]); groups = [[pitch[0]]]
for p in pitch[1:]:
    if 12 * np.log2(p / np.median(groups[-1])) < 0.9: groups[-1].append(p)
    else: groups.append([p])
drums = [np.median(g) for g in groups if len(g) >= 2]
print("drums (lowest to highest), hits per drum:")
for f in drums:
    sel = [h for h in hits if abs(12 * np.log2(h[1] / f)) < 0.9]
    print(f"  {f:6.0f} Hz  x{len(sel)}")
print("intervals between neighbouring drums (semitones): " + ", ".join(f"{12*np.log2(b/a):.1f}" for a, b in zip(drums, drums[1:])))
# per-drum detail: use the hits with the most room after them
for f in drums:
    sel = sorted([h for h in hits if abs(12 * np.log2(h[1] / f)) < 0.9], key=lambda h: -h[2])[:4]
    acc = 0; n_ok = 0; dec12 = []; dec24 = []; cen = []
    for k, f0, g, _ in sel:
        k = int(k); a = k * D + int(0.012 * sr); b = k * D + int(min(0.25, g - 0.005) * sr)
        if b - a < int(0.04 * sr): continue
        w = m[a:b]; sp = np.abs(np.fft.rfft(w * np.hanning(len(w)), 1 << 15)); acc = acc + sp; n_ok += 1
        e = benv(m[k * D:k * D + int(g * sr)], f * 0.85, f * 1.15)
        if len(e) > 10:
            e = e[int(np.argmax(e[:int(0.02 * fs)])):]; db = 20 * np.log10(e / e[0])
            def tt(L):
                c = np.convolve((db < L).astype(int), np.ones(3, int), 'valid'); w2 = np.where(c == 3)[0]
                return 1000 * w2[0] / fs if len(w2) else np.nan
            dec12.append(tt(-12)); dec24.append(tt(-24))
        s2 = np.abs(np.fft.rfft(m[k * D:k * D + int(0.03 * sr)], 1 << 13)) ** 2; f2 = np.fft.rfftfreq(1 << 13, 1 / sr)
        rr = (f2 > 100) & (f2 < 16000); cen.append((f2[rr] * s2[rr]).sum() / s2[rr].sum())
    if not n_ok: continue
    r = (fr > f * 0.9) & (fr < f * 5); p, _ = ss.find_peaks(acc[r], distance=25, prominence=acc[r].max() * 0.07)
    top = sorted(sorted(p, key=lambda i: -acc[r][i])[:5]); ref = acc[r][top].max()
    modes = ", ".join(f"{fr[r][i]/f:.2f}x ({20*np.log10(acc[r][i]/ref):.0f} dB)" for i in top)
    print(f"  drum {f:4.0f} Hz: tones {modes}; rings 12 dB {np.nanmedian(dec12):.0f} ms, 24 dB {np.nanmedian(dec24):.0f} ms (where measurable); attack brightness {np.median(cen):.0f} Hz")
