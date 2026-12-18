// Michigan Drumline - HBCU drumline Rack Extension
// Synthesized marching percussion voices: pitched basses, high-tension snare,
// quint tenors (4 drums + 2 spocks) and crash cymbals.
//
// Every hit gets slight random variation in pitch, decay and level, so repeated
// notes never sound like the same sample twice ("round robin" without samples).
#pragma once

#include "Dsp.h"

namespace br {

enum Inst : int {
  kBass1 = 0, kBass2, kBass3, kBass4, kBass5,   // lowest -> highest
  kSnare, kSnareRim, kSnareClick, kSnareBuzz,
  kTenor1, kTenor2, kTenor3, kTenor4,           // highest drum -> lowest drum
  kSpock1, kSpock2,                             // shot drums (spocks)
  kCrash, kCrashChoke, kCymTap,
  kNumInst
};

enum Section : int { kSecBass = 0, kSecSnare, kSecTenor, kSecCymbal, kNumSections };

inline Section sectionOf(int inst) {
  if (inst <= kBass5) return kSecBass;
  if (inst <= kSnareBuzz) return kSecSnare;
  if (inst <= kSpock2) return kSecTenor;
  return kSecCymbal;
}

// MIDI key map (C1 = 36). Note 41 plays all five basses together (unison hit).
constexpr int kNoteBassUnison = 41;
constexpr int kNoteFill = 60;          // C3 triggers a fill, same as the panel button
constexpr int kNoteCadence = 61;       // hold C#3 to play the groove (cadence)

inline int instForNote(int note) {
  switch (note) {
    case 36: return kBass1; case 37: return kBass2; case 38: return kBass3;
    case 39: return kBass4; case 40: return kBass5;
    case 42: return kSnare; case 43: return kSnareRim; case 44: return kSnareBuzz;
    case 45: return kSnareClick;
    case 47: return kTenor1; case 48: return kTenor2; case 49: return kTenor3;
    case 50: return kTenor4; case 51: return kSpock1; case 52: return kSpock2;
    case 53: return kCrash; case 54: return kCrashChoke; case 55: return kCymTap;
    default: return -1;
  }
}

// The key each sound is played from (inverse of instForNote).
inline int noteForInst(int inst) {
  static const int notes[kNumInst] = {36, 37, 38, 39, 40, 42, 43, 45, 44, 47, 48, 49, 50, 51, 52, 53, 54, 55};
  return (inst >= 0 && inst < kNumInst) ? notes[inst] : -1;
}

// Stereo placement of each sound (a marching block, as heard from the stands).
inline float panOf(int inst) {
  static const float pans[kNumInst] = {
    -0.55f, -0.28f, 0.0f, 0.28f, 0.55f,          // basses
    0.0f, 0.0f, 0.05f, 0.0f,                     // snares
    0.18f, 0.06f, -0.06f, -0.18f, 0.3f, -0.3f,   // tenors + spocks
    -0.45f, 0.45f, 0.45f,                        // cymbals
  };
  return (inst >= 0 && inst < kNumInst) ? pans[inst] : 0.0f;
}

// Shared voice settings, set from panel parameters.
struct VoiceGlobals {
  float sr = 44100.0f;
  float tuneRatio = 1.0f;     // global tuning (semitones -> ratio)
  float tension = 0.75f;      // 0 = loose/fat, 1 = very tight and cracky (HBCU default is high)
  float humanize = 0.5f;      // amount of per-hit variation
};

// A user sample (dragged onto a sound's drop zone). The engine never owns the audio:
// it pulls frames on demand through `read`, so nothing is allocated on the audio thread.
// In Reason, `read` wraps JBox_GetSampleData; in tests it reads from memory.
struct SampleSlot {
  bool loaded = false;
  int channels = 1;
  double sampleRate = 44100.0;
  int64_t frames = 0;
  // Copies frames [start, end) as interleaved floats (channels per frame) into out.
  void (*read)(void* ctx, int slot, int64_t start, int64_t end, float* out) = nullptr;
  void* ctx = nullptr;
  int slotIndex = 0;
};

struct Voice {
  static constexpr int kMaxStep = 8;                      // max playback speed vs. engine rate
  static constexpr int kBufFrames = 64 * kMaxStep + 4;

