// Michigan Drumline - HBCU drumline Rack Extension
// Tempo-aware fill generator.
//
// When the Fill button is pressed the engine reads the song tempo from Reason and:
//   1. picks a style for the tempo (slow ballad / mid cadence / fast stand-battle),
//   2. picks the densest subdivision each section can realistically play at that tempo
//      (so a fill at 70 BPM rolls in sextuplets, at 170 BPM it switches to 8th-note triplets),
//   3. builds the fill from HBCU vocabulary (tenor sweeps, bass split runs, snare rolls with
//      flams, unison hits, stop-time), crescendoing into a full-line hit on the downbeat.
// Every press gives a new variation.
#pragma once

#include "Dsp.h"
#include "Voices.h"

namespace br {

enum FillStyle : int { kStyleAuto = 0, kStyleSlow, kStyleMid, kStyleFast };
enum FillBand : int { kBandSlow = 0, kBandMid, kBandFast };
enum FillTiming : int { kTimingLand = 0, kTimingNextBeat, kTimingNow };

struct FillParams {
  int style = kStyleAuto;
  int lengthBeats = 4;      // 1, 2, 4 or 8
  int timing = kTimingLand; // land on the next bar line / start on next beat / start now
  float intensity = 0.8f;   // 0..1
  float humanize = 0.5f;    // 0..1
  bool hitOnOne = true;     // big unison hit on the downbeat after the fill
  float accent = 0.6f;      // 0 = flat dynamics, 1 = strong accents vs. taps
};

struct FillEvent { double ppq; int inst; float vel; };

inline int bandForTempo(double bpm) {
  if (bpm < 95.0) return kBandSlow;
  if (bpm <= 135.0) return kBandMid;
  return kBandFast;
}

class FillEngine {
public:
  static constexpr int kMaxEvents = 1024;

  bool active() const { return readPos < count; }
  int lastBand() const { return band; }
  void cancel() { count = readPos = 0; }

  // Build a fill. `nowPpq` is the current song position in beats (quarter notes).
  void generate(double nowPpq, double bpm, int beatsPerBar, const FillParams& p, uint32_t seed) {
    rng.seed(seed);
    count = readPos = 0;
    accentAmt = 0.4f + 1.2f * clampf(p.accent, 0.0f, 1.0f);
    band = p.style == kStyleAuto ? bandForTempo(bpm) : p.style - 1;
    const int len = p.lengthBeats < 1 ? 1 : p.lengthBeats;
    if (beatsPerBar < 1) beatsPerBar = 4;

    // Where does the fill start?
    double start;
    if (p.timing == kTimingNow) {
      start = nowPpq;
    } else if (p.timing == kTimingNextBeat) {
      start = std::ceil(nowPpq - 1e-6);
    } else {
      // Land on the one: end exactly on the next bar line that leaves room for the whole fill.
      double bar = std::ceil((nowPpq - 1e-6) / beatsPerBar) * beatsPerBar;
      while (bar - len < nowPpq - 1e-6) bar += beatsPerBar;
      start = bar - len;
    }
    startPos = start;
    endPos = start + len;

    // Realistic note rates (notes per second) per section; pick subdivisions to fit the tempo.
    const double bps = bpm / 60.0;
    const float in = clampf(p.intensity, 0.0f, 1.0f);
    const int sTen = pickSub(bps, 12.5 + 3.0 * in, band, false);
    const int sRoll = pickSub(bps, 22.0 + 6.0 * in, band, true);  // buzz/diddle rolls can go faster
    const int sBass = pickSub(bps, 14.0 + 4.0 * in, band, false); // split run: 5 players share it

    for (int beat = 0; beat < len; ++beat) {
      const double b0 = start + beat;
      const float prog = len > 1 ? float(beat) / float(len - 1) : 1.0f;  // 0 -> 1 crescendo
      const float base = (0.55f + 0.35f * in) * (0.7f + 0.3f * prog);
      const bool last = beat == len - 1;

      int cell = last ? lastBeatCell() : pickCell();
      switch (cell) {
        case 0: tenorSweep(b0, sTen, base); break;
        case 1: bassSplit(b0, sBass, base, rng.uni() < 0.5f); break;
        case 2: snareRoll(b0, sRoll, base, prog); break;
        case 3: unisonHits(b0, base); break;
        case 4: stopTime(b0, base); break;
        case 5: { // last beat build: snare roll + bass split together
          snareRoll(b0, sRoll, base, 1.0f);
          bassSplit(b0, sBass, base * 0.9f, true);
          break;
        }
      }
      // Snare backbone: accent the downbeat of each beat unless the cell is a roll/hits.
      if (cell == 0 || cell == 1) addFlam(b0, kSnareRim, base * 0.9f);
    }

    if (p.hitOnOne) {
      double hit = start + len;
      add(hit, kCrash, 1.0f);
      add(hit, kBass1, 1.0f); add(hit, kBass2, 1.0f); add(hit, kBass3, 1.0f);
      add(hit, kBass4, 1.0f); add(hit, kBass5, 1.0f);
      addFlam(hit, kSnareRim, 1.0f);
      add(hit, kSpock2, 1.0f);
      add(hit, kTenor4, 0.95f);
    }

    humanize(p.humanize, start);
    sort();
  }

