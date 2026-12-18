// Michigan Drumline - HBCU drumline Rack Extension
// The whole instrument, independent of the Rack Extension SDK so it can be tested anywhere.
#pragma once

#include "Dsp.h"
#include "Voices.h"
#include "FillEngine.h"
#include "Groove.h"
#include "FactoryKit.h"
#include "Reverb.h"

namespace br {

struct EngineParams {
  float sectionLevel[kNumSections] = {0.85f, 0.8f, 0.75f, 0.6f};   // bass, snare, tenors, cymbals
  float tuneSemis = 0.0f;   // -12..12
  float tension = 0.75f;    // 0..1
  float humanize = 0.5f;    // 0..1
  float master = 0.8f;      // 0..1
  float velSens = 0.85f;    // 0 = every hit the same, 1 = full MIDI velocity range
  float velCurve = 0.0f;    // -1 = soft (light touch gets loud fast) .. +1 = hard (must hit hard)
  FillParams fill;
  ReverbParams reverb;

  // Groove (cadence) player.
  bool cadenceOn = false;
  int cadencePattern = 0;            // 0 = Auto, 1..6

  // Section size: how many players hit together on each sound, and how tight they are.
  int players[kNumSections] = {1, 6, 3, 3};   // bass (per drum), snares, tenors, cymbals
  bool recorded = true;              // true: factory recordings, false: synthesized drums
  float tightness = 0.8f;            // 1 = robot-tight, 0 = loose

  // Per-sound controls: switch any sound off/on, set its level, and choose whether
  // a loaded user sample replaces the built-in sound.
  bool soundOn[kNumInst];
  float soundLevel[kNumInst];
  bool useSample[kNumInst];
  EngineParams() {
    for (int i = 0; i < kNumInst; ++i) { soundOn[i] = true; soundLevel[i] = 0.8f; useSample[i] = true; }
  }
};

class Engine {
public:
  static constexpr int kMaxVoices = 160;
  static constexpr int kMaxPerPlayer = 3;   // natural overlap per player; older hits get damped

  void init(float sampleRate) {
    sr = sampleRate;
    globals.sr = sr;
    reverb.init(sr);
    buildZones();
    setParams(EngineParams());
  }

  // Silence everything (Reason's "reset audio" request). Allocates nothing.
  void reset() {
    for (auto& vc : voices) vc.active = false;
    conductor.reset();
    conductor.setCadenceHeld(false);
    buzzHeld = false;
    reverb.clear();
  }

  void setParams(const EngineParams& p) {
    // Switching a sound off cuts it immediately (short fade, no click).
    for (auto& vc : voices)
      if (vc.active && vc.inst >= 0 && !p.soundOn[vc.inst] && !vc.releasing) vc.release(0.008f, sr);
    params = p;
    globals.tuneRatio = std::pow(2.0f, clampf(p.tuneSemis, -12.0f, 12.0f) / 12.0f);
    globals.tension = clampf(p.tension, 0.0f, 1.0f);
    globals.humanize = clampf(p.humanize, 0.0f, 1.0f);
    params.fill.humanize = globals.humanize;
    reverb.setParams(p.reverb);
    ConductorParams cp;
    cp.fill = params.fill;
    cp.cadenceOn = p.cadenceOn;
    cp.cadencePattern = p.cadencePattern;
    const bool was = conductor.cadenceActive();
    conductor.setParams(cp);
    conductor.cadenceButtonChanged(was);
  }

  // Song position from Reason. Call once per block before render().
  void setTransport(bool playing, double ppq, double tempoBpm, int beatsPerBar) {
    conductor.setTransport(playing, ppq, tempoBpm, beatsPerBar);
  }

  // Connect a user sample to a sound (or clear it with loaded = false).
  void setSample(int inst, const SampleSlot& slot) {
    if (inst < 0 || inst >= kNumInst) return;
    // Stop voices still reading the old sample before it is replaced or removed.
    for (auto& vc : voices) if (vc.active && vc.smp == &slots[inst]) vc.active = false;
    slots[inst] = slot;
  }
  const SampleSlot& sample(int inst) const { return slots[inst]; }

  // Connect one factory recording (see FactoryKit.h). Call again when Reason finishes loading it.
  void setFactorySample(int i, const SampleSlot& slot) {
    if (i < 0 || i >= kNumFactorySlots) return;
    for (auto& vc : voices) if (vc.active && vc.smp == &factory[i]) vc.active = false;
    factory[i] = slot;
  }
  const SampleSlot& factorySample(int i) const { return factory[i]; }

