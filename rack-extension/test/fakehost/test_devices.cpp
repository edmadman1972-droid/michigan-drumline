// Runs both Reason-side devices against the fake host:
//   1. Player alone: groove + fill come out as balanced MIDI notes on the drum keys.
//   2. Player -> Drumline: the Player's notes drive the instrument (as in Reason) -> WAV.
//   3. Instrument alone: notes, Fill button, C#3 groove, panel feedback.
#include "FakeJukebox.h"
#include "Device.h"
#include "PlayerDevice.h"
#include <cmath>
#include <cstdio>
#include <fstream>
#include <regex>
#include <set>
#include <sstream>

static int fails = 0;
static void check(bool ok, const char* what) { std::printf("[%s] %s\n", ok ? "ok" : "FAIL", what); if (!ok) ++fails; }

// Load every custom property default from a generated motherboard_def.lua.
static void loadDefaults(fake::Host& h, const std::string& file) {
  std::ifstream f(file); std::stringstream ss; ss << f.rdbuf(); std::string s = ss.str();
  std::regex re(R"((\w+) = jbox\.number\{\s*property_tag = \d+,(?:\s*steps = \d+,)?\s*default = ([\d./ ]+),)");
  for (std::sregex_iterator it(s.begin(), s.end(), re), end; it != end; ++it) {
    std::string expr = (*it)[2]; double v;
    auto slash = expr.find('/');
    v = slash == std::string::npos ? std::stod(expr) : std::stod(expr.substr(0, slash)) / std::stod(expr.substr(slash + 1));
    h.set("/custom_properties", (*it)[1], v);
  }
}

static void transport(fake::Host& h, bool playing, double ppq, double bpm) {
  h.set("/transport", "playing", playing ? 1 : 0);
  h.set("/transport", "play_pos", ppq * 15360.0);
  h.set("/transport", "tempo", bpm);
  h.set("/transport", "time_signature_numerator", 4);
}

