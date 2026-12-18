// Michigan Drumline - HBCU drumline Rack Extension
// Cadence (groove) patterns and the Conductor, which schedules grooves and fills against
// the song position. Used by the drum instrument (to play sounds) and by the Player
// device (to send the same parts out as MIDI notes).
#pragma once

#include "Dsp.h"
#include "Voices.h"
#include "FillEngine.h"

namespace br {

// ---------------------------------------------------------------------------
// Patterns: one bar of 4/4, one string per drum. Steps per bar = string length
// (16 = 16th notes, 12 = 8th-note triplets, 24 = sextuplets).
//   X accent   x normal   o ghost   f flam (snare lane: grace note + rimshot)   . rest
// In the snare lane, X plays a rimshot.
// ---------------------------------------------------------------------------
struct PatternDef {
  const char* name;
  const char* b1; const char* b2; const char* b3; const char* b4; const char* b5;
  const char* sn;
  const char* t1; const char* t2; const char* t3; const char* t4; const char* s1; const char* s2;
  const char* crash; const char* choke; const char* tap;
};

constexpr int kNumPatterns = 6;
enum { kPatSlowDrag = 0, kPatStandTune, kPatCadenceA, kPatCadenceB, kPatBattle1, kPatBattle2 };

inline const PatternDef& patternDef(int i) {
  static const PatternDef defs[kNumPatterns] = {
    {"Slow Drag",   // sextuplet feel, heavy 1 and 3, tenor answer on 4
     "X...........X...........", "...x....................", "...............x........",
     ".........x...........x..", "......................x.",
     "o.oo..f.o.oo..o.oo..f.oo",
     "....x..............x....", "....................x...", ".....x...............x..",
     "......................x.", "..........x.............", ".......................X",
     "X.......................", "", "............x..........."},
    {"Stand Tune",  // bouncy 16ths
     "X.......X.......", "......x.......x.", "...x.......x....", ".....x.......x..", "..x.........x..x",
     "o.o.f.ooo.o.f.o.",
     "x.......x.......", "..x.......x.....", "...x.......x....", ".......x.......x",
     "......X.........", "..............X.",
     "X...............", "", "........x......."},
    {"Cadence A",
     "X.....x.........", "...x.......x....", "..x.....x....x..", ".x.........x....", "....x.......x..x",
     "X.o.f.o.x.o.f.oo",
     "..x.......x.....", "...x.......x....", ".x.......x......", "x.......x.......",
     "......x.......X.", "..............x.",
     "X...............", "", "........x......."},
    {"Cadence B",   // triplet swing
     "X.....X.....", "..x.....x...", "....x.....x.", ".x.......x..", "...x.x.....x",
     "o.xo.fo.xo.f",
     "x.....x.....", ".x.....x....", "..x.....x...", "...x.....x..",
     "....x.......", "..........X.",
     "X...........", "", "......x....."},
    {"Battle 1",
     "X...X...X...X...", "..x.......x.....", "......x.......x.", "...............x", "...x.......x....",
     "f.o.f.o.fo.of.o.",
     "X...........X...", "..x.......x.....", "....x.......x...", "......x.......x.",
     "........X.......", "...............X",
     "X.......X.......", "", ""},
    {"Battle 2",    // stop-time unisons
     "X..X..X.........", "............x...", "X..X..X.........", "..............x.", "X..X..X.....x.x.",
     "f..f..f...o.x.xX",
     "X..X..X.........", "..........x.....", "...........x....", "............x...",
     ".............x..", "...............X",
     "X..X..X.........", ".........x......", ""},
  };
  return defs[i < 0 ? 0 : (i >= kNumPatterns ? kNumPatterns - 1 : i)];
}

struct PatternEvent { float beat; int inst; float vel; };

struct Pattern {
  static constexpr int kMax = 160;
  PatternEvent ev[kMax];
  int count = 0;

  void build(const PatternDef& d) {
    count = 0;
    struct Lane { const char* s; int inst; bool snare; };
    const Lane lanes[] = {
      {d.b1, kBass1, false}, {d.b2, kBass2, false}, {d.b3, kBass3, false}, {d.b4, kBass4, false}, {d.b5, kBass5, false},
      {d.sn, kSnare, true},
      {d.t1, kTenor1, false}, {d.t2, kTenor2, false}, {d.t3, kTenor3, false}, {d.t4, kTenor4, false},
      {d.s1, kSpock1, false}, {d.s2, kSpock2, false},
      {d.crash, kCrash, false}, {d.choke, kCrashChoke, false}, {d.tap, kCymTap, false},
    };
    for (const Lane& l : lanes) {
      int n = 0; while (l.s[n]) ++n;
      if (n == 0) continue;
      for (int i = 0; i < n; ++i) {
        const char c = l.s[i];
        const float beat = 4.0f * float(i) / float(n);
        switch (c) {
          case 'X': add(beat, l.snare ? kSnareRim : l.inst, 1.0f); break;
          case 'x': add(beat, l.inst, 0.78f); break;
          case 'o': add(beat, l.inst, 0.42f); break;
          case 'f': add(beat - 0.035f, kSnare, 0.4f); add(beat, l.snare ? kSnareRim : l.inst, 1.0f); break;
          default: break;
        }
      }
    }
    // Sort by time (insertion sort, runs once at start-up).
    for (int i = 1; i < count; ++i) {
      PatternEvent e = ev[i]; int j = i - 1;
      while (j >= 0 && ev[j].beat > e.beat) { ev[j + 1] = ev[j]; --j; }
      ev[j + 1] = e;
    }
  }

private:
  void add(float beat, int inst, float vel) {
    if (count >= kMax) return;
    if (beat < 0.0f) beat += 4.0f;   // grace note before beat 1 wraps to the end of the bar
    ev[count++] = {beat, inst, vel};
  }
};

// ---------------------------------------------------------------------------
// Conductor
// ---------------------------------------------------------------------------
struct ConductorParams {
  FillParams fill;
  bool cadenceOn = false;
  int cadencePattern = 0;     // 0 = Auto (by tempo), 1..6 = a specific pattern
  float cadenceLevel = 0.85f; // overall groove dynamics (fills keep their own)
};

struct Strike { int offset; int inst; float vel; };

class Conductor {
public:
  static constexpr int kMaxStrikes = 256;

