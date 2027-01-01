#pragma once

#include "core/BoardProfile.h"

namespace awtrix::pixoo64 {

// Divoom Pixoo64-wifi MainBoard REV1-2, ESP32-WROVER-IE.
inline constexpr int kClockPin = 25;
inline constexpr int kDataPin = 33;
inline constexpr int kSelectPin = 26;
// Front buttons measured on the REV1.1 mainboard (ribbon pins 7 and 8).
inline constexpr int kPowerButtonPin = 35;
inline constexpr int kBrightnessButtonPin = 34;
// I2S microphone on the REV1.1 panel. DIN is an input to the ESP32.
inline constexpr int kMicBclkPin = 18;
inline constexpr int kMicWordSelectPin = 19;
inline constexpr int kMicDataInPin = 5;
inline constexpr int kMicEnablePin = 21;
// REV1.1 mainboards gate the 5 V LED rail through load switches: high = on. REV1-2 has no gate.
inline constexpr int kLedRailPin = 22;
// Passive buzzer BUZ1 on ribbon pin 1 of the REV1.1 panel, driven by LEDC channel 0.
inline constexpr int kBuzzerPin = 23;
inline constexpr int kPanelSide = 64;

}

namespace awtrix::pins {

inline const SocProfile& pixoo64Profile() {
  static constexpr ReservedRange reserved[] = {
      {6, 11, "the SPI flash"}, {16, 17, "WROVER PSRAM"},
      {pixoo64::kMicDataInPin, pixoo64::kMicDataInPin, "the microphone data input"},
      {pixoo64::kMicBclkPin, pixoo64::kMicBclkPin, "the microphone bit clock"},
      {pixoo64::kMicWordSelectPin, pixoo64::kMicWordSelectPin, "the microphone word select"},
      {pixoo64::kMicEnablePin, pixoo64::kMicEnablePin, "the microphone enable"},
      {pixoo64::kLedRailPin, pixoo64::kLedRailPin, "the LED power rail"},
      {pixoo64::kClockPin, pixoo64::kClockPin, "the display clock"},
      {pixoo64::kSelectPin, pixoo64::kSelectPin, "the display chip select"},
  };
  static constexpr int matrix[] = {pixoo64::kDataPin};
  static constexpr int buttons[] = {pixoo64::kPowerButtonPin, pixoo64::kBrightnessButtonPin};
  static const SocProfile profile = [] {
    SocProfile p = esp32Profile();
    p.label = "Divoom Pixoo 64";
    p.reserved = {reserved, detail::countOf(reserved)};
    p.matrix = {matrix, detail::countOf(matrix)};
    p.defaults = PinSet{pixoo64::kDataPin};
    p.defaults.btnSelect = pixoo64::kPowerButtonPin;
    p.defaults.btnRight = pixoo64::kBrightnessButtonPin;
    p.defaults.buzzer = pixoo64::kBuzzerPin;
    p.externallyPulledUpButtons = {buttons, detail::countOf(buttons)};
    return p;
  }();
  return profile;
}

}

namespace awtrix::pixoo64 {

inline constexpr BoardProfile kProfile = [] {
  BoardProfile board;
  board.display = {kPanelSide, kPanelSide, kPanelSide, kPanelSide, kPanelSide * kPanelSide};
  board.colorOrder = PanelColorOrder::Rgb;
  board.serpentine = false;
  board.panelConfigurable = false;
  board.gpioConfigurable = false;
  board.pinProfile = pins::pixoo64Profile;
  return board;
}();

}
