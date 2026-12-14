#include "persistence/DeviceConfigRows.h"

namespace awtrix {
bool PlatformConfig::offers(std::string_view key) {
  if constexpr (panelConfigurable && gpioConfigurable) return true;
  for (const auto& row : configfields::kRows)
    if (key == row.key) return offers(row.need);
  return true;
}
}
