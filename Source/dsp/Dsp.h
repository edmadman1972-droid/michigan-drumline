// Michigan Drumline - HBCU drumline Rack Extension
// Small, allocation-free DSP building blocks (safe for the Rack Extension realtime thread).
#pragma once

#include <cmath>
#include <cstdint>

namespace br {

constexpr float kPi = 3.14159265358979323846f;
constexpr float kTwoPi = 2.0f * kPi;

inline float clampf(float x, float lo, float hi) { return x < lo ? lo : (x > hi ? hi : x); }
// Snap tiny values to zero. Decaying filters and envelopes otherwise end up in
// "denormal" floats, which make the CPU 4-5x slower on some machines.
inline float flushDenormal(float x) { return (x > -1e-15f && x < 1e-15f) ? 0.0f : x; }

inline float dbToGain(float db) { return std::pow(10.0f, db / 20.0f); }

// Fast sin(2*pi*p) for p in [0,1). Max error ~0.001 - plenty for drum partials, ~5x cheaper.
inline float fastSin2Pi(float p) {
  float x = p - 0.5f;                         // [-0.5, 0.5)
  float y = 8.0f * x - 16.0f * x * std::fabs(x);
  y = 0.225f * (y * std::fabs(y) - y) + y;
  return -y;
}

// xorshift32 - fast, deterministic, no allocation.
struct Rng {
  uint32_t s = 0x9E3779B9u;
  void seed(uint32_t v) { s = v ? v : 0x9E3779B9u; }
  uint32_t next() {
    s ^= s << 13; s ^= s >> 17; s ^= s << 5;
    return s;
  }
  float uni() { return (next() >> 8) * (1.0f / 16777216.0f); }   // [0,1)
  float bi() { return uni() * 2.0f - 1.0f; }                     // [-1,1)
  int range(int n) { return n <= 1 ? 0 : int(next() % uint32_t(n)); }
};

// Topology-preserving state variable filter (Zavalishin).
struct Svf {
  float g = 0, k = 1, a1 = 0, a2 = 0, a3 = 0;
  float ic1 = 0, ic2 = 0;
  float lp = 0, bp = 0, hp = 0;
  void set(float freq, float q, float sr) {
    freq = clampf(freq, 10.0f, sr * 0.45f);
    g = std::tan(kPi * freq / sr);
    k = 1.0f / (q < 0.05f ? 0.05f : q);
    a1 = 1.0f / (1.0f + g * (g + k));
    a2 = g * a1;
    a3 = g * a2;
  }
  void reset() { ic1 = ic2 = 0; }
  void process(float v0) {
    float v3 = v0 - ic2;
    float v1 = a1 * ic1 + a2 * v3;
    float v2 = ic2 + a2 * ic1 + a3 * v3;
    ic1 = flushDenormal(2.0f * v1 - ic1);
    ic2 = flushDenormal(2.0f * v2 - ic2);
    lp = v2; bp = v1; hp = v0 - k * v1 - v2;
  }
};

struct OnePole {
  float a = 0, z = 0;
  void setLowpass(float freq, float sr) { a = std::exp(-kTwoPi * clampf(freq, 1.0f, sr * 0.49f) / sr); }
  float lp(float x) { z = flushDenormal(x + a * (z - x)); return z; }
  float hp(float x) { return x - lp(x); }
  void reset() { z = 0; }
};

// Exponential decay envelope: value multiplies by `mul` each sample.
struct Decay {
  float v = 0, mul = 0;
  void trigger(float level, float seconds, float sr) {
    v = level;
    mul = std::exp(-6.9077553f / (clampf(seconds, 0.001f, 60.0f) * sr)); // -60 dB over `seconds`
  }
  float tick() { float o = v; v = v < 1e-12f ? 0.0f : v * mul; return o; }
};

} // namespace br
