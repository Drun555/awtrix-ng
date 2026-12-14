#pragma once

#include <string>

#if !defined(AWTRIX_NATIVE)
#include <sdkconfig.h>
#endif

namespace awtrix {

struct UpdateImage {
  const char* name;
  bool requireMarker = false;
};

// The variant is a literal so the scanner can embed it directly after its marker prefix.
#if defined(AWTRIX_NATIVE)
constexpr UpdateImage kUpdateImage{""};
#elif defined(AWTRIX_BOARD_PIXOO64)
#define AWTRIX_IMAGE_VARIANT "pixoo64"
constexpr UpdateImage kUpdateImage{"firmware-awtrix-ng-pixoo64.bin", true};
#elif defined(AWTRIX_SOC_ESP32S3)
#if defined(CONFIG_SPIRAM_MODE_QUAD)
#define AWTRIX_IMAGE_VARIANT "esp32s3-psram-quad"
constexpr UpdateImage kUpdateImage{"firmware-awtrix-ng-s3-quad.bin"};
#else
#define AWTRIX_IMAGE_VARIANT "esp32s3-psram-octal"
constexpr UpdateImage kUpdateImage{"firmware-awtrix-ng-s3-octal.bin"};
#endif
#else
#define AWTRIX_IMAGE_VARIANT "esp32"
#if defined(AWTRIX_DISPLAY_MAX7219)
constexpr UpdateImage kUpdateImage{"firmware-awtrix-ng-mono.bin"};
#else
constexpr UpdateImage kUpdateImage{"firmware-awtrix-ng.bin"};
#endif
#endif
constexpr const char* kUpdateImageName = kUpdateImage.name;

// A friendlier name for the variant an image announces, for the message the upload is refused with.
inline const char* variantName(const std::string& variant) {
  if (variant == "pixoo64") return "Divoom Pixoo 64";
  if (variant == "esp32") return "ESP32";
  if (variant == "esp32s3-psram-octal") return "ESP32-S3 octal";
  if (variant == "esp32s3-psram-quad") return "ESP32-S3 quad";
  return "unknown board";
}

}
