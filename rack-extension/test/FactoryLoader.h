// Test helper: loads Private/Samples/*.wav (16-bit mono) into memory and connects them to an
// Engine, the way Reason's sample loading does inside the real device.
#pragma once
#include "Engine.h"
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace factory_test {
inline std::vector<std::vector<float>>& store() { static std::vector<std::vector<float>> s(br::kNumFactorySlots); return s; }
inline void readMem(void*, int slot, int64_t start, int64_t end, float* out) {
  const auto& d = store()[slot];
  for (int64_t i = start; i < end; ++i) *out++ = (i < int64_t(d.size())) ? d[i] : 0.0f;
}
inline bool loadWav(const std::string& path, std::vector<float>& out, int& rate) {
  FILE* f = std::fopen(path.c_str(), "rb"); if (!f) return false;
  std::vector<unsigned char> b; unsigned char buf[65536]; size_t n;
  while ((n = std::fread(buf, 1, sizeof buf, f)) > 0) b.insert(b.end(), buf, buf + n);
  std::fclose(f);
  size_t p = 12; int ch = 1, bits = 16; rate = 44100;
  while (p + 8 <= b.size()) {
    uint32_t len; std::memcpy(&len, &b[p + 4], 4);
    if (!std::memcmp(&b[p], "fmt ", 4)) { uint16_t c, bp; std::memcpy(&c, &b[p + 10], 2); std::memcpy(&rate, &b[p + 12], 4); std::memcpy(&bp, &b[p + 22], 2); ch = c; bits = bp; }
    if (!std::memcmp(&b[p], "data", 4)) {
      size_t frames = len / (ch * bits / 8); out.resize(frames);
      for (size_t i = 0; i < frames; ++i) { int16_t s; std::memcpy(&s, &b[p + 8 + i * ch * 2], 2); out[i] = s / 32768.0f; }
      return bits == 16 && ch == 1;
    }
    p += 8 + len + (len & 1);
  }
  return false;
}
// Returns how many recordings were connected.
inline int connect(br::Engine& e, const std::string& dir) {
  int ok = 0;
  for (int i = 0; i < br::kNumFactorySlots; ++i) {
    int rate; if (!loadWav(dir + "/" + br::kFactoryFiles[i], store()[i], rate)) continue;
    br::SampleSlot s; s.loaded = true; s.channels = 1; s.sampleRate = rate; s.frames = int64_t(store()[i].size());
    s.read = readMem; s.ctx = nullptr; s.slotIndex = i;
    e.setFactorySample(i, s); ++ok;
  }
  return ok;
}
}