int main() {
  const double sr = 48000, bpm = 116;
  fake::Host P, I;   // Player's and Instrument's motherboards
  loadDefaults(P, MD_DIR "/player/motherboard_def.lua");
  loadDefaults(I, MD_DIR "/motherboard_def.lua");
  P.set("/environment", "player_bypassed", 0);
  for (auto* h : {&P, &I}) h->set("/transport", "request_reset_audio", 0);
  I.set("/audio_outputs/outLeft", "connected", 1); I.set("/audio_outputs/outRight", "connected", 1);

  fake::use(P); michigandrumline_player::PlayerDevice player(sr);
  fake::use(I); michigandrumline::Device drums(sr);

  // ---- 1 + 2: Player with the groove on, a fill pressed in bar 2, driving the drums ----
  std::vector<TJBox_PropertyDiff> pd;
  fake::use(P); pd.push_back(P.propDiff("/custom_properties", "cadence_on", 1, michigandrumline_player::kTag_cadence_on));
  std::vector<float> wav; std::set<int> notesSeen; int ons = 0, offs = 0, fillPress = -1;
  std::vector<int> onCount(128, 0);
  double ppq = 0;
  bool badKey = false;
  for (int b = 0; ppq < 24.0; ++b) {
    fake::use(P); transport(P, true, ppq, bpm);
    if (fillPress < 0 && ppq >= 5.0) { pd.push_back(P.propDiff("/custom_properties", "fill_button", 1, michigandrumline_player::kTag_fill_button)); fillPress = b; }
    else if (fillPress >= 0 && b == fillPress + 1) pd.push_back(P.propDiff("/custom_properties", "fill_button", 0, michigandrumline_player::kTag_fill_button));
    P.notesOut.clear();
    player.renderBatch(pd.data(), TJBox_UInt32(pd.size())); pd.clear();
    // Player's MIDI goes to the drums, exactly as Reason would route it.
    std::vector<TJBox_PropertyDiff> nd;
    for (auto& e : P.notesOut) {
      if (e.fVelocity > 0) { ++ons; ++onCount[e.fNoteNumber]; notesSeen.insert(e.fNoteNumber); } else { ++offs; --onCount[e.fNoteNumber]; }
      if (br::instForNote(e.fNoteNumber) < 0) badKey = true;
      nd.push_back(I.noteDiff(e.fNoteNumber, e.fVelocity, e.fAtFrameIndex));
    }
    fake::use(I); transport(I, true, ppq, bpm);
    drums.renderBatch(nd.data(), TJBox_UInt32(nd.size()));
    auto& L = I.audioOut[I.obj("/audio_outputs/outLeft")]; auto& R = I.audioOut[I.obj("/audio_outputs/outRight")];
    for (int i = 0; i < 64; ++i) { wav.push_back(L[i]); wav.push_back(R[i]); }
    ppq += 64 * bpm / 60.0 / sr;
  }
  // stop the groove and let notes finish
  fake::use(P); pd.push_back(P.propDiff("/custom_properties", "cadence_on", 0, michigandrumline_player::kTag_cadence_on));
  for (int b = 0; b < 200; ++b) {
    fake::use(P); transport(P, false, ppq, bpm); P.notesOut.clear();
    player.renderBatch(pd.data(), TJBox_UInt32(pd.size())); pd.clear();
    for (auto& e : P.notesOut) { if (e.fVelocity > 0) { ++ons; ++onCount[e.fNoteNumber]; } else { ++offs; --onCount[e.fNoteNumber]; } }
  }
  bool balanced = true; for (int c : onCount) if (c != 0) balanced = false;
  std::printf("     (Player sent %d note-ons on %zu different drum keys)\n", ons, notesSeen.size());
  check(ons > 100, "Player sends the groove and fill as MIDI notes");
  check(!badKey, "every note lands on a Michigan Drumline key");
  check(balanced && ons == offs, "every note-on gets a note-off (no hanging notes)");
  check(notesSeen.count(53) && notesSeen.count(36), "fill's hit-on-the-one (crash + basses) is in the MIDI");
  double peak = 0; for (float v : wav) peak = std::max(peak, double(std::fabs(v)));
  check(peak > 0.05 && peak < 1.0, "drums play the Player's notes (audio, no clipping)");

  // Bypass: no generated notes, nothing left hanging.
  fake::use(P); pd.push_back(P.propDiff("/custom_properties", "cadence_on", 1, michigandrumline_player::kTag_cadence_on));
  for (int b = 0; b < 300; ++b) { transport(P, true, ppq, bpm); player.renderBatch(pd.data(), TJBox_UInt32(pd.size())); pd.clear(); ppq += 64 * bpm / 60.0 / sr; }
  P.set("/environment", "player_bypassed", 1); P.notesOut.clear();
  int onsWhileBypassed = 0;
  for (int b = 0; b < 400; ++b) {
    transport(P, true, ppq, bpm); player.renderBatch(nullptr, 0); ppq += 64 * bpm / 60.0 / sr;
    for (auto& e : P.notesOut) if (e.fVelocity > 0) ++onsWhileBypassed;
  }
  check(onsWhileBypassed == 0, "bypassed Player sends no notes");

  // ---- 3: Instrument alone ----
  fake::use(I);
  auto energy = [&](int batches) {
    double e = 0;
    for (int b = 0; b < batches; ++b) {
      transport(I, false, 0, 120); drums.renderBatch(nullptr, 0);
      for (float v : I.audioOut[I.obj("/audio_outputs/outLeft")]) e += v * v;
    }
    return e;
  };
  energy(800);
  std::vector<TJBox_PropertyDiff> d{I.noteDiff(42, 120, 10)};
  transport(I, false, 0, 120); drums.renderBatch(d.data(), 1);
  check(energy(100) > 0.1, "instrument: F#1 plays the snare (recorded)");
  {   // the device reached the recordings through Reason's sample properties
    double synthE, recE;
    std::vector<TJBox_PropertyDiff> k{I.propDiff("/custom_properties", "kit_source", 1, michigandrumline::kTag_kit_source)};
    transport(I, false, 0, 120); drums.renderBatch(k.data(), 1); energy(800);
    k = {I.noteDiff(47, 120, 0)}; transport(I, false, 0, 120); drums.renderBatch(k.data(), 1);
    std::vector<float> a; for (int b = 0; b < 60; ++b) { transport(I, false, 0, 120); drums.renderBatch(nullptr, 0); for (float v : I.audioOut[I.obj("/audio_outputs/outLeft")]) a.push_back(v); }
    k = {I.propDiff("/custom_properties", "kit_source", 0, michigandrumline::kTag_kit_source)};
    transport(I, false, 0, 120); drums.renderBatch(k.data(), 1); energy(800);
    k = {I.noteDiff(47, 120, 0)}; transport(I, false, 0, 120); drums.renderBatch(k.data(), 1);
    std::vector<float> b2; for (int b = 0; b < 60; ++b) { transport(I, false, 0, 120); drums.renderBatch(nullptr, 0); for (float v : I.audioOut[I.obj("/audio_outputs/outLeft")]) b2.push_back(v); }
    synthE = 0; recE = 0; double diff = 0;
    for (size_t i = 0; i < a.size(); ++i) { synthE += a[i] * a[i]; recE += b2[i] * b2[i]; diff += (a[i] - b2[i]) * (a[i] - b2[i]); }
    check(recE > 1e-3 && diff > 0.1 * recE, "instrument: plays the factory recordings (and SYNTH switches away from them)");
  }
  energy(800);
  d = {I.propDiff("/custom_properties", "fill_button", 1, michigandrumline::kTag_fill_button)};
  transport(I, false, 0, 120); drums.renderBatch(d.data(), 1);
  bool led = I.get("/custom_properties", "fill_active") > 0.5;
  check(energy(1500) > 1.0, "instrument: Fill button plays a fill");
  check(led, "instrument: FILL PLAYING light comes on");
  check(std::fabs(I.get("/custom_properties", "tempo_display") * 999 - 120) < 0.5, "instrument: shows 120 BPM");
  energy(800);
  d = {I.noteDiff(61, 100, 0)};
  transport(I, false, 0, 120); drums.renderBatch(d.data(), 1);
  check(I.get("/custom_properties", "cadence_active") > 0.5, "instrument: holding C#3 lights CADENCE");
  check(energy(1500) > 1.0, "instrument: holding C#3 plays the groove");
  d = {I.noteDiff(61, 0, 0)};
  transport(I, false, 0, 120); drums.renderBatch(d.data(), 1);
  // After release nothing new starts: the level only falls (cymbals ring for seconds, like real ones).
  double w1 = energy(750), w2 = energy(750), w3 = energy(750);
  check(w2 < w1 && w3 < w2 * 0.8, "instrument: releasing C#3 stops the groove");

  // WAV of the Player driving the drums
  FILE* f = std::fopen(OUT_WAV, "wb");
  uint32_t n = uint32_t(wav.size()), bytes = n * 2, rate = uint32_t(sr), br_ = rate * 4, riff = 36 + bytes, fl = 16;
  uint16_t fmt = 1, ch = 2, al = 4, bits = 16;
  std::fwrite("RIFF", 1, 4, f); std::fwrite(&riff, 4, 1, f); std::fwrite("WAVEfmt ", 1, 8, f); std::fwrite(&fl, 4, 1, f);
  std::fwrite(&fmt, 2, 1, f); std::fwrite(&ch, 2, 1, f); std::fwrite(&rate, 4, 1, f); std::fwrite(&br_, 4, 1, f);
  std::fwrite(&al, 2, 1, f); std::fwrite(&bits, 2, 1, f); std::fwrite("data", 1, 4, f); std::fwrite(&bytes, 4, 1, f);
  for (float v : wav) { int16_t s = int16_t(std::lrint(std::max(-1.0f, std::min(1.0f, v)) * 32767)); std::fwrite(&s, 2, 1, f); }
  std::fclose(f);

  std::printf("%s\n", fails ? "SOME CHECKS FAILED" : "all device checks passed");
  return fails;
}