  // Pops every event with ppq < untilPpq. Returns false when none are left in this window.
  bool next(double untilPpq, FillEvent& out) {
    if (readPos < count && events[readPos].ppq < untilPpq) { out = events[readPos++]; return true; }
    return false;
  }

  double startPpq() const { return startPos; }
  double endPpq() const { return endPos; }      // the downbeat the fill lands on

  // Moves the whole fill in time (used when the groove runs from its own start point).
  void shift(double beats) {
    for (int i = 0; i < count; ++i) events[i].ppq += beats;
    startPos += beats; endPos += beats;
  }

private:
  // Densest subdivision (notes per beat) whose rate stays playable at this tempo.
  static int pickSub(double bps, double maxRate, int band, bool roll) {
    static const int slow[] = {8, 6, 3, 2};
    static const int slowRoll[] = {12, 8, 6, 4, 3};
    static const int mid[] = {6, 4, 3, 2};
    static const int midRoll[] = {8, 6, 4, 3};
    static const int fast[] = {4, 3, 2, 1};
    const int* list; int n;
    if (band == kBandSlow) { list = roll ? slowRoll : slow; n = roll ? 5 : 4; }
    else if (band == kBandMid) { list = roll ? midRoll : mid; n = 4; }
    else { list = fast; n = 4; }
    for (int i = 0; i < n; ++i) if (bps * list[i] <= maxRate) return list[i];
    return list[n - 1];
  }

  int pickCell() {
    // Weights per style: tenor sweep, bass split, snare roll, unison hits, stop-time
    static const float w[3][5] = {
      {0.35f, 0.20f, 0.30f, 0.15f, 0.00f},   // slow: sextuplet sweeps and rolls
      {0.30f, 0.30f, 0.20f, 0.20f, 0.00f},   // mid: cadence trade-offs
      {0.22f, 0.25f, 0.08f, 0.30f, 0.15f},   // fast: unisons and stop-time
    };
    float r = rng.uni(), acc = 0.0f;
    for (int i = 0; i < 5; ++i) { acc += w[band][i]; if (r < acc) return i; }
    return 0;
  }

  int lastBeatCell() {
    float r = rng.uni();
    if (band == kBandFast) return r < 0.6f ? 3 : 5;
    return r < 0.65f ? 5 : 0;
  }

  // Scales the gap between accents (1.0) and taps (< 1.0) by the Accent knob.
  float acc(float factor) const { return clampf(1.0f - (1.0f - factor) * accentAmt, 0.15f, 1.0f); }

  void add(double ppq, int inst, float vel) {
    if (count >= kMaxEvents) return;
    events[count++] = {ppq, inst, clampf(vel, 0.05f, 1.0f)};
  }

  void addFlam(double ppq, int inst, float vel) {
    add(ppq - 0.035, kSnare, vel * acc(0.45f));   // grace note
    add(ppq, inst, vel);
  }

