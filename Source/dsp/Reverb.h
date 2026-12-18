// Michigan Drumline - HBCU drumline Rack Extension
// "Stadium" reverb: 8-line feedback delay network with input diffusion.
// Controls: mix, size, decay, tone (damping), pre-delay, low cut, freeze, on/off (instant cut).
// All memory is allocated once in init(); process() never allocates.
#pragma once

#include "Dsp.h"
#include <cstring>

namespace br {

struct ReverbParams {
  bool enabled = true;      // off = tail is cut immediately (short fade, then buffers cleared)
  bool freeze = false;      // holds the current tail forever
  float mix = 0.25f;        // 0..1 wet amount
  float size = 0.6f;        // 0..1 (practice room -> stadium)
  float decay = 2.5f;       // seconds (RT60), 0.2..12
  float tone = 0.6f;        // 0 = dark, 1 = bright
  float predelayMs = 20.0f; // 0..250
  float lowCutHz = 180.0f;  // keeps the basses from muddying the tail
};

class Reverb {
public:
  static constexpr int kLines = 8;

  ~Reverb() { free(); }

  void init(float sampleRate) {
    free();
    sr = sampleRate;
    lineCap = int(0.40f * sr) + 8;              // up to ~400 ms per line at max size
    preCap = int(0.30f * sr) + 8;
    for (int i = 0; i < kLines; ++i) { lines[i] = new float[lineCap]; }
    pre = new float[preCap];
    for (int i = 0; i < kDiff; ++i) {
      diffCap[i] = int(diffMs[i] * 0.001f * sr) + 2;
      diff[i] = new float[diffCap[i]];
    }
    clear();
    for (int i = 0; i < kLines; ++i) curLen[i] = targetLen(i, 0.6f);
    setParams(ReverbParams());
  }

  void setParams(const ReverbParams& p) {
    prm = p;
    prm.size = clampf(p.size, 0.0f, 1.0f);
    prm.decay = clampf(p.decay, 0.2f, 12.0f);
    damp.setLowpass(1500.0f + 15000.0f * prm.tone * prm.tone, sr);
    for (int i = 0; i < kLines; ++i) dampLp[i].a = damp.a;
    lowCut.setLowpass(clampf(p.lowCutHz, 20.0f, 1000.0f), sr);
    preLen = int(clampf(p.predelayMs, 0.0f, 250.0f) * 0.001f * sr);
    if (preLen >= preCap) preLen = preCap - 1;
  }

  // Adds the wet signal (already scaled by mix) to outL/outR.
  void process(const float* inL, const float* inR, float* outL, float* outR, int n) {
    if (!lines[0]) return;
    const float wetTarget = prm.enabled ? prm.mix : 0.0f;
    const float smooth = 1.0f - std::exp(-1.0f / (0.004f * sr));   // ~4 ms smoothing

    if (!prm.enabled && wet < 1e-4f) {
      // Reverb is off and faded out: make sure the old tail is gone, then skip the work.
      if (!cleared) { clear(); cleared = true; }
      wet = 0.0f;
      return;
    }
    cleared = false;

    // Per-line feedback gain for the requested RT60 (recomputed once per block).
    float lineGain[kLines];
    for (int i = 0; i < kLines; ++i)
      lineGain[i] = prm.freeze ? 1.0f : std::pow(10.0f, -3.0f * (curLen[i] / sr) / prm.decay);

    for (int s = 0; s < n; ++s) {
      wet += (wetTarget - wet) * smooth;

      // Smoothly follow size changes (no zipper/clicks when you sweep the knob).
      float lfo = std::sin(lfoPhase); lfoPhase += kTwoPi * 0.27f / sr; if (lfoPhase > kTwoPi) lfoPhase -= kTwoPi;
      for (int i = 0; i < kLines; ++i) {
        float tgt = targetLen(i, prm.size) + (i < 2 ? lfo * 0.0006f * sr * (i ? -1.0f : 1.0f) : 0.0f);
        curLen[i] += (tgt - curLen[i]) * 0.0005f;
      }

      // Input: mono, low-cut, pre-delay, diffusion. Frozen = no new input.
      float x = prm.freeze ? 0.0f : 0.5f * (inL[s] + inR[s]);
      x = lowCut.hp(x);
      pre[preW] = x;
      int pr = preW - preLen; if (pr < 0) pr += preCap;
      x = pre[pr];
      if (++preW >= preCap) preW = 0;
      for (int d = 0; d < kDiff; ++d) x = allpass(d, x, 0.62f);

      // Read delay lines.
      float y[kLines];
      float sum = 0.0f;
      for (int i = 0; i < kLines; ++i) {
        y[i] = readFrac(i, curLen[i]);
        sum += y[i];
      }
      // Householder feedback matrix + per-line decay and damping.
      const float h = 2.0f / kLines * sum;
      float oL = 0.0f, oR = 0.0f;
      for (int i = 0; i < kLines; ++i) {
        float fb = y[i] - h;
        const float g = lineGain[i];
        if (!prm.freeze) fb = dampLp[i].lp(fb);
        float in = x * ((i & 1) ? -0.35f : 0.35f);
        lines[i][w] = flushDenormal(fb * g + in);
        oL += (i & 1) ? -y[i] : y[i];
        oR += (i & 2) ? -y[i] : y[i];
      }
      if (++w >= lineCap) w = 0;

      outL[s] += oL * 0.35f * wet;
      outR[s] += oR * 0.35f * wet;
    }
  }