  double tempo() const { return conductor.tempo(); }
  int tempoBand() const { return conductor.tempoBand(); }
  bool fillActive() const { return conductor.fillActive(); }
  bool cadenceActive() const { return conductor.cadenceActive(); }

  void triggerFill() { conductor.triggerFill(lastFillVel); lastFillVel = 0.8f; }

  // MIDI velocity -> hit strength, using the Velocity Sens and Velocity Curve knobs.
  float mapVelocity(int velocity) const {
    float v = clampf(velocity / 127.0f, 0.0f, 1.0f);
    float c = clampf(params.velCurve, -1.0f, 1.0f);
    v = std::pow(v, std::pow(2.5f, c));            // curve: exponent 0.4 .. 2.5
    float sens = clampf(params.velSens, 0.0f, 1.0f);
    return 0.8f + (v - 0.8f) * sens;               // sens 0 -> fixed strong hit
  }

  void noteOn(int note, int velocity) {
    if (note == kNoteFill) {
      if (!conductor.fillActive()) { lastFillVel = mapVelocity(velocity); triggerFill(); }
      return;
    }
    if (note == kNoteCadence) { conductor.setCadenceHeld(true); return; }
    if (note == 44 && usesRecording(kSnareBuzz)) {   // recorded press roll: keep re-striking while held
      buzzHeld = true; buzzVel = mapVelocity(velocity); buzzTimer = 0; return;
    }
    float v = mapVelocity(velocity);
    if (note == kNoteBassUnison) {
      for (int b = kBass1; b <= kBass5; ++b) strike(b, v);   // switched-off basses stay silent
      return;
    }
    int inst = instForNote(note);
    if (inst >= 0) strike(inst, v);
  }

  void noteOff(int note) {
    if (note == kNoteCadence) { conductor.setCadenceHeld(false); return; }
    if (note == 44) buzzHeld = false;
    int inst = instForNote(note);
    if (inst != kSnareBuzz) return;
    for (auto& vc : voices)
      if (vc.active && vc.inst == kSnareBuzz && vc.held) { vc.held = false; vc.release(0.06f, sr); }
  }

  // Renders n samples (replaces the contents of L/R).
  void render(float* L, float* R, int n) {
    while (n > kMaxBlock) { render(L, R, kMaxBlock); L += kMaxBlock; R += kMaxBlock; n -= kMaxBlock; }
    int nStrikes = conductor.advance(n, sr, strikes);
    // Recorded buzz roll: soft snare strokes every ~22-38 ms while the key is held.
    if (buzzHeld) {
      while (buzzTimer < n && nStrikes < Conductor::kMaxStrikes) {
        strikes[nStrikes++] = {buzzTimer, kSnareBuzz, clampf(buzzVel * (0.55f + 0.35f * ensRng.uni()), 0.05f, 1.0f)};
        buzzTimer += int((0.022f + 0.016f * ensRng.uni()) * sr);
      }
      buzzTimer -= n;
      for (int i = 1; i < nStrikes; ++i) {          // keep strikes in time order
        Strike t = strikes[i]; int j = i - 1;
        while (j >= 0 && strikes[j].offset > t.offset) { strikes[j + 1] = strikes[j]; --j; }
        strikes[j + 1] = t;
      }
    }
    for (auto& vc : voices) if (vc.active && vc.smp) vc.prefetch(n);

    float sec[kNumSections][2][kMaxBlock];
    for (int k = 0; k < kNumSections; ++k)
      for (int s = 0; s < n; ++s) { sec[k][0][s] = 0.0f; sec[k][1][s] = 0.0f; }

    // Render in runs between strikes: each voice processes a run of samples at a time
    // (much faster than visiting every voice on every sample), and new hits start exactly
    // on their sample.
    int pos = 0, next = 0;
    while (pos < n) {
      while (next < nStrikes && strikes[next].offset <= pos) { strike(strikes[next].inst, strikes[next].vel); ++next; }
      const int end = next < nStrikes ? strikes[next].offset : n;
      for (auto& vc : voices) {
        if (!vc.active) continue;
        const int k = sectionOf(vc.inst);
        float* l = sec[k][0]; float* r = sec[k][1];
        for (int s = pos; s < end && vc.active; ++s) vc.render(l[s], r[s], sr);
      }
      pos = end;
    }
    for (int s = 0; s < n; ++s) {
      float l = 0, r = 0;
      for (int k = 0; k < kNumSections; ++k) {
        const float g = params.sectionLevel[k];
        l += sec[k][0][s] * g; r += sec[k][1][s] * g;
      }
      dryL[s] = l; dryR[s] = r;
    }

    for (int s = 0; s < n; ++s) { L[s] = dryL[s]; R[s] = dryR[s]; }
    reverb.process(dryL, dryR, L, R, n);

    const float m = params.master * 0.5f;
    for (int s = 0; s < n; ++s) {
      // Gentle bus limiter so unison hits never clip.
      L[s] = std::tanh(L[s] * m * 1.2f);
      R[s] = std::tanh(R[s] * m * 1.2f);
    }
  }

