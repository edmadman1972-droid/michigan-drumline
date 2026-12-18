// Michigan Drumline Player - sends Michigan Drumline's fills and cadences out as MIDI notes,
// so Reason's "Send to Track" can print them to the sequencer for editing.
#pragma once

#include "Jukebox.h"
#include "PlayerParams.h"
#include "Groove.h"

namespace michigandrumline_player {

class PlayerDevice {
public:
  explicit PlayerDevice(double sampleRate);
  void renderBatch(const TJBox_PropertyDiff iPropertyDiffs[], TJBox_UInt32 iDiffCount);

private:
  static constexpr int kBatch = 64;
  static constexpr int kMaxOut = 512;

  struct OutEv { int frame; int note; int vel; };   // vel 0 = note off

  void resolveRefs();
  void readParams();
  void push(int frame, int note, int vel);
  void allGeneratedNotesOff();

  float mSampleRate;
  bool mFirst = true;
  TJBox_ObjectRef mProps = 0, mNotes = 0, mTransport = 0, mEnv = 0;
  TJBox_PropertyRef mParamRefs[kNumParams];
  TJBox_PropertyRef mTempoRef{}, mBandRef{}, mFillActiveRef{}, mCadenceActiveRef{};
  TJBox_Float64 mResetCounter = 0.0;

  br::Conductor mConductor;
  br::Strike mStrikes[br::Conductor::kMaxStrikes];
  OutEv mOut[kMaxOut];
  int mOutCount = 0;

  // Notes this Player started and has not yet ended: samples left until note-off (-1 = not playing).
  int mRemaining[128];
  bool mWasBypassed = false;
  float mLastTempo = -1.0f; int mLastBand = -1, mLastFill = -1, mLastCadence = -1;
};

} // namespace michigandrumline_player
