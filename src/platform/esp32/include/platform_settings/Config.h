#pragma once

#include <string_view>
#include "persistence/ConfigNeed.h"
#include "platform_settings/Board.h"

namespace awtrix {
namespace cfgrules { struct ConfigError; }
struct PlatformConfig {
#define PLATFORM_CONFIG(type, member, initial, key, secret, need) type member = initial;
#include "platform_settings/ConfigFields.inc"
#undef PLATFORM_CONFIG
  static constexpr bool validate(cfgrules::ConfigError&) { return true; }
  using Ignore = bool (*)(std::string_view, const void*);
  static constexpr bool panelConfigurable = kBoardProfile.panelConfigurable;
  static constexpr bool gpioConfigurable = kBoardProfile.gpioConfigurable;
  static constexpr bool offers(ConfigNeed need) {
    return need == ConfigNeed::None ||
           (need == ConfigNeed::Panel ? panelConfigurable : gpioConfigurable);
  }
  static bool offers(std::string_view key);
  static constexpr Ignore ignoredFields() {
    if constexpr (panelConfigurable && gpioConfigurable) return nullptr;
    return [](std::string_view key, const void*) { return !offers(key); };
  }
};
}
