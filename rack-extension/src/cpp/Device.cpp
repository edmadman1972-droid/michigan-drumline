#include "Device.h"

#include <algorithm>
#include <cmath>

namespace michigandrumline {

namespace {
constexpr double kPPQResolution = 15360.0;   // Reason's play_pos units per quarter note

struct NoteEv { int frame; int note; int vel; };
}  // namespace

Device::Device(double sampleRate) {
  mEngine.init(static_cast<float>(sampleRate));
}

void Device::resolveRefs() {
  mProps = JBox_GetMotherboardObjectRef("/custom_properties");
  mNotes = JBox_GetMotherboardObjectRef("/note_states");
  mTransport = JBox_GetMotherboardObjectRef("/transport");
  mOutL = JBox_GetMotherboardObjectRef("/audio_outputs/outLeft");
  mOutR = JBox_GetMotherboardObjectRef("/audio_outputs/outRight");
  for (int i = 0; i < kNumParams; ++i) mParamRefs[i] = JBox_MakePropertyRef(mProps, kParamNames[i]);
  mTempoRef = JBox_MakePropertyRef(mProps, "tempo_display");
  mBandRef = JBox_MakePropertyRef(mProps, "tempo_band");
  mFillActiveRef = JBox_MakePropertyRef(mProps, "fill_active");
  mCadenceActiveRef = JBox_MakePropertyRef(mProps, "cadence_active");
  for (int i = 0; i < br::kNumFactorySlots; ++i) {
    char key[16] = "factory_000";                    // factory_000 .. factory_NNN
    key[8] = char('0' + i / 100); key[9] = char('0' + (i / 10) % 10); key[10] = char('0' + i % 10);
    mFactoryRefs[i] = JBox_MakePropertyRef(mProps, key);
  }
  char path[32];
  for (int i = 0; i < kNumSounds; ++i) {
    // "/user_samples/<i>"
    int n = 0; const char* pre = "/user_samples/";
    while (pre[n]) { path[n] = pre[n]; ++n; }
    if (i >= 10) path[n++] = char('0' + i / 10);
    path[n++] = char('0' + i % 10);
    path[n] = 0;
    mSamples[i] = JBox_GetMotherboardObjectRef(path);
  }
}

double Device::num(int i) const { return JBox_GetNumber(JBox_LoadMOMProperty(mParamRefs[i])); }

void Device::readParams() {
  // Index into kParamNames == tag - 1 (tags are assigned in order by the generator).
  auto v = [this](int tag) { return num(tag - 1); };
  br::EngineParams& p = mParams;
  p.master = float(v(kTag_master));
  p.sectionLevel[br::kSecBass] = float(v(kTag_sec_bass));
  p.sectionLevel[br::kSecSnare] = float(v(kTag_sec_snare));
  p.sectionLevel[br::kSecTenor] = float(v(kTag_sec_tenor));
  p.sectionLevel[br::kSecCymbal] = float(v(kTag_sec_cymbal));
  p.tuneSemis = float(v(kTag_tune) - 12.0);
  p.tension = float(v(kTag_tension));
  p.humanize = float(v(kTag_humanize));
  p.velSens = float(v(kTag_vel_sens));
  p.recorded = v(kTag_kit_source) < 0.5;
  p.velCurve = float(v(kTag_vel_curve) * 2.0 - 1.0);

  static const int kLengths[4] = {1, 2, 4, 8};
  p.fill.style = int(v(kTag_fill_style));
  p.fill.lengthBeats = kLengths[std::min(3, std::max(0, int(v(kTag_fill_length))))];
  p.fill.timing = int(v(kTag_fill_timing));
  p.fill.intensity = float(v(kTag_fill_intensity));
  p.fill.accent = float(v(kTag_fill_accent));
  p.fill.hitOnOne = v(kTag_fill_hit) > 0.5;

  p.cadenceOn = v(kTag_cadence_on) > 0.5;
  p.cadencePattern = int(v(kTag_cadence_pattern));
  p.players[br::kSecBass] = 1 + int(v(kTag_players_bass));
  p.players[br::kSecSnare] = 1 + int(v(kTag_players_snare));
  p.players[br::kSecTenor] = 1 + int(v(kTag_players_tenor));
  p.players[br::kSecCymbal] = 1 + int(v(kTag_players_cym));
  p.tightness = float(v(kTag_tightness));

  p.reverb.enabled = v(kTag_rev_on) > 0.5;
  p.reverb.freeze = v(kTag_rev_freeze) > 0.5;
  p.reverb.mix = float(v(kTag_rev_mix));
  p.reverb.size = float(v(kTag_rev_size));
  p.reverb.decay = float(0.2 * std::pow(60.0, v(kTag_rev_decay)));
  p.reverb.tone = float(v(kTag_rev_tone));
  p.reverb.predelayMs = float(v(kTag_rev_predelay) * 250.0);
  p.reverb.lowCutHz = float(20.0 * std::pow(40.0, v(kTag_rev_lowcut)));

  // Per-sound controls: three properties per sound, in sound order, after the globals.
  const int first = kTag_bass1_on;
  for (int s = 0; s < kNumSounds; ++s) {
    p.soundOn[s] = v(first + s * 3) > 0.5;
    p.soundLevel[s] = float(v(first + s * 3 + 1));
    p.useSample[s] = v(first + s * 3 + 2) > 0.5;
  }
  mEngine.setParams(p);
}

void Device::readSample(void* ctx, int slot, int64_t start, int64_t end, float* out) {
  Device* self = static_cast<Device*>(ctx);
  TJBox_Value item = JBox_LoadMOMPropertyByTag(self->mSamples[slot], kJBox_UserSampleItem);
  TJBox_SampleMetaData md = JBox_GetSampleMetaData(item);
  const int ch = int(md.fSpec.fChannels);
  const int64_t resident = md.fResidentFrameCount;
  const int64_t e = std::min<int64_t>(end, resident);
  if (md.fStatus == 2 && e > start) {
    JBox_GetSampleData(item, TJBox_AudioFramePos(start), TJBox_AudioFramePos(e), out);
    out += (e - start) * ch;
  }
  // Anything not resident (should not happen once loaded) reads as silence.
  for (int64_t i = std::max(start, e); i < end; ++i)
    for (int c = 0; c < ch; ++c) *out++ = 0.0f;
}

void Device::readFactory(void* ctx, int slot, int64_t start, int64_t end, float* out) {
  Device* self = static_cast<Device*>(ctx);
  TJBox_Value v = JBox_LoadMOMProperty(self->mFactoryRefs[slot]);
  TJBox_SampleInfo info = JBox_GetSampleInfo(v);
  const int ch = int(info.fChannels);
  const int64_t e = std::min<int64_t>(end, info.fResidentFrameCount);
  if (e > start) {
    JBox_GetSampleData(v, TJBox_AudioFramePos(start), TJBox_AudioFramePos(e), out);
    out += (e - start) * ch;
  }
  for (int64_t i = std::max(start, e); i < end; ++i)
    for (int c = 0; c < ch; ++c) *out++ = 0.0f;
}

// A factory recording is usable once Reason has loaded all of it.
void Device::refreshFactory(int i) {
  TJBox_SampleInfo info = JBox_GetSampleInfo(JBox_LoadMOMProperty(mFactoryRefs[i]));
  br::SampleSlot slot;
  slot.loaded = info.fFrameCount > 0 && info.fResidentFrameCount >= info.fFrameCount &&
                (info.fChannels == 1 || info.fChannels == 2);
  slot.channels = int(info.fChannels);
  slot.sampleRate = info.fSampleRate > 0 ? double(info.fSampleRate) : 44100.0;
  slot.frames = info.fFrameCount;
  slot.read = &Device::readFactory;
  slot.ctx = this;
  slot.slotIndex = i;
  if (slot.loaded != mFactoryReady[i]) { mEngine.setFactorySample(i, slot); mFactoryReady[i] = slot.loaded; }
}

void Device::refreshSample(int i) {
  TJBox_Value item = JBox_LoadMOMPropertyByTag(mSamples[i], kJBox_UserSampleItem);
  TJBox_SampleMetaData md = JBox_GetSampleMetaData(item);
  br::SampleSlot slot;
  // 0 = empty/missing, 1 = loading, 2 = resident (only then may we read it).
  mSampleLoading[i] = md.fStatus == 1;
  slot.loaded = md.fStatus == 2 && md.fSpec.fFrameCount > 0 &&
                md.fResidentFrameCount >= md.fSpec.fFrameCount &&
                (md.fSpec.fChannels == 1 || md.fSpec.fChannels == 2);
  slot.channels = int(md.fSpec.fChannels);
  slot.sampleRate = md.fSpec.fSampleRate > 0 ? double(md.fSpec.fSampleRate) : 44100.0;
  slot.frames = md.fSpec.fFrameCount;
  slot.read = &Device::readSample;
  slot.ctx = this;
  slot.slotIndex = i;
  const br::SampleSlot& cur = mEngine.sample(i);
  if (cur.loaded != slot.loaded || cur.frames != slot.frames || cur.channels != slot.channels ||
      cur.sampleRate != slot.sampleRate)
    mEngine.setSample(i, slot);
}

void Device::writeOut(TJBox_ObjectRef out, const float* src) {
  if (!JBox_GetBoolean(JBox_LoadMOMPropertyByTag(out, kJBox_AudioOutputConnected))) return;
  TJBox_Value buf = JBox_LoadMOMPropertyByTag(out, kJBox_AudioOutputBuffer);
  JBox_SetDSPBufferData(buf, 0, kBatch, src);
}

void Device::renderBatch(const TJBox_PropertyDiff diffs[], TJBox_UInt32 count) {
  if (mFirst) {
    resolveRefs();
    readParams();
    for (int i = 0; i < kNumSounds; ++i) refreshSample(i);
    for (int i = 0; i < br::kNumFactorySlots; ++i) refreshFactory(i);
    mFirst = false;
  }

  // Transport: tempo, position, play state. Reason tells us the exact song tempo.
  const bool playing = JBox_GetBoolean(JBox_LoadMOMPropertyByTag(mTransport, kJBox_TransportPlaying));
  const double tempo = JBox_GetNumber(JBox_LoadMOMPropertyByTag(mTransport, kJBox_TransportTempo));
  const double ppq = JBox_GetNumber(JBox_LoadMOMPropertyByTag(mTransport, kJBox_TransportPlayPos)) / kPPQResolution;
  const int beatsPerBar = int(JBox_GetNumber(JBox_LoadMOMPropertyByTag(mTransport, kJBox_TransportTimeSignatureNumerator)));
  mEngine.setTransport(playing, ppq, tempo, beatsPerBar);

  const TJBox_Float64 reset = JBox_GetNumber(JBox_LoadMOMPropertyByTag(mTransport, kJBox_TransportRequestResetAudio));
  if (reset != mResetCounter) { mResetCounter = reset; mEngine.reset(); }

  // Property changes and notes.
  NoteEv notes[64]; int nNotes = 0;
  bool paramsChanged = false, fillPressed = false;
  for (TJBox_UInt32 i = 0; i < count; ++i) {
    const TJBox_PropertyDiff& d = diffs[i];
    if (d.fPropertyRef.fObject == mNotes) {
      TJBox_NoteEvent e = JBox_AsNoteEvent(d);
      if (nNotes < 64) notes[nNotes++] = {int(e.fAtFrameIndex), int(e.fNoteNumber), int(e.fVelocity)};
    } else if (d.fPropertyRef.fObject == mProps && d.fPropertyTag >= 1000 &&
               d.fPropertyTag < TJBox_Tag(1000 + br::kNumFactorySlots)) {
      refreshFactory(int(d.fPropertyTag) - 1000);       // a factory recording (re)loaded
    } else if (d.fPropertyRef.fObject == mProps) {
      paramsChanged = true;
      if (d.fPropertyTag == kTag_fill_button && JBox_GetNumber(d.fCurrentValue) > 0.5) fillPressed = true;
    } else {
      for (int s = 0; s < kNumSounds; ++s)
        if (d.fPropertyRef.fObject == mSamples[s]) refreshSample(s);
    }
  }
  for (int s = 0; s < kNumSounds; ++s) if (mSampleLoading[s]) refreshSample(s);   // finished loading?
  if (++mFactoryPoll >= 64) {                     // recordings still streaming in? check now and then
    mFactoryPoll = 0;
    for (int i = 0; i < br::kNumFactorySlots; ++i) if (!mFactoryReady[i]) refreshFactory(i);
  }
  if (paramsChanged) readParams();
  if (fillPressed && !mEngine.fillActive()) mEngine.triggerFill();

  // Render, splitting the batch at each note's frame for sample-accurate timing.
  std::sort(notes, notes + nNotes, [](const NoteEv& a, const NoteEv& b) { return a.frame < b.frame; });
  int pos = 0;
  for (int i = 0; i <= nNotes; ++i) {
    const int until = (i < nNotes) ? std::min(kBatch, std::max(0, notes[i].frame)) : kBatch;
    if (until > pos) { mEngine.render(mL + pos, mR + pos, until - pos); pos = until; }
    if (i < nNotes) {
      if (notes[i].vel > 0) mEngine.noteOn(notes[i].note, notes[i].vel);
      else mEngine.noteOff(notes[i].note);
    }
  }
  writeOut(mOutL, mL);
  writeOut(mOutR, mR);

  // Show the detected tempo and chosen fill style on the panel.
  const float t = float(mEngine.tempo());
  if (t != mLastTempo) { mLastTempo = t; JBox_StoreMOMProperty(mTempoRef, JBox_MakeNumber(std::min(999.0f, t) / 999.0f)); }
  const int band = mEngine.tempoBand();
  if (band != mLastBand) { mLastBand = band; JBox_StoreMOMProperty(mBandRef, JBox_MakeNumber(band)); }
  const int fill = mEngine.fillActive() ? 1 : 0;
  if (fill != mLastFill) { mLastFill = fill; JBox_StoreMOMProperty(mFillActiveRef, JBox_MakeNumber(fill)); }
  const int cad = mEngine.cadenceActive() ? 1 : 0;
  if (cad != mLastCadence) { mLastCadence = cad; JBox_StoreMOMProperty(mCadenceActiveRef, JBox_MakeNumber(cad)); }
}

} // namespace michigandrumline