  static constexpr int kMaxBlock = 64;   // Rack Extensions render in 64-sample batches

  // Counts every hit per sound (for "hit" lights on a panel).
  uint32_t hits[kNumInst] = {0};

private:
  // One hit from the section: every player on that sound strikes, a few ms apart,
  // each slightly different in pitch, level and position.
  void strike(int inst, float vel) {
    if (inst < 0 || inst >= kNumInst || !params.soundOn[inst]) return;   // sound switched off
    ++hits[inst];
    if (inst == kCrashChoke) {
      for (auto& vc : voices) if (vc.active && sectionOf(vc.inst) == kSecCymbal) vc.release(0.03f, sr);
    }
    const int sec = sectionOf(inst);
    int n = params.players[sec];
    n = n < 1 ? 1 : (n > 12 ? 12 : n);
    if (inst == kSnareBuzz || inst == kSnareClick) n = n > 4 ? 4 : n;   // keep held rolls light

    // Limit overlap per drum: damp the oldest hits on the same drum.
    int same = 0;
    for (auto& vc : voices) if (vc.active && vc.inst == inst && !vc.releasing) ++same;
    // Each player's previous hit keeps ringing (natural), but older tails are damped.
    const int keep = n + (n < kMaxPerPlayer ? 2 * n : kMaxPerPlayer);
    for (int k = same - keep; k >= 0; --k) {
      int oldest = -1, oldestAge = -1;
      for (int i = 0; i < kMaxVoices; ++i) {
        Voice& vc = voices[i];
        if (vc.active && vc.inst == inst && !vc.releasing && vc.age > oldestAge) { oldestAge = vc.age; oldest = i; }
      }
      if (oldest < 0) break;
      voices[oldest].release(0.02f, sr);
    }

    const float spreadMs = 1.0f + 24.0f * std::pow(1.0f - clampf(params.tightness, 0.0f, 1.0f), 1.5f);
    const float playerGain = std::pow(float(n), -0.35f);     // a bigger line is bigger, not n times louder
    const float lvl = clampf(params.soundLevel[inst], 0.0f, 1.0f) * 1.25f * playerGain;   // 0.8 = unity
    const float width = sec == kSecBass ? 0.12f : 0.35f;
    for (int p = 0; p < n; ++p) {
      int slot = -1, stealAge = -1;
      for (int i = 0; i < kMaxVoices; ++i) {
        if (!voices[i].active) { slot = i; break; }
        if (voices[i].age > stealAge) { stealAge = voices[i].age; slot = i; }
      }
      const uint32_t seed = ++seedCounter * 747796405u + 1u;
      Voice& v = voices[slot];
      VoiceGlobals g = globals;
      if (p > 0) g.humanize = g.humanize > 0.6f ? g.humanize : 0.6f;   // players never match exactly
      const float pv = p == 0 ? vel : clampf(vel * (0.9f + 0.1f * ensRng.uni()), 0.0f, 1.0f);
      const FactoryZone* z = nullptr;
      if (params.useSample[inst] && slots[inst].loaded && slots[inst].read)
        v.startSample(slots[inst], inst, pv, g, seed, panOf(inst));            // your own sample
      else if ((z = pickZone(inst, pv)) != nullptr) {
        // Factory recording: the layer fits the strength; within it, a little level change.
        float pos = pv * z->layers - float(z->layer);                         // 0..1 inside the layer
        float tension = 0.9f + 0.13f * globals.tension;                       // Tension still shifts pitch a little
        const float rollBoost = (inst == kSnareBuzz ? 2.0f : 1.0f) * 1.33f;   // 1.33: same loudness as the synth kit
        v.startSample(factory[z->slot], inst, pv, g, seed, panOf(inst), z->ratio * tension / (0.9f + 0.13f * 0.75f),
                      true, (0.75f + 0.25f * clampf(pos, 0.0f, 1.0f)) * rollBoost, z->damp);
      } else
        v.start(inst, pv, g, seed);
      if (inst == kSnareBuzz && v.smp) v.release(0.06f, sr);   // recorded roll strokes are short
      if (p > 0 && !v.smp) {
        // Extra players: the lead player carries the fine detail; in a blend of many hits the
        // upper modes and the long wire tail of the others are masked, so keep them light.
        if (v.nPart > 4) v.nPart = 4;
        if (v.nTailAmp > 0.0f) { v.nTailAmp *= 0.6f; v.nTail.mul *= v.nTail.mul; }   // tail decays twice as fast
      }
      if (n > 1) {
        float pos = (float(p) / float(n - 1)) * 2.0f - 1.0f;        // spread the line across the field
        v.setPan(clampf(panOf(inst) + pos * width, -1.0f, 1.0f));
        if (p > 0) v.delay = int(std::fabs(ensRng.bi() + ensRng.bi()) * 0.5f * spreadMs * 0.001f * sr);
      }
      v.gainL *= lvl; v.gainR *= lvl;
    }
  }