  bool active = false;
  int inst = -1;
  int delay = 0;              // samples to wait before sounding (section players' spread)
  int age = 0;                // samples since trigger
  float gainL = 0, gainR = 0;

  // Up to 8 tonal partials (sines for drums, squares for cymbals).
  static constexpr int kMaxPart = 8;
  int nPart = 0;
  bool squarePartials = false;
  float phase[kMaxPart] = {0};
  float inc[kMaxPart] = {0};
  float pAmp[kMaxPart] = {0};
  Decay pEnv[kMaxPart];

  // Pitch drop at the attack (membrane tension spike).
  float pitchEnv = 0, pitchEnvMul = 0;

  // Noise layer (snare wires, cymbal wash, mallet felt). Two-stage: a fast burst plus a
  // quieter, longer sizzle tail - real snare wires keep buzzing after the drum tone dies.
  Decay nEnv; Svf nFilt; int nMode = 0; float nAmp = 0;
  Decay nTail; float nTailAmp = 0; OnePole nTailLp;
  OnePole nLp; bool useNLp = false;   // optional top roll-off on the noise burst
  // Attack click layer (stick/mallet impact).
  Decay cEnv; Svf cFilt; float cAmp = 0;
  Svf metalHp; bool useMetalHp = false;

  // Held press-roll (buzz) state.
  bool held = false; int buzzTimer = 0; float buzzVel = 0;

  // Release / damping (choke, voice steal).
  bool releasing = false; float rel = 1.0f, relMul = 1.0f;

  float drive = 0.0f;         // soft saturation for basses
  Rng rng;

  // Sample playback (used when the sound has a user sample and "Sample" is on).
  const SampleSlot* smp = nullptr;
  double sPos = 0.0, sStep = 1.0;
  int64_t bufStart = 0; int bufCount = 0;
  float sbuf[kBufFrames * 2];
  float sGain = 0.0f;
  OnePole sTone;              // velocity-controlled brightness for samples
  Decay sDamp; bool sDamped = false;   // optional extra damping of a recording

  // Pull the frames the next `n` output samples will need (call before rendering them).
  void prefetch(int n) {
    if (!smp) return;
    bufStart = int64_t(sPos);
    int64_t need = int64_t(std::ceil(n * sStep)) + 2;
    if (need > kBufFrames) need = kBufFrames;
    int64_t end = bufStart + need;
    if (end > smp->frames) end = smp->frames;
    bufCount = int(end - bufStart);
    if (bufCount <= 0) { bufCount = 0; return; }
    if (smp->channels >= 2) {
      smp->read(smp->ctx, smp->slotIndex, bufStart, end, sbuf);
    } else {
      // Mono: read into the upper half, then spread to L/R pairs.
      float* tmp = sbuf + kBufFrames;
      smp->read(smp->ctx, smp->slotIndex, bufStart, end, tmp);
      for (int i = 0; i < bufCount; ++i) { sbuf[2 * i] = tmp[i]; sbuf[2 * i + 1] = tmp[i]; }
    }
  }

  // ratio: extra pitch change (factory recordings are retuned to each drum).
  // natural: the recording already has the right tone for this strength (factory strength
  // layers), so only a light tone change is applied.
  void startSample(const SampleSlot& slot, int instrument, float velocity, const VoiceGlobals& g,
                   uint32_t seed, float pan, float ratio = 1.0f, bool natural = false, float gain = 1.0f,
                   float damp = 0.0f) {
    active = true; inst = instrument; age = 0; delay = 0;
    held = false; releasing = false; rel = 1.0f; relMul = 1.0f;
    nPart = 0; nAmp = cAmp = 0; drive = 0; useMetalHp = false;
    nEnv.v = cEnv.v = 0;
    rng.seed(seed);
    smp = &slot;
    const float h = g.humanize;
    const float pVar = 1.0f + 0.010f * h * rng.bi();
    const float vel = clampf(velocity * (1.0f + 0.10f * h * rng.bi()), 0.0f, 1.0f);
    sStep = clampf(float(slot.sampleRate / g.sr) * g.tuneRatio * pVar * ratio, 0.05f, float(kMaxStep) - 0.01f);
    sDamped = damp > 0.0f;
    if (sDamped) sDamp.trigger(1.0f, damp, g.sr);
    sPos = 0.0;
    if (natural) {
      sGain = gain;                                   // loudness and tone come from the recording
      sTone.reset();
      sTone.setLowpass(20000.0f, g.sr);
    } else {
      // Soft hits: quieter AND darker. Hard hits: full level and full brightness.
      sGain = (vel * vel * 0.6f + vel * 0.4f) * gain;
      sTone.reset();
      sTone.setLowpass(900.0f + 19000.0f * vel * vel, g.sr);
    }
    setPan(pan);
    prefetch(64);
  }

