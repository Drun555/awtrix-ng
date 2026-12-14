#pragma once

#include "core/script/ScriptServices.h"

#if defined(AWTRIX_BOARD_PIXOO64)
#include "platform/esp32/Pixoo64Microphone.h"

namespace awtrix::boardmic {
inline constexpr bool available = true;
inline pixoo64::Microphone input;

inline void connect(script::ScriptServices& services) {
  services.audioStats = [](int64_t now, bool onScreen, audio::FrameStats& out) {
    return input.analysis(now, onScreen, out);
  };
  services.musicPitch = [](int64_t now, bool onScreen) { return input.pitch(now, onScreen); };
}

inline void tick(int64_t now) { input.tick(now); }
}
#else
namespace awtrix::boardmic {
inline constexpr bool available = false;
inline void connect(script::ScriptServices&) {}
inline void tick(int64_t) {}
}
#endif