  bool usesRecording(int inst) const {
    if (params.useSample[inst] && slots[inst].loaded) return false;
    return params.recorded && zoneCount[inst] > 0 && zonesLoaded(inst);
  }
  bool zonesLoaded(int inst) const {
    for (int k = 0; k < zoneCount[inst]; ++k) if (factory[zones[zoneStart[inst] + k].slot].loaded) return true;
    return false;
  }
  // Picks the recording for a hit: the strength layer that matches, a different take than
  // last time (round robin), and only recordings that have finished loading.
  const FactoryZone* pickZone(int inst, float vel) {
    if (!params.recorded || zoneCount[inst] == 0) return nullptr;
    const FactoryZone* first = &zones[zoneStart[inst]];
    const int layers = first->layers;
    int want = int(clampf(vel, 0.0f, 0.999f) * layers);
    for (int d = 0; d < layers; ++d) {                        // nearest layer that is loaded
      for (int sgn = -1; sgn <= 1; sgn += 2) {
        int layer = want + sgn * d;
        if (layer < 0 || layer >= layers || (d == 0 && sgn > 0)) continue;
        int cands[16]; int nc = 0;
        for (int k = 0; k < zoneCount[inst] && nc < 16; ++k)
          if (first[k].layer == layer && factory[first[k].slot].loaded) cands[nc++] = k;
        if (nc == 0) continue;
        // Round robin: never the same take twice in a row when there is a choice.
        int pick;
        if (nc == 1) pick = cands[0];
        else {
          int others[16]; int no = 0;
          for (int c = 0; c < nc; ++c) if (cands[c] != lastZone[inst]) others[no++] = cands[c];
          pick = others[ensRng.range(no)];
        }
        lastZone[inst] = pick;
        return &first[pick];
      }
    }
    return nullptr;
  }
  void buildZones() {
    const FactoryZone* all = factoryZones();
    int n = 0;
    for (int inst = 0; inst < kNumInst; ++inst) {
      zoneStart[inst] = n; zoneCount[inst] = 0; lastZone[inst] = -1;
      for (int k = 0; k < kNumFactoryZones; ++k)
        if (all[k].inst == inst) { zones[n++] = all[k]; ++zoneCount[inst]; }
    }
  }

  float sr = 44100.0f;
  VoiceGlobals globals;
  EngineParams params;
  Voice voices[kMaxVoices];
  SampleSlot slots[kNumInst];
  SampleSlot factory[kNumFactorySlots];
  FactoryZone zones[kNumFactoryZones];
  int zoneStart[kNumInst] = {0}, zoneCount[kNumInst] = {0}, lastZone[kNumInst] = {0};
  bool buzzHeld = false; float buzzVel = 0.0f; int buzzTimer = 0;
  Conductor conductor;
  Strike strikes[Conductor::kMaxStrikes];
  Rng ensRng;
  Reverb reverb;
  uint32_t seedCounter = 1;
  float lastFillVel = 0.8f;
  float dryL[kMaxBlock], dryR[kMaxBlock];
};

} // namespace br