  inline float renderSample(float& outL, float& outR) {
    double idx = sPos - double(bufStart);
    int i0 = int(idx);
    if (i0 + 1 >= bufCount) {
      if (bufStart + i0 + 1 >= smp->frames) { active = false; return 0.0f; }
      prefetch(64); idx = sPos - double(bufStart); i0 = int(idx);
      if (i0 + 1 >= bufCount) { active = false; return 0.0f; }
    }
    float fr = float(idx - i0);
    float l = sbuf[2 * i0] + (sbuf[2 * i0 + 2] - sbuf[2 * i0]) * fr;
    float r = sbuf[2 * i0 + 1] + (sbuf[2 * i0 + 3] - sbuf[2 * i0 + 1]) * fr;
    sPos += sStep;
    // Velocity tone: blend toward the filtered signal for soft hits.
    float mono = 0.5f * (l + r);
    float dark = sTone.a > 0.05f ? sTone.lp(mono) - mono : 0.0f;   // what the lowpass removes (negated)
    l += dark; r += dark;
    float g = sGain;
    if (sDamped) { g *= sDamp.tick(); if (sDamp.v < 1e-5f) { active = false; return 0.0f; } }
    if (releasing) { rel *= relMul; g *= rel; if (rel < 1e-4f) active = false; }
    outL += l * g * gainL * 1.41f;
    outR += r * g * gainR * 1.41f;
    ++age;
    return 0.0f;
  }

  void release(float seconds, float sr) {
    releasing = true;
    relMul = std::exp(-6.9f / (clampf(seconds, 0.001f, 5.0f) * sr));
  }

  void setPan(float pan) {        // -1..1, constant power
    float a = (clampf(pan, -1.0f, 1.0f) + 1.0f) * 0.25f * kPi;
    gainL = std::cos(a); gainR = std::sin(a);
  }

