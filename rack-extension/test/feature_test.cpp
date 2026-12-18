// Checks: velocity changes level and tone, sounds can be switched off,
// user samples replace the built-in sound (mono + stereo, any sample rate).
#include <initializer_list>
#include "Engine.h"
#include "FactoryLoader.h"
#include <cstdio>
#include <cmath>
#include <vector>
using namespace br;

static std::vector<float> gMono, gStereo;
static void readMem(void* ctx, int, int64_t start, int64_t end, float* out) {
  auto* v = static_cast<std::vector<float>*>(ctx);
  int ch = (v == &gStereo) ? 2 : 1;
  for (int64_t i = start * ch; i < end * ch; ++i) *out++ = (*v)[i];
}

struct Stats { double rms, bright; };
static Stats hit1(Engine& e, int note, int vel, int n);
// Average of several hits (section players vary randomly from hit to hit, by design).
static Stats hit(Engine& e, int note, int vel, int n = 9600) {
  Stats a{0, 0};
  for (int r = 0; r < 6; ++r) { Stats s = hit1(e, note, vel, n); a.rms += s.rms / 6; a.bright += s.bright / 6; }
  return a;
}
static Stats hit1(Engine& e, int note, int vel, int n) {
  std::vector<float> L(n), R(n);
  for (int k = 0; k < 4; ++k) e.render(L.data(), R.data(), n);   // let earlier hits die away
  e.noteOn(note, vel); e.render(L.data(), R.data(), n);
  double en = 0, d = 0; float prev = 0;
  for (int i = 0; i < n; ++i) { en += L[i] * L[i] + R[i] * R[i]; d += (L[i] - prev) * (L[i] - prev); prev = L[i]; }
  return {std::sqrt(en / n), en > 0 ? std::sqrt(d / en) : 0};
}

