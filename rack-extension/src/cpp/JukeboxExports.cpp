// The two entry points Reason calls.
#include "Device.h"
#include "Jukebox.h"

#include <cstring>

extern "C" {

void* JBox_Export_CreateNativeObject(const char iOperation[], const TJBox_Value iParams[], TJBox_UInt32 iCount) {
  if (std::strcmp(iOperation, "Instance") != 0) return nullptr;
  const double sampleRate = iCount >= 1 ? JBox_GetNumber(iParams[0]) : 44100.0;
  return new michigandrumline::Device(sampleRate);   // all memory is allocated here, never while rendering
}

void JBox_Export_RenderRealtime(void* iPrivateState, const TJBox_PropertyDiff iPropertyDiffs[], TJBox_UInt32 iDiffCount) {
  if (iPrivateState == nullptr) return;
  static_cast<michigandrumline::Device*>(iPrivateState)->renderBatch(iPropertyDiffs, iDiffCount);
}

} // extern "C"