  void start(int instrument, float velocity /*0..1*/, const VoiceGlobals& g, uint32_t seed) {
    active = true; inst = instrument; age = 0; smp = nullptr; delay = 0;
    held = false; releasing = false; rel = 1.0f; relMul = 1.0f;
    nPart = 0; squarePartials = false; useMetalHp = false; drive = 0;
    nAmp = cAmp = 0; pitchEnv = 0; pitchEnvMul = 0;
    rng.seed(seed);
    nFilt.reset(); cFilt.reset(); metalHp.reset();
    nTail.v = 0; nTailAmp = 0; nTailLp.reset(); nLp.reset(); useNLp = false;

    const float sr = g.sr;
    const float h = g.humanize;
    // Per-hit variation (the "round robin").
    const float pVar = 1.0f + 0.012f * h * rng.bi();
    const float dVar = 1.0f + 0.10f * h * rng.bi();
    const float vVar = 1.0f + 0.12f * h * rng.bi();
    const float vel = clampf(velocity * vVar, 0.0f, 1.2f);
    const float velCurve = vel * vel * 0.6f + vel * 0.4f;   // soft hits are softer
    const float T = g.tension;
    const float tune = g.tuneRatio * pVar;

    float lastPhase = 0.0f;
    auto partial = [&](float freq, float amp, float decay, bool samePhaseAsPrevious = false) {
      if (nPart >= kMaxPart) return;
      int i = nPart++;
      phase[i] = samePhaseAsPrevious ? lastPhase : rng.uni();   // same phase = one mode with a 2-stage decay
      lastPhase = phase[i];
      inc[i] = freq / sr;
      pAmp[i] = amp;
      pEnv[i].trigger(1.0f, decay * dVar, sr);
    };

    switch (instrument) {
      // ---------------- Bass drums: big, deep, pitched -----------------
      case kBass1: case kBass2: case kBass3: case kBass4: case kBass5: {
        // Modelled on a measured bass drum: three strong tones (1, 1.5, 2.06 x), only a
        // slight pitch bend, a quick drop followed by a ring, and an audible beater click
        // about 19 dB under the boom. Marching basses ring longer than a kit kick.
        static const float f0s[5] = {62.0f, 76.0f, 92.0f, 112.0f, 136.0f};
        static const float pans[5] = {-0.55f, -0.28f, 0.0f, 0.28f, 0.55f};
        int b = instrument - kBass1;
        float f = f0s[b] * tune;
        float tight = (1.15f - 0.35f * T) * (1.0f - 0.06f * b);
        float fast = 0.55f * tight, ring = 1.35f * tight;
        partial(f, 0.75f, fast);
        partial(f, 0.25f, ring, true);
        partial(f * 1.5f, 0.85f, fast * 0.9f);
        partial(f * 1.5f, 0.15f, ring * 0.6f, true);
        partial(f * 2.06f, 0.8f, fast * 0.75f);
        pitchEnv = 0.08f + 0.08f * vel; pitchEnvMul = std::exp(-1.0f / (0.012f * sr));
        nMode = 0; nFilt.set(1100.0f + 900.0f * vel, 0.7f, sr);
        nEnv.trigger(1.0f, 0.03f, sr); nAmp = 0.3f;
        cFilt.set(2600.0f, 0.7f, sr); cEnv.trigger(1.0f, 0.007f, sr); cAmp = 2.6f;
        drive = 0.4f + 0.5f * vel;
        setPan(pans[b]);
        break;
      }
      // ---------------- Snare: high-tension Kevlar crack ---------------
      case kSnare: case kSnareRim: case kSnareBuzz: {
        // Modelled on measurements of a real snare: six drum-head modes (ratios 1, 1.66,
        // 2.06, 3.04, 3.87, 4.73), the tone fading in two stages (fast drop, quiet ring),
        // and the wires buzzing well after the tone. Tension 0 sits near a kit snare
        // (~200 Hz); high tension is the tight, high marching sound.
        bool rim = instrument == kSnareRim;
        bool buzz = instrument == kSnareBuzz;
        float f = (200.0f + 220.0f * T) * tune;
        float tight = 1.0f - 0.45f * T;                       // tighter heads ring shorter
        float fast = 0.113f * tight * (buzz ? 0.5f : 1.0f);   // 12 dB in ~33 ms at T=0
        float ring = 0.69f * tight * (buzz ? 0.3f : 1.0f);    // the quiet ring underneath
        static const float ratio[6] = {1.0f, 1.66f, 2.06f, 3.04f, 3.87f, 4.73f};
        static const float lvl[6]   = {1.0f, 0.40f, 0.25f, 0.40f, 0.32f, 0.28f};   // 0,-8,-12,-8,-10,-11 dB
        const float body = rim ? 0.9f : 0.55f;
        partial(f, body * 0.8f, fast);
        partial(f, body * 0.2f, ring, true);
        partial(f * ratio[1], body * lvl[1] * 0.8f, fast * 0.8f);
        partial(f * ratio[1], body * lvl[1] * 0.2f, ring * 0.7f, true);
        for (int k = 2; k < 6; ++k) partial(f * ratio[k], body * lvl[k] * (rim ? 1.4f : 1.0f), fast * (1.9f - 0.15f * k));
        // Wires: fast burst + long sizzle (12 dB in ~78 ms, 24 dB in ~185 ms at T=0).
        // Wires: wide band reaching down into the crack range, rolled off on top. Brightness
        // follows tension: a kit-like snare is mostly body, a marching snare is crisper.
        nMode = 1; nFilt.set((rim ? 3400.0f : 2600.0f) * (0.8f + 0.5f * T), 0.4f, sr);
        nEnv.trigger(1.0f, 0.36f * tight * (buzz ? 0.35f : 1.0f), sr);
        nAmp = (rim ? 0.55f : 0.42f) * (0.7f + 0.5f * T);
        nLp.setLowpass(4500.0f + 5000.0f * T, sr); useNLp = true;
        nTail.trigger(1.0f, 1.2f * tight * (buzz ? 0.3f : 1.0f), sr);
        nTailAmp = nAmp * 0.22f;
        nTailLp.setLowpass(3500.0f + 4000.0f * T, sr);
        cFilt.set(1800.0f + 1200.0f * T, 0.8f, sr); cEnv.trigger(1.0f, 0.004f, sr); cAmp = (rim ? 0.9f : 0.5f) * (0.7f + 0.6f * T);
        if (buzz) { held = true; buzzTimer = int(0.03f * sr); buzzVel = velCurve; }
        setPan(0.0f);
        break;
      }
      case kSnareClick: {      // stick on rim / stick click
        partial(1850.0f * tune, 0.6f, 0.025f);
        partial(3150.0f * tune, 0.3f, 0.015f);
        cFilt.set(2600.0f, 2.0f, sr); cEnv.trigger(1.0f, 0.012f, sr); cAmp = 1.2f;
        setPan(0.05f);
        break;
      }
      // ---------------- Tenors (quints): bright, singing ----------------
      case kTenor1: case kTenor2: case kTenor3: case kTenor4:
      case kSpock1: case kSpock2: {
        // Modelled on a measured marching tenor set: drums a whole step apart (~262, 233,
        // 208, 185 Hz at default tension), strong upper tones at ~2.3, 2.6, 2.95, 3.4 and
        // 3.8x, a very short, dry ring (12 dB in ~30 ms, 24 dB in ~80 ms) and a clean,
        // tone-led stick attack with little noise. Harder hits bring out the upper tones
        // (like playing nearer the edge).
        static const float f0s[6] = {262.0f, 233.0f, 208.0f, 185.0f, 380.0f, 452.0f};
        static const float pans[6] = {0.18f, 0.06f, -0.06f, -0.18f, 0.3f, -0.3f};
        int t = instrument - kTenor1;
        float f = f0s[t] * (0.85f + 0.2f * T) * tune;
        float tight = (1.3f - 0.4f * T) * (t >= 4 ? 0.8f : 1.0f);
        float fast = 0.15f * tight, ring = 0.6f * tight;
        partial(f, 0.9f, fast);
        partial(f, 0.1f, ring, true);
        partial(f * 2.30f, 1.10f, fast * 0.9f);
        partial(f * 2.60f, 1.20f, fast * 0.85f);
        partial(f * 2.95f, 1.30f, fast * 0.95f);
        partial(f * 3.40f, 1.40f, fast * 0.8f);
        partial(f * 3.80f, 0.90f, fast * 0.75f);
        pitchEnv = 0.03f + 0.04f * vel; pitchEnvMul = std::exp(-1.0f / (0.008f * sr));
        nMode = 2; nFilt.set(2500.0f, 0.7f, sr); nEnv.trigger(1.0f, 0.015f, sr); nAmp = 0.06f;
        cFilt.set(1600.0f, 0.9f, sr); cEnv.trigger(1.0f, 0.004f, sr); cAmp = 0.18f;
        setPan(pans[t]);
        break;
      }
      // ---------------- Cymbals ----------------------------------------
      case kCrash: case kCrashChoke: case kCymTap: {
        // Modelled on measured cymbals: a clangy body in the 300 Hz-2 kHz range (not just
        // hiss), brightness around 5-6 kHz, and a long wash that darkens as it fades
        // (12 dB in ~0.5 s, 24 dB in ~1.6 s for a crash).
        static const float metal[6] = {205.3f, 304.4f, 369.6f, 522.7f, 540.0f, 800.0f};
        float scale = 1.9f * pVar;
        squarePartials = true;
        float dec = instrument == kCrash ? 3.2f : (instrument == kCymTap ? 0.45f : 0.12f);
        for (int i = 0; i < 6; ++i) partial(metal[i] * scale, 0.07f, dec * (1.0f - 0.07f * i));
        useMetalHp = true; metalHp.set(650.0f, 0.6f, sr);
        nMode = 1; nFilt.set(6500.0f, 0.3f, sr);
        nEnv.trigger(1.0f, dec * 0.6f, sr); nAmp = 0.5f;
        nLp.setLowpass(14000.0f, sr); useNLp = true;
        nTail.trigger(1.0f, dec * 2.7f, sr); nTailAmp = 0.3f;     // the long, darker wash
        nTailLp.setLowpass(5500.0f, sr);
        cFilt.set(4000.0f, 0.7f, sr); cEnv.trigger(1.0f, 0.006f, sr); cAmp = 0.6f;
        setPan((seed & 1) ? 0.45f : -0.45f);
        break;
      }
      default: active = false; return;
    }

    // Apply velocity to every layer. Harder hits are not just louder: they are brighter
    // (more upper partials and higher snare-wire noise), have more stick attack and a
    // bigger pitch spike. Soft hits are darker and rounder, like a real drum.
    const float bright = 0.35f + 0.65f * clampf(vel, 0.0f, 1.0f);
    for (int i = 0; i < nPart; ++i) pAmp[i] *= velCurve * (i == 0 || squarePartials ? 1.0f : bright);
    if (nMode != 0) nFilt.set(clampf((0.7f + 0.45f * vel) * (nMode == 1 ? 4200.0f : 4500.0f), 800.0f, sr * 0.45f), 0.6f, sr);
    pitchEnv *= 0.6f + 0.5f * vel;
    nAmp *= velCurve;
    nTailAmp *= velCurve;
    cAmp *= velCurve * (0.5f + 0.5f * vel);   // harder hits have more attack
  }