int main() {
  static Engine e; e.init(48000);
  EngineParams p; p.reverb.enabled = false; p.humanize = 0; p.master = 0.3f; e.setParams(p);   // low master: keep the bus limiter out of the measurements
  int fails = 0;
  auto check = [&](bool ok, const char* what) { std::printf("[%s] %s\n", ok ? "ok" : "FAIL", what); if (!ok) ++fails; };

  // Velocity -> louder and brighter (synth snare).
  Stats s30 = hit(e, 42, 30), s127 = hit(e, 42, 127);
  check(s127.rms > s30.rms * 3, "snare: hard hit much louder than soft hit");
  check(s127.bright > s30.bright, "snare: hard hit brighter than soft hit");

  // Sound switched off -> silent; others still play.
  p.soundOn[kSnare] = false; e.setParams(p);
  check(hit(e, 42, 127).rms < 1e-6, "snare switched off is silent");
  check(hit(e, 48, 127).rms > 1e-3, "tenor still plays while snare is off");
  p.soundOn[kSnare] = true; e.setParams(p);

  // Per-sound level.
  p.soundLevel[kTenor1] = 0.2f; e.setParams(p);
  double quiet = hit(e, 47, 127).rms;
  p.soundLevel[kTenor1] = 0.8f; e.setParams(p);
  double normal = hit(e, 47, 127).rms;
  std::printf("     (level 0.2 rms %.4f, level 0.8 rms %.4f)\n", quiet, normal);
  check(normal > quiet * 3, "per-sound level works");

  // Mono 44.1k user sample on the snare (a bright noise burst with a tone).
  Rng r; gMono.resize(44100 / 4);
  for (size_t i = 0; i < gMono.size(); ++i) { float t = i / 44100.f; gMono[i] = (0.6f * r.bi() + 0.4f * std::sin(6.283f * 400 * t)) * std::exp(-t * 25); }
  SampleSlot sm; sm.loaded = true; sm.channels = 1; sm.sampleRate = 44100; sm.frames = gMono.size();
  sm.read = readMem; sm.ctx = &gMono;
  e.setSample(kSnare, sm);
  Stats u30 = hit(e, 42, 30), u127 = hit(e, 42, 127);
  check(u127.rms > 1e-3, "user sample plays");
  check(u127.rms > u30.rms * 3, "user sample: velocity changes level");
  check(u127.bright > u30.bright * 1.2, "user sample: velocity changes brightness");
  p.useSample[kSnare] = false; e.setParams(p);
  Stats back = hit(e, 42, 127);
  check(std::fabs(back.bright - s127.bright) < 0.05, "Sample switch off -> built-in snare again");
  p.useSample[kSnare] = true; e.setParams(p);

  // Stereo 96k sample on a bass drum, longer than one render block chain.
  gStereo.resize(96000 * 2);
  for (int i = 0; i < 96000; ++i) { float t = i / 96000.f; float v = std::sin(6.283f * 60 * t) * std::exp(-t * 4); gStereo[2*i] = v; gStereo[2*i+1] = 0.5f * v; }
  SampleSlot st; st.loaded = true; st.channels = 2; st.sampleRate = 96000; st.frames = 96000;
  st.read = readMem; st.ctx = &gStereo;
  e.setSample(kBass1, st);
  check(hit(e, 36, 120, 48000).rms > 1e-2, "stereo 96 kHz sample plays at 48 kHz");

  // Removing a sample while it plays must not crash.
  e.noteOn(36, 120); float L[64], R[64]; e.render(L, R, 64);
  SampleSlot none; e.setSample(kBass1, none); e.render(L, R, 64);
  check(hit(e, 36, 120).rms > 1e-3, "after removing sample, built-in bass plays");

  // Section size: more players = bigger (but not n times louder), and spread in time.
  { SampleSlot none; e.setSample(kSnare, none); }
  {
    EngineParams q; q.reverb.enabled = false; q.humanize = 0; q.master = 0.3f;
    q.players[kSecSnare] = 1; e.setParams(q);
    Stats one = hit(e, 42, 110);
    q.players[kSecSnare] = 10; e.setParams(q);
    Stats ten = hit(e, 42, 110);
    std::printf("     (1 player rms %.4f, 10 players rms %.4f)\n", one.rms, ten.rms);
    check(ten.rms > one.rms * 1.05 && ten.rms < one.rms * 3.0, "10 snare players: bigger, not 10x louder");
    // Loose timing smears the attack: the first 2 ms hold less of the energy.
    q.tightness = 0.0f; e.setParams(q);
    std::vector<float> L(4800), R(4800);
    for (int k = 0; k < 4; ++k) e.render(L.data(), R.data(), 4800);
    e.noteOn(42, 110); e.render(L.data(), R.data(), 4800);
    double early = 0, all = 0; for (int i = 0; i < 4800; ++i) { all += L[i]*L[i]; if (i < 96) early += L[i]*L[i]; }
    check(early / all < 0.5, "loose section spreads the hits out in time");
  }

  // Groove: hold C#3 with the transport running -> steady pattern; fill lands and the groove resumes.
  {
    EngineParams q; q.reverb.enabled = false; e.setParams(q);
    const double bpm = 116; const float sr = 48000; const int B = 64;
    double ppq = 0; float L[64], R[64];
    e.noteOn(61, 100);
    std::vector<double> barEnergy(8, 0.0);
    bool pressed = false;
    while (ppq < 32.0) {
      e.setTransport(true, ppq, bpm, 4);
      if (!pressed && ppq >= 9.0) { e.triggerFill(); pressed = true; }   // fill lands on bar 4 (beat 12)
      e.render(L, R, B);
      for (int i = 0; i < B; ++i) barEnergy[int(ppq / 4)] += L[i] * L[i] + R[i] * R[i];
      ppq += B * bpm / 60.0 / sr;
    }
    e.noteOff(61);
    bool allBars = true; for (int b = 0; b < 8; ++b) if (barEnergy[b] < 1.0) allBars = false;
    check(allBars, "groove plays in every bar (with a fill in bar 3)");
    check(!e.fillActive(), "fill finished");
  }

  // ---- Recorded kit (factory recordings, CC0) ----
  {
    static Engine r; r.init(48000);
    const int n = factory_test::connect(r, MD_DIR "/Private/Samples");
    check(n == kNumFactorySlots, "all factory recordings load");
    EngineParams q; q.reverb.enabled = false; q.humanize = 0; q.master = 0.3f;
    for (int k = 0; k < kNumSections; ++k) q.players[k] = 1;
    r.setParams(q);
    Stats soft = hit(r, 42, 25), hard = hit(r, 42, 127);
    check(hard.rms > soft.rms * 3, "recorded snare: hard hit much louder (different recording)");
    check(std::fabs(hard.bright - soft.bright) > 0.01, "recorded snare: soft and hard hits are different recordings (different tone)");
    // Round robin: two identical hits use different takes.
    auto capture = [&](int note, int vel) {
      std::vector<float> L(4800), R(4800);
      for (int k = 0; k < 4; ++k) r.render(L.data(), R.data(), 4800);
      r.noteOn(note, vel); r.render(L.data(), R.data(), 4800); return L;
    };
    auto a = capture(47, 100), b = capture(47, 100);
    double diff = 0, en = 0; for (size_t i = 0; i < a.size(); ++i) { diff += (a[i] - b[i]) * (a[i] - b[i]); en += a[i] * a[i]; }
    check(diff > en * 0.05, "recorded tenor: repeated hits use different takes");
    // Synth switch
    EngineParams qs = q; qs.recorded = false; r.setParams(qs);
    Stats synth = hit(r, 42, 127);
    r.setParams(q);
    check(std::fabs(synth.bright - hard.bright) > 0.02, "DRUM SOUNDS = SYNTH switches to the synthesized kit");
    // Recorded buzz roll: strokes keep coming while held, stop after release.
    {
      std::vector<float> L(9600), R(9600);
      for (int k = 0; k < 4; ++k) r.render(L.data(), R.data(), 9600);
      r.noteOn(44, 90); r.render(L.data(), R.data(), 9600);
      double held = 0; for (int i = 4800; i < 9600; ++i) held += L[i] * L[i];
      r.noteOff(44); r.render(L.data(), R.data(), 9600); r.render(L.data(), R.data(), 9600);
      double after = 0; for (float v : L) after += v * v;
      std::printf("     (buzz energy held %.5f, after release %.6f)\n", held, after);
      check(held > 1e-4 && after < held * 0.05, "recorded buzz roll plays while held and stops on release");
    }
    // Your own sample still wins over the factory recording.
    { SampleSlot sm; sm.loaded = true; sm.channels = 1; sm.sampleRate = 44100; sm.frames = gMono.size(); sm.read = readMem; sm.ctx = &gMono;
      r.setSample(kSnare, sm);
      Stats own = hit(r, 42, 127);
      check(std::fabs(own.bright - hard.bright) > 0.02, "a dropped-in sample replaces the factory snare");
      SampleSlot none; r.setSample(kSnare, none); }
  }

  std::printf("%s\n", fails ? "SOME CHECKS FAILED" : "all checks passed");
  return fails;
}
