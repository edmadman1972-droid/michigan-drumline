// End-to-end test in a Reason emulator: loads info.lua, motherboard_def.lua and
// realtime_controller.lua, creates the device, plays notes, presses Fill, loads a
// user sample, switches sounds off, and writes a bounce to emulator_bounce.wav.
#include <re/mock/re-mock.h>
#include "Device.h"
#include <cmath>
#include <cstdio>

using namespace re::mock;

static double rms(const MockAudioDevice::StereoBuffer& b) {
  double e = 0; for (size_t i = 0; i < b.fLeft.size(); ++i) e += b.fLeft[i] * b.fLeft[i] + b.fRight[i] * b.fRight[i];
  return std::sqrt(e / (2.0 * b.fLeft.size()));
}

static int fails = 0;
static void check(bool ok, const char* what) { std::printf("[%s] %s\n", ok ? "ok" : "FAIL", what); if (!ok) ++fails; }

int main() {
  auto c = DeviceConfig<michigandrumline::Device>::fromJBoxExport(MICHIGANDRUMLINE_DIR).disable_trace();
  InstrumentTester<michigandrumline::Device> t(c, 48000);
  t.wireMainOut("outLeft", "outRight");
  t.nextBatch();   // creates the device and runs the first batch
  check(true, "Lua files load and the device is created");

  using NE = MockDevice::NoteEvents;
  auto play = [&](int note, int vel, int batches) {
    double total = 0; total += rms(t.nextBatch(NE{}.noteOn(note, vel)));
    for (int i = 1; i < batches; ++i) total += rms(t.nextBatch(NE{}));
    t.nextBatch(NE{}.noteOff(note));
    for (int i = 0; i < 200; ++i) t.nextBatch(NE{});   // let it ring out
    return total / batches;
  };

  t.device().setBool("/custom_properties/rev_on", false);   // (number props: use setNum)
  t.nextBatch();
  double soft = play(42, 25, 60), hard = play(42, 127, 60);
  check(hard > 1e-3, "snare (F#1) makes sound");
  check(hard > soft * 2.5, "harder velocity is louder");

  // Switch the snare off
  t.device().setNum("/custom_properties/snare_on", 0); t.nextBatch();
  check(play(42, 127, 60) < 1e-6, "snare switched off is silent");
  check(play(48, 127, 60) > 1e-3, "tenor 2 still plays");
  t.device().setNum("/custom_properties/snare_on", 1); t.nextBatch();

  // Tempo shown on the panel and band chosen from it
  t.transportTempo(78); t.nextBatch();
  double shown = t.device().getNum("/custom_properties/tempo_display") * 999.0;
  check(std::fabs(shown - 78.0) < 0.5, "panel shows the song tempo (78 BPM)");
  check(t.device().getNum<int>("/custom_properties/tempo_band") == 0, "78 BPM -> SLOW fill style");
  t.transportTempo(170); t.nextBatch();
  check(t.device().getNum<int>("/custom_properties/tempo_band") == 2, "170 BPM -> FAST fill style");

  // Fill button with transport stopped: plays right away
  t.transportTempo(120);
  t.device().setNum("/custom_properties/fill_button", 1); t.nextBatch();
  t.device().setNum("/custom_properties/fill_button", 0);
  double fillEnergy = 0; bool sawActive = false;
  for (int i = 0; i < 750 * 3; ++i) {
    fillEnergy += rms(t.nextBatch(NE{}));
    if (t.device().getNum<int>("/custom_properties/fill_active") == 1) sawActive = true;
  }
  check(fillEnergy > 1.0, "Fill button plays a fill");
  check(sawActive, "FILL PLAYING light turns on");

  // User sample dropped on the snare
  t.device().setNum("/custom_properties/rev_on", 0);
  t.device().loadUserSampleAsync(5, TEST_DIR "/test_snare.wav");
  for (int i = 0; i < 5; ++i) t.nextBatch();
  double withSample = play(42, 127, 60);
  check(withSample > 1e-3, "dropped sample plays on the snare key");
  t.device().setNum("/custom_properties/snare_smp", 0); t.nextBatch();
  double builtin = play(42, 127, 60);
  check(std::fabs(builtin - hard) / hard < 0.25, "Sample button off -> built-in snare again");

  // Bounce: 2 bars at 120 BPM with the transport running and a fill
  t.device().setNum("/custom_properties/snare_smp", 1);
  t.device().setNum("/custom_properties/rev_on", 1);
  t.transportTempo(120);
  auto timeline = t.newTimeline()
    .note(36, sequencer::Duration(0, 1, 0, 0), 120)
    .event([&t]() { t.device().setNum("/custom_properties/fill_button", 1); })
    .after(sequencer::Duration(0, 0, 1, 0))
    .event([&t]() { t.device().setNum("/custom_properties/fill_button", 0); });
  auto bounce = t.bounce(time::Duration{6000}, timeline);
  t.saveSample(*bounce, resource::File{TEST_DIR "/emulator_bounce.wav"});
  double peak = 0; for (float v : bounce->fData) peak = std::max(peak, double(std::fabs(v)));
  check(peak > 0.05 && peak <= 1.0, "bounce has audio and does not clip");

  std::printf("%s\n", fails ? "SOME CHECKS FAILED" : "all emulator checks passed");
  return fails;
}
