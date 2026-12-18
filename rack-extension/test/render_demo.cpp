// Demo renderer: section size, all six cadences (with a fill in each), velocity, reverb.
//   g++ -O2 -std=c++17 -I../src/dsp render_demo.cpp -o render_demo && ./render_demo demo.wav
#include "Engine.h"
#include "FactoryLoader.h"
#include <cstdio>
#include <cmath>
#include <vector>

using namespace br;

static const float kSr = 48000.0f;
static Engine eng;
static std::vector<float> out;

static void run(double seconds, bool playing, double& ppq, double bpm) {
  float L[64], R[64];
  for (int n = 0; n < int(seconds * kSr); n += 64) {
    eng.setTransport(playing, ppq, bpm, 4);
    eng.render(L, R, 64);
    for (int i = 0; i < 64; ++i) { out.push_back(L[i]); out.push_back(R[i]); }
    if (playing) ppq += 64 * bpm / 60.0 / kSr;
  }
}

int main(int argc, char** argv) {
  const char* path = argc > 1 ? argv[1] : "demo.wav";
  eng.init(kSr);
  std::printf("recordings: %d\n", factory_test::connect(eng, MD_DIR "/Private/Samples"));
  double ppq = 0;

  // 1) Section size: the same snare phrase from 1 player, then a 10-player snare line.
  for (int players : {1, 10}) {
    EngineParams p; p.reverb.mix = 0.2f; p.players[kSecSnare] = players; p.tightness = 0.8f;
    p.master = 1.0f; p.sectionLevel[kSecSnare] = 1.0f; p.soundLevel[kSnare] = 1.0f; p.soundLevel[kSnareRim] = 1.0f;
    eng.setParams(p);
    std::printf("section: %d snare player(s)\n", players);
    const double bpm = 120; const double step = 60.0 / bpm / 4.0;
    const int phrase[] = {120, 0, 60, 0, 110, 50, 50, 0, 120, 0, 60, 60, 127, 0, 0, 0};
    for (int k = 0; k < 16; ++k) {
      if (phrase[k]) eng.noteOn(k == 12 ? 43 : 42, phrase[k]);
      run(step, false, ppq, bpm);
    }
    run(0.7, false, ppq, bpm);
  }

  // 2) Every cadence at a tempo that suits it, with a fill landing on bar 3 and the groove coming back.
  struct Show { int pattern; double bpm; int fillBeats; const char* name; };
  const Show shows[] = {{1, 74, 2, "Slow Drag"}, {2, 92, 2, "Stand Tune"}, {3, 112, 4, "Cadence A"},
                        {4, 124, 4, "Cadence B"}, {5, 160, 4, "Battle 1"}, {6, 172, 4, "Battle 2"}};
  for (const Show& s : shows) {
    EngineParams p;
    p.reverb.mix = 0.24f; p.reverb.size = 0.8f; p.reverb.decay = 2.6f;
    p.cadenceOn = true; p.cadencePattern = s.pattern; p.fill.lengthBeats = s.fillBeats;
    p.players[kSecSnare] = 7; p.players[kSecTenor] = 3; p.players[kSecCymbal] = 3;
    eng.setParams(p);
    ppq = 0;
    std::printf("cadence: %-10s %.0f BPM\n", s.name, s.bpm);
    const double barSec = 4 * 60.0 / s.bpm;
    run(barSec * 1.3, true, ppq, s.bpm);
    eng.triggerFill();                          // lands on bar 3
    run(barSec * 2.7 + 0.05, true, ppq, s.bpm);
    p.cadenceOn = false; eng.setParams(p);
    run(0.9, false, ppq, s.bpm);
  }

  // 3) Stadium hit, freeze, then cut the reverb.
  {
    EngineParams p; p.reverb.mix = 0.45f; p.reverb.size = 1.0f; p.reverb.decay = 6.0f; p.reverb.predelayMs = 60;
    p.players[kSecSnare] = 10; p.players[kSecCymbal] = 4;
    eng.setParams(p);
    eng.noteOn(41, 127); eng.noteOn(43, 127); eng.noteOn(53, 120); eng.noteOn(52, 120);
    run(0.8, false, ppq, 120);
    p.reverb.freeze = true; eng.setParams(p); run(2.0, false, ppq, 120);
    p.reverb.freeze = false; p.reverb.enabled = false; eng.setParams(p); run(1.2, false, ppq, 120);
  }

  float peak = 0; size_t nans = 0;
  for (float v : out) { if (!std::isfinite(v)) ++nans; peak = std::fmax(peak, std::fabs(v)); }
  std::printf("seconds=%.1f peak=%.3f nan=%zu\n", out.size() / 2 / kSr, peak, nans);

  FILE* f = std::fopen(path, "wb");
  if (!f) return 1;
  uint32_t dataBytes = uint32_t(out.size() * 2), srI = uint32_t(kSr), byteRate = srI * 4;
  uint32_t riff = 36 + dataBytes, fmtLen = 16; uint16_t fmt = 1, ch = 2, align = 4, bits = 16;
  std::fwrite("RIFF", 1, 4, f); std::fwrite(&riff, 4, 1, f); std::fwrite("WAVEfmt ", 1, 8, f);
  std::fwrite(&fmtLen, 4, 1, f); std::fwrite(&fmt, 2, 1, f); std::fwrite(&ch, 2, 1, f);
  std::fwrite(&srI, 4, 1, f); std::fwrite(&byteRate, 4, 1, f); std::fwrite(&align, 2, 1, f);
  std::fwrite(&bits, 2, 1, f); std::fwrite("data", 1, 4, f); std::fwrite(&dataBytes, 4, 1, f);
  for (float v : out) { int16_t s = int16_t(std::lrint(clampf(v, -1.0f, 1.0f) * 32767.0f)); std::fwrite(&s, 2, 1, f); }
  std::fclose(f);
  return 0;
}
