#pragma once

#include <memory>

#include "core/audio/AudioStats.h"

namespace awtrix::pixoo64 {

// All calls run on the AWTRIX loop. A hidden script can read a recent result,
// but only a visible script can start capture or extend its lifetime.
class Microphone {
 public:
  Microphone();
  ~Microphone();
  bool analysis(int64_t nowMs, bool onScreen, audio::FrameStats& out);
  float pitch(int64_t nowMs, bool onScreen);
  void tick(int64_t nowMs);

 private:
  void request(int64_t nowMs, bool onScreen);
  bool start();
  void stop();
  struct Capture;
  std::unique_ptr<Capture> capture_;
  int64_t lastDemand_ = -1;
  int64_t retryAt_ = 0;
};

}
