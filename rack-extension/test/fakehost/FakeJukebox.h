// A tiny stand-in for Reason: implements only the Jukebox calls the two devices use,
// so their C++ glue (parameters, notes, transport, MIDI out, audio out) can be tested
// without Reason. It does not run the Lua files - use Recon or re-mock for that.
#pragma once
#include "Jukebox.h"
#include <map>
#include <string>
#include <vector>

namespace fake {
struct Host {
  std::map<std::string, int> objects;                    // path -> object ref
  std::map<std::pair<int, std::string>, double> values;  // (object, key) -> value
  std::vector<TJBox_NoteEvent> notesOut;                  // from JBox_OutputNoteEvent
  std::map<int, std::vector<float>> audioOut;             // output object -> last 64 samples
  int obj(const std::string& path);
  void set(const std::string& path, const std::string& key, double v) { values[{obj(path), key}] = v; }
  double get(const std::string& path, const std::string& key) { return values[{obj(path), key}]; }
  TJBox_PropertyDiff propDiff(const std::string& path, const std::string& key, double v, TJBox_Tag tag);
  TJBox_PropertyDiff noteDiff(int note, int vel, int frame);
};
Host& host();
void use(Host& h);   // switch which device's motherboard the calls go to
}