  inline void render(float& outL, float& outR, float sr) {
    if (delay > 0) { --delay; return; }
    if (smp) { renderSample(outL, outR); return; }
    float s = 0.0f;
    const float pm = 1.0f + pitchEnv;
    pitchEnv = flushDenormal(pitchEnv * pitchEnvMul);

    for (int i = 0; i < nPart; ++i) {
      float e = pEnv[i].tick();
      float osc;
      if (squarePartials) {
        osc = phase[i] < 0.5f ? 1.0f : -1.0f;
      } else {
        osc = fastSin2Pi(phase[i]);
      }
      s += osc * pAmp[i] * e;
      phase[i] += inc[i] * pm;
      if (phase[i] >= 1.0f) phase[i] -= 1.0f;
    }
    if (useMetalHp) { metalHp.process(s); s = metalHp.hp; }

    // Held press roll: keep re-striking the snare wires while the key is down.
    if (held) {
      if (--buzzTimer <= 0) {
        buzzTimer = int((0.022f + 0.016f * rng.uni()) * sr);
        float level = buzzVel * (0.55f + 0.3f * rng.uni());
        nEnv.trigger(level / (nAmp > 0 ? nAmp : 1.0f) * 1.0f, 0.05f, sr);
        for (int i = 0; i < nPart; ++i) pEnv[i].trigger(0.5f, 0.03f, sr);
      }
    }

    // Noise: filtered once, shared by the burst and the sizzle tail.
    float ne = nEnv.tick();
    float te = nTailAmp > 0.0f ? nTail.tick() : 0.0f;
    if (ne > 1e-6f || te > 1e-6f) {
      nFilt.process(rng.bi());
      float fn = nMode == 0 ? nFilt.lp : (nMode == 1 ? nFilt.bp + 0.4f * nFilt.hp : nFilt.hp);
      if (useNLp) fn = nLp.lp(fn);
      s += fn * nAmp * ne;
      if (te > 1e-6f) s += nTailLp.lp(fn) * nTailAmp * te;
    }
    ne += te * 0.2f;                                          // keep the voice alive while it sizzles
    float ce = cEnv.tick();
    if (ce > 1e-6f) {
      cFilt.process(rng.bi());
      s += cFilt.bp * cAmp * ce * 2.0f;
    }

    if (drive > 0.0f) {   // soft saturation (fast tanh)
      float x = clampf(s * (1.0f + drive), -3.0f, 3.0f);
      s = x * (27.0f + x * x) / (27.0f + 9.0f * x * x) / (1.0f + 0.3f * drive);
    }

    if (releasing) { rel = flushDenormal(rel * relMul); s *= rel; }

    outL += s * gainL;
    outR += s * gainR;

    ++age;
    if ((age & 63) == 0) {
      // Retire the voice once everything has decayed.
      float level = ne + ce;
      for (int i = 0; i < nPart; ++i) level += pEnv[i].v * pAmp[i];
      if (releasing && rel < 1e-4f) active = false;
      else if (!held && age > int(0.01f * sr) && level < 2e-5f) active = false;
    }
  }
};

} // namespace br