  void tenorSweep(double b0, int sub, float vel) {
    // Around-the-drums patterns (quints: 1 high .. 4 low, spocks above).
    static const int pats[4][8] = {
      {kTenor1, kTenor2, kTenor3, kTenor4, kTenor3, kTenor2, kSpock1, kSpock2},
      {kSpock2, kSpock1, kTenor1, kTenor2, kTenor3, kTenor4, kTenor3, kTenor4},
      {kTenor4, kTenor3, kTenor2, kTenor1, kSpock1, kTenor1, kSpock2, kTenor2},
      {kTenor1, kTenor3, kTenor2, kTenor4, kTenor1, kSpock1, kTenor2, kSpock2},
    };
    const int* pat = pats[rng.range(4)];
    for (int i = 0; i < sub; ++i) {
      float accent = (i == 0) ? 1.0f : ((sub % 3 == 0 && i % 3 == 0) ? 0.9f : 0.72f);
      add(b0 + double(i) / sub, pat[i % 8], vel * acc(accent));
    }
  }

  void bassSplit(double b0, int sub, float vel, bool upward) {
    for (int i = 0; i < sub; ++i) {
      int k = i % 5;
      int inst = upward ? (kBass5 - k) : (kBass1 + k);   // high->low reads as "falling" run
      add(b0 + double(i) / sub, inst, vel * acc(i == 0 ? 1.0f : 0.85f));
    }
  }

  void snareRoll(double b0, int sub, float vel, float prog) {
    for (int i = 0; i < sub; ++i) {
      float c = 0.6f + 0.4f * (float(i) / sub) * (0.5f + 0.5f * prog);   // crescendo
      add(b0 + double(i) / sub, i == 0 ? kSnareRim : kSnare, vel * (i == 0 ? 1.0f : acc(c)));
    }
  }

  void unisonHits(double b0, float vel) {
    // Syncopated full-line hits.
    static const double rhythms[4][3] = {
      {0.0, 0.5, -1}, {0.0, 1.0 / 3.0, 2.0 / 3.0}, {0.0, 0.75, -1}, {0.25, 0.75, -1},
    };
    const double* r = rhythms[rng.range(4)];
    for (int i = 0; i < 3; ++i) {
      if (r[i] < 0) break;
      double t = b0 + r[i];
      add(t, kBass1, vel); add(t, kBass3, vel); add(t, kBass5, vel);
      addFlam(t, kSnareRim, vel);
      add(t, kSpock1, vel * 0.9f);
      if (i == 0 && rng.uni() < 0.5f) add(t, kCymTap, vel * 0.8f);
    }
  }

  void stopTime(double b0, float vel) {
    // One sharp accent then silence; the space is the point.
    add(b0, kSnareRim, vel);
    add(b0, kBass2, vel);
    add(b0, kCrashChoke, vel * 0.9f);
  }

  void humanize(float amount, double start) {
    const double jitter = 0.010 * clampf(amount, 0.0f, 1.0f);
    // Sticking: alternate right/left hands per section; the weaker hand is a touch softer
    // and a hair later, the way real players are.
    int hand[kNumSections] = {0};
    for (int i = 0; i < count; ++i) {
      int sec = sectionOf(events[i].inst);
      if (sec == kSecBass || events[i].vel >= 0.97f) continue;   // basses: one mallet each; keep big hits
      if ((hand[sec]++ & 1) != 0) {
        events[i].vel *= 1.0f - 0.07f * amount;
        events[i].ppq += 0.004 * amount;
      }
    }
    for (int i = 0; i < count; ++i) {
      events[i].ppq += jitter * rng.bi();
      if (events[i].ppq < start - 0.05) events[i].ppq = start - 0.05;
      events[i].vel = clampf(events[i].vel * (1.0f + 0.08f * amount * rng.bi()), 0.05f, 1.0f);
    }
  }

  void sort() {   // insertion sort: small n, no allocation
    for (int i = 1; i < count; ++i) {
      FillEvent e = events[i]; int j = i - 1;
      while (j >= 0 && events[j].ppq > e.ppq) { events[j + 1] = events[j]; --j; }
      events[j + 1] = e;
    }
  }

  FillEvent events[kMaxEvents];
  int count = 0, readPos = 0;
  double startPos = 0.0, endPos = 0.0;
  int band = kBandMid;
  float accentAmt = 1.0f;
  Rng rng;
};

} // namespace br