  void clear() {
    for (int i = 0; i < kLines; ++i) if (lines[i]) std::memset(lines[i], 0, sizeof(float) * lineCap);
    if (pre) std::memset(pre, 0, sizeof(float) * preCap);
    for (int i = 0; i < kDiff; ++i) if (diff[i]) std::memset(diff[i], 0, sizeof(float) * diffCap[i]);
    for (int i = 0; i < kLines; ++i) dampLp[i].reset();
    lowCut.reset();
  }

private:
  static constexpr int kDiff = 4;
  const float baseMs[kLines] = {29.7f, 37.1f, 41.1f, 43.7f, 53.3f, 59.9f, 67.7f, 73.1f};
  const float diffMs[kDiff] = {4.7f, 3.6f, 12.7f, 9.3f};

  float targetLen(int i, float size) const {
    float scale = 0.35f + 4.4f * size * size;       // small room .. stadium
    float len = baseMs[i] * scale * 0.001f * sr;
    return clampf(len, 4.0f, float(lineCap - 4));
  }

  float readFrac(int i, float delay) const {
    float rp = float(w) - delay;
    while (rp < 0.0f) rp += float(lineCap);
    int i0 = int(rp); float fr = rp - float(i0);
    int i1 = i0 + 1; if (i1 >= lineCap) i1 = 0;
    return lines[i][i0] + (lines[i][i1] - lines[i][i0]) * fr;
  }

  float allpass(int d, float x, float g) {
    float* buf = diff[d];
    float delayed = buf[diffPos[d]];
    float v = flushDenormal(x + g * delayed);
    buf[diffPos[d]] = v;
    if (++diffPos[d] >= diffCap[d]) diffPos[d] = 0;
    return delayed - g * v;
  }

  void free() {
    for (int i = 0; i < kLines; ++i) { delete[] lines[i]; lines[i] = nullptr; }
    delete[] pre; pre = nullptr;
    for (int i = 0; i < kDiff; ++i) { delete[] diff[i]; diff[i] = nullptr; }
  }

  float sr = 44100.0f;
  ReverbParams prm;
  float* lines[kLines] = {nullptr};
  int lineCap = 0, w = 0;
  float curLen[kLines] = {0};
  float* pre = nullptr; int preCap = 0, preW = 0, preLen = 0;
  float* diff[kDiff] = {nullptr}; int diffCap[kDiff] = {0}; int diffPos[kDiff] = {0};
  OnePole damp, dampLp[kLines], lowCut;
  float wet = 0.0f, lfoPhase = 0.0f;
  bool cleared = false;
};

} // namespace br
