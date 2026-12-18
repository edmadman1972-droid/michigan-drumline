#include "PlayerDevice.h"

#include <algorithm>
#include <cmath>

namespace michigandrumline_player {

namespace {
constexpr double kPPQResolution = 15360.0;
constexpr float kNoteSeconds = 0.06f;       // drum hits are short notes
constexpr float kBuzzSeconds = 0.25f;       // the buzz roll key needs to be held
}  // namespace

PlayerDevice::PlayerDevice(double sampleRate) : mSampleRate(float(sampleRate)) {
  for (int& r : mRemaining) r = -1;
}

void PlayerDevice::resolveRefs() {
  mProps = JBox_GetMotherboardObjectRef("/custom_properties");
  mNotes = JBox_GetMotherboardObjectRef("/note_states");
  mTransport = JBox_GetMotherboardObjectRef("/transport");
  mEnv = JBox_GetMotherboardObjectRef("/environment");
  for (int i = 0; i < kNumParams; ++i) mParamRefs[i] = JBox_MakePropertyRef(mProps, kParamNames[i]);
  mTempoRef = JBox_MakePropertyRef(mProps, "tempo_display");
  mBandRef = JBox_MakePropertyRef(mProps, "tempo_band");
  mFillActiveRef = JBox_MakePropertyRef(mProps, "fill_active");
  mCadenceActiveRef = JBox_MakePropertyRef(mProps, "cadence_active");
}

void PlayerDevice::readParams() {
  auto v = [this](int tag) { return JBox_GetNumber(JBox_LoadMOMProperty(mParamRefs[tag - 1])); };
  static const int kLengths[4] = {1, 2, 4, 8};
  br::ConductorParams p;
  p.fill.style = int(v(kTag_fill_style));
  p.fill.lengthBeats = kLengths[std::min(3, std::max(0, int(v(kTag_fill_length))))];
  p.fill.timing = int(v(kTag_fill_timing));
  p.fill.intensity = float(v(kTag_fill_intensity));
  p.fill.accent = float(v(kTag_fill_accent));
  p.fill.hitOnOne = v(kTag_fill_hit) > 0.5;
  p.fill.humanize = float(v(kTag_humanize));
  p.cadenceOn = v(kTag_cadence_on) > 0.5;
  p.cadencePattern = int(v(kTag_cadence_pattern));
  p.cadenceLevel = float(v(kTag_groove_level));
  const bool was = mConductor.cadenceActive();
  mConductor.setParams(p);
  mConductor.cadenceButtonChanged(was);
}

void PlayerDevice::push(int frame, int note, int vel) {
  if (mOutCount < kMaxOut) mOut[mOutCount++] = {std::min(kBatch - 1, std::max(0, frame)), note, vel};
}

void PlayerDevice::allGeneratedNotesOff() {
  for (int n = 0; n < 128; ++n)
    if (mRemaining[n] >= 0) { push(0, n, 0); mRemaining[n] = -1; }
}

void PlayerDevice::renderBatch(const TJBox_PropertyDiff diffs[], TJBox_UInt32 count) {
  if (mFirst) { resolveRefs(); readParams(); mFirst = false; }
  mOutCount = 0;

  const bool bypassed = JBox_GetBoolean(JBox_LoadMOMProperty(JBox_MakePropertyRef(mEnv, "player_bypassed")));
  const bool playing = JBox_GetBoolean(JBox_LoadMOMPropertyByTag(mTransport, kJBox_TransportPlaying));
  const double tempo = JBox_GetNumber(JBox_LoadMOMPropertyByTag(mTransport, kJBox_TransportTempo));
  const double ppq = JBox_GetNumber(JBox_LoadMOMPropertyByTag(mTransport, kJBox_TransportPlayPos)) / kPPQResolution;
  const int beatsPerBar = int(JBox_GetNumber(JBox_LoadMOMPropertyByTag(mTransport, kJBox_TransportTimeSignatureNumerator)));
  mConductor.setTransport(playing, ppq, tempo, beatsPerBar);

  const TJBox_Float64 reset = JBox_GetNumber(JBox_LoadMOMPropertyByTag(mTransport, kJBox_TransportRequestResetAudio));
  if (reset != mResetCounter) { mResetCounter = reset; mConductor.reset(); allGeneratedNotesOff(); }

  // 1) Notes coming in from the track: C3 = fill, C#3 = groove (held), the rest pass through.
  bool paramsChanged = false, fillPressed = false;
  float fillStrength = 0.8f;
  for (TJBox_UInt32 i = 0; i < count; ++i) {
    const TJBox_PropertyDiff& d = diffs[i];
    if (d.fPropertyRef.fObject == mNotes) {
      const TJBox_NoteEvent e = JBox_AsNoteEvent(d);
      if (e.fNoteNumber == br::kNoteFill) {
        if (e.fVelocity > 0) { fillPressed = true; fillStrength = e.fVelocity / 127.0f; }
      } else if (e.fNoteNumber == br::kNoteCadence) {
        mConductor.setCadenceHeld(e.fVelocity > 0);
      } else if (!bypassed) {
        push(e.fAtFrameIndex, e.fNoteNumber, e.fVelocity);     // pass through to the drums
      }
    } else if (d.fPropertyRef.fObject == mProps) {
      paramsChanged = true;
      if (d.fPropertyTag == kTag_fill_button && JBox_GetNumber(d.fCurrentValue) > 0.5) fillPressed = true;
    }
  }
  if (paramsChanged) readParams();
  if (fillPressed && !mConductor.fillActive()) mConductor.triggerFill(fillStrength);

  // 2) Notes this Player started earlier that end in this batch.
  for (int n = 0; n < 128; ++n) {
    if (mRemaining[n] < 0) continue;
    if (mRemaining[n] < kBatch) { push(mRemaining[n], n, 0); mRemaining[n] = -1; }
    else mRemaining[n] -= kBatch;
  }

  // 3) New fill / groove hits.
  const int nStrikes = mConductor.advance(kBatch, mSampleRate, mStrikes);
  if (bypassed) {
    if (!mWasBypassed) allGeneratedNotesOff();     // bypassing must never leave notes hanging
  } else {
    for (int i = 0; i < nStrikes; ++i) {
      const int note = br::noteForInst(mStrikes[i].inst);
      if (note < 0) continue;
      const int vel = std::max(1, std::min(127, int(std::lround(mStrikes[i].vel * 127.0f))));
      const int frame = mStrikes[i].offset;
      if (mRemaining[note] >= 0) push(frame, note, 0);          // retrigger: end the old note first
      push(frame, note, vel);
      const float len = mStrikes[i].inst == br::kSnareBuzz ? kBuzzSeconds : kNoteSeconds;
      mRemaining[note] = frame + int(len * mSampleRate) - kBatch;   // samples left after this batch
      if (mRemaining[note] < 0) { push(std::min(kBatch - 1, frame + int(len * mSampleRate)), note, 0); mRemaining[note] = -1; }
    }
  }
  mWasBypassed = bypassed;

  // 4) Send everything in time order (note-offs before note-ons on the same frame).
  std::stable_sort(mOut, mOut + mOutCount, [](const OutEv& a, const OutEv& b) {
    if (a.frame != b.frame) return a.frame < b.frame;
    return (a.vel == 0) && (b.vel != 0);
  });
  for (int i = 0; i < mOutCount; ++i) {
    TJBox_NoteEvent e;
    e.fNoteNumber = TJBox_UInt8(mOut[i].note);
    e.fVelocity = TJBox_UInt8(mOut[i].vel);
    e.fAtFrameIndex = TJBox_UInt16(mOut[i].frame);
    JBox_OutputNoteEvent(e);
  }

  // 5) Panel feedback.
  const float t = float(mConductor.tempo());
  if (t != mLastTempo) { mLastTempo = t; JBox_StoreMOMProperty(mTempoRef, JBox_MakeNumber(std::min(999.0f, t) / 999.0f)); }
  const int band = mConductor.tempoBand();
  if (band != mLastBand) { mLastBand = band; JBox_StoreMOMProperty(mBandRef, JBox_MakeNumber(band)); }
  const int fill = mConductor.fillActive() ? 1 : 0;
  if (fill != mLastFill) { mLastFill = fill; JBox_StoreMOMProperty(mFillActiveRef, JBox_MakeNumber(fill)); }
  const int cad = mConductor.cadenceActive() ? 1 : 0;
  if (cad != mLastCadence) { mLastCadence = cad; JBox_StoreMOMProperty(mCadenceActiveRef, JBox_MakeNumber(cad)); }
}

} // namespace michigandrumline_player