  Conductor() { for (int i = 0; i < kNumPatterns; ++i) patterns[i].build(patternDef(i)); }

  void setParams(const ConductorParams& p) { prm = p; }
  const ConductorParams& params() const { return prm; }

  void setTransport(bool playing, double ppq, double tempoBpm, int beatsPerBar) {
    bpm = tempoBpm > 1.0 ? tempoBpm : 120.0;
    bar = beatsPerBar > 0 ? beatsPerBar : 4;
    if (playing) {
      if (std::fabs(ppq - clock) > 0.25) {          // loop or locate: start fresh
        if (fills.active()) fills.cancel();
        muteStart = muteEnd = -1e9;
      }
      clock = ppq;
    }
    if (playing != isPlaying && !playing && cadenceActive()) origin = std::ceil(clock - 1e-6);
    isPlaying = playing;
  }

  void setCadenceHeld(bool held) {
    bool was = cadenceActive();
    cadenceHeld = held;
    if (!was && cadenceActive() && !isPlaying) origin = std::ceil(clock - 1e-6);
  }

  void cadenceButtonChanged(bool was) {
    if (!was && cadenceActive() && !isPlaying) origin = std::ceil(clock - 1e-6);
  }

  bool cadenceActive() const { return prm.cadenceOn || cadenceHeld; }
  bool fillActive() const { return fills.active(); }
  double tempo() const { return bpm; }
  int tempoBand() const { return prm.fill.style == kStyleAuto ? bandForTempo(bpm) : prm.fill.style - 1; }

  // Which pattern plays in a given bar (Auto: the tempo's main groove, with its partner
  // pattern as a variation every 4th bar).
  int patternForBar(long barIndex) const {
    if (prm.cadencePattern >= 1) return prm.cadencePattern - 1;
    int band = bandForTempo(bpm);
    int a = band * 2, b = band * 2 + 1;
    return (barIndex % 4 == 3) ? b : a;
  }

  void triggerFill(float strength = 0.8f) {
    FillParams fp = prm.fill;
    fp.intensity = clampf(fp.intensity * (0.6f + 0.5f * strength), 0.0f, 1.0f);
    if (!isPlaying && fp.timing == kTimingLand && !cadenceActive()) fp.timing = kTimingNow;
    // Bars are counted from the song start, or from where the groove began when stopped.
    const double o = originNow();
    fills.generate(clock - o, bpm, bar, fp, ++seed * 2654435761u);
    fills.shift(o);
    // The groove steps aside for the fill and comes back after the hit.
    double start = fills.startPpq();
    double hit = fills.endPpq();
    muteStart = start - 0.02;
    muteEnd = fp.hitOnOne ? hit + 0.24 : hit - 1e-6;
  }

  // Advances `n` samples and returns the strikes that fall inside them (sample offsets).
  int advance(int n, float sr, Strike* out) {
    int count = 0;
    const double dppq = bpm / 60.0 / sr;
    const double start = clock, end = clock + n * dppq;
    auto offsetOf = [&](double ppq) {
      int o = int((ppq - start) / dppq);
      return o < 0 ? 0 : (o >= n ? n - 1 : o);
    };

    FillEvent fe;
    while (count < kMaxStrikes && fills.next(end, fe)) out[count++] = {offsetOf(fe.ppq), fe.inst, fe.vel};

    if (cadenceActive()) {
      const double o = originNow();
      const double rs = start - o, re = end - o;     // relative to the groove's start
      long b0 = long(std::floor(rs / 4.0)), b1 = long(std::floor(re / 4.0));
      for (long b = b0; b <= b1 && count < kMaxStrikes; ++b) {
        if (b < 0) continue;
        const Pattern& p = patterns[patternForBar(b)];
        for (int i = 0; i < p.count && count < kMaxStrikes; ++i) {
          double t = double(b) * 4.0 + p.ev[i].beat;
          if (t < rs || t >= re) continue;
          double abs = t + o;
          if (abs >= muteStart && abs < muteEnd) continue;
          float v = p.ev[i].vel * prm.cadenceLevel * (1.0f + 0.08f * prm.fill.humanize * rng.bi());
          out[count++] = {offsetOf(abs), p.ev[i].inst, clampf(v, 0.05f, 1.0f)};
        }
      }
    }
    clock = end;
    // Strikes must be in time order for sample-accurate playback.
    for (int i = 1; i < count; ++i) {
      Strike s = out[i]; int j = i - 1;
      while (j >= 0 && out[j].offset > s.offset) { out[j + 1] = out[j]; --j; }
      out[j + 1] = s;
    }
    return count;
  }

  void reset() { fills.cancel(); muteStart = muteEnd = -1e9; }

private:
  double originNow() const { return isPlaying ? 0.0 : origin; }

public:

private:
  ConductorParams prm;
  Pattern patterns[kNumPatterns];
  FillEngine fills;
  Rng rng;
  double clock = 0.0, bpm = 120.0, origin = 0.0;
  double muteStart = -1e9, muteEnd = -1e9;
  int bar = 4;
  bool isPlaying = false, cadenceHeld = false;
  uint32_t seed = 1;
};

} // namespace br
