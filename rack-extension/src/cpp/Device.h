// Michigan Drumline - HBCU drumline Rack Extension
// Connects the SDK-independent engine (src/dsp) to Reason's motherboard.
#pragma once

#include "Jukebox.h"
#include "Params.h"
#include "Engine.h"

namespace michigandrumline {

class Device {
public:
  explicit Device(double sampleRate);
  void renderBatch(const TJBox_PropertyDiff iPropertyDiffs[], TJBox_UInt32 iDiffCount);

private:
  static constexpr int kBatch = 64;

  void resolveRefs();
  void readParams();
  void refreshSample(int i);
  void writeOut(TJBox_ObjectRef out, const float* src);
  double num(int paramIndex) const;

  static void readSample(void* ctx, int slot, int64_t start, int64_t end, float* out);
  static void readFactory(void* ctx, int slot, int64_t start, int64_t end, float* out);
  void refreshFactory(int i);

  bool mFirst = true;
  TJBox_ObjectRef mProps = 0, mNotes = 0, mTransport = 0, mOutL = 0, mOutR = 0;
  TJBox_ObjectRef mSamples[kNumSounds] = {};
  TJBox_PropertyRef mParamRefs[kNumParams];
  TJBox_PropertyRef mTempoRef{}, mBandRef{}, mFillActiveRef{}, mCadenceActiveRef{};
  TJBox_Float64 mResetCounter = 0.0;
  bool mSampleLoading[kNumSounds] = {};
  TJBox_PropertyRef mFactoryRefs[br::kNumFactorySlots];
  bool mFactoryReady[br::kNumFactorySlots] = {};
  int mFactoryPoll = 0;
  float mLastTempo = -1.0f; int mLastBand = -1; int mLastFill = -1; int mLastCadence = -1;
  br::EngineParams mParams;
  br::Engine mEngine;    // large (voices carry sample buffers): Device is heap-allocated
  float mL[kBatch], mR[kBatch];
};

} // namespace michigandrumline
