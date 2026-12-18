#include "FakeJukebox.h"
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include "../FactoryLoader.h"

namespace fake {
static Host gHost;
static Host* gCur = &gHost;
Host& host() { return *gCur; }
void use(Host& h) { gCur = &h; }
int Host::obj(const std::string& p) {
  auto it = objects.find(p);
  if (it != objects.end()) return it->second;
  int id = int(objects.size()) + 1; objects[p] = id; return id;
}
static TJBox_Value num(double v) { TJBox_Value x{}; x.fSecret[0] = 1; std::memcpy(x.fSecret + 8, &v, 8); return x; }
static double val(const TJBox_Value& x) { double v; std::memcpy(&v, x.fSecret + 8, 8); return v; }
static TJBox_PropertyRef ref(int o, const char* k) { TJBox_PropertyRef r{}; r.fObject = o; std::strncpy(r.fKey, k, kJBox_MaxPropertyNameLen); return r; }
TJBox_PropertyDiff Host::propDiff(const std::string& path, const std::string& key, double v, TJBox_Tag tag) {
  set(path, key, v);
  TJBox_PropertyDiff d{}; d.fPropertyRef = ref(obj(path), key.c_str()); d.fCurrentValue = num(v); d.fPropertyTag = tag; return d;
}
TJBox_PropertyDiff Host::noteDiff(int note, int vel, int frame) {
  TJBox_PropertyDiff d{}; d.fPropertyRef = ref(obj("/note_states"), "n"); d.fPropertyTag = TJBox_Tag(note);
  d.fCurrentValue = num(vel); d.fAtFrameIndex = TJBox_UInt16(frame); return d;
}
static std::string tagKey(TJBox_Tag t) {
  switch (t) {
    case kJBox_TransportPlaying: return "playing";
    case kJBox_TransportPlayPos: return "play_pos";
    case kJBox_TransportTempo: return "tempo";
    case kJBox_TransportTimeSignatureNumerator: return "time_signature_numerator";
    case kJBox_TransportRequestResetAudio: return "request_reset_audio";
    case kJBox_AudioOutputConnected: return "connected";
    case kJBox_AudioOutputBuffer: return "buffer";
    case kJBox_UserSampleItem: return "item";
    default: std::fprintf(stderr, "fake host: unknown tag %u\n", t); std::abort();
  }
}
}  // namespace fake

using namespace fake;
extern "C" {
TJBox_ObjectRef JBox_GetMotherboardObjectRef(const TJBox_ObjectName p) { return host().obj(p); }
TJBox_PropertyRef JBox_MakePropertyRef(TJBox_ObjectRef o, const TJBox_PropertyKey k) { return fake::ref(o, k); }
TJBox_Value JBox_LoadMOMProperty(TJBox_PropertyRef r) {
  // factory_NNN sample properties: Reason loads these from the device's Private folder.
  if (std::strncmp(r.fKey, "factory_", 8) == 0) {
    static bool loaded = false;
    if (!loaded) { loaded = true; for (int i = 0; i < br::kNumFactorySlots; ++i) { int rate; factory_test::loadWav(std::string(MD_DIR "/Private/Samples/") + br::kFactoryFiles[i], factory_test::store()[i], rate); } }
    TJBox_Value v{}; v.fSecret[0] = 5; int idx = std::atoi(r.fKey + 8); std::memcpy(v.fSecret + 4, &idx, 4); return v;
  }
  auto it = host().values.find({r.fObject, r.fKey});
  if (it == host().values.end()) { std::fprintf(stderr, "fake host: read of unknown property '%s'\n", r.fKey); std::abort(); }
  return fake::num(it->second);
}
TJBox_Value JBox_LoadMOMPropertyByTag(TJBox_ObjectRef o, TJBox_Tag t) {
  TJBox_Value v = fake::num(host().values[{o, fake::tagKey(t)}]);
  if (t == kJBox_AudioOutputBuffer) { double d = o; std::memcpy(v.fSecret + 8, &d, 8); v.fSecret[0] = 3; }
  if (t == kJBox_UserSampleItem) v.fSecret[0] = 4;
  return v;
}
TJBox_Float64 JBox_GetNumber(TJBox_Value v) { return fake::val(v); }
TJBox_Bool JBox_GetBoolean(TJBox_Value v) { return fake::val(v) != 0.0; }
TJBox_Value JBox_MakeNumber(TJBox_Float64 d) { return fake::num(d); }
void JBox_StoreMOMProperty(TJBox_PropertyRef r, TJBox_Value v) { host().values[{r.fObject, r.fKey}] = fake::val(v); }
TJBox_NoteEvent JBox_AsNoteEvent(const TJBox_PropertyDiff& d) {
  TJBox_NoteEvent e{}; e.fNoteNumber = TJBox_UInt8(d.fPropertyTag); e.fVelocity = TJBox_UInt8(fake::val(d.fCurrentValue));
  e.fAtFrameIndex = d.fAtFrameIndex; return e;
}
void JBox_OutputNoteEvent(TJBox_NoteEvent e) { host().notesOut.push_back(e); }
void JBox_SetDSPBufferData(TJBox_Value v, TJBox_AudioFramePos s, TJBox_AudioFramePos e, const TJBox_AudioSample a[]) {
  auto& b = host().audioOut[int(fake::val(v))]; b.assign(64, 0.0f);
  for (int i = s; i < e; ++i) b[i] = a[i - s];
}
TJBox_SampleMetaData JBox_GetSampleMetaData(TJBox_Value) { TJBox_SampleMetaData m{}; m.fStatus = 0; return m; }
TJBox_SampleInfo JBox_GetSampleInfo(TJBox_Value v) {
  TJBox_SampleInfo i{};
  if (v.fSecret[0] == 5) { int idx; std::memcpy(&idx, v.fSecret + 4, 4); const auto& d = factory_test::store()[idx];
    i.fFrameCount = TJBox_Int64(d.size()); i.fResidentFrameCount = i.fFrameCount; i.fChannels = 1; i.fSampleRate = 44100; }
  return i;
}
void JBox_GetSampleData(TJBox_Value v, TJBox_AudioFramePos s, TJBox_AudioFramePos e, TJBox_AudioSample o[]) {
  if (v.fSecret[0] != 5) return;
  int idx; std::memcpy(&idx, v.fSecret + 4, 4); const auto& d = factory_test::store()[idx];
  for (int k = s; k < e; ++k) *o++ = k < int(d.size()) ? d[k] : 0.0f;
}
}
