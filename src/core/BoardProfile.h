#pragma once

#include "core/SocProfile.h"
#include "core/render/DisplayProfile.h"
#include "core/render/PanelColorOrder.h"

namespace awtrix {

inline constexpr int kMatrixWidthMin = 32;
inline constexpr int kMatrixWidthMax = 128;

// Compiled wiring and defaults. A fixed panel always uses one physical module.
struct BoardProfile {
  DisplayLimits display{kMatrixWidthMin, kMatrixWidthMax, 8, 8, kMatrixWidthMax * 8};
  PanelColorOrder colorOrder = PanelColorOrder::Grb;
  bool serpentine = true;
  bool panelConfigurable = true;
  bool gpioConfigurable = true;
  const pins::SocProfile& (*pinProfile)() = pins::defaultProfile;
};

}
