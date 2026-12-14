#include "hal/Esp32Board.h"

#include <Arduino.h>

#include "persistence/DeviceConfig.h"
#include "system/Log.h"

namespace awtrix {

// A bad stored pin map or panel layout falls back to the board defaults rather than refusing to
// boot; the warning waits for begin() because the log is not up yet when the board is constructed.
Esp32Board::Esp32Board(const DeviceConfig& cfg) {
  std::string err;
  pins_ = cfg.pinSet();
  if (!pins::validate(pins_, err)) {
    pins_ = pins::activeProfile().defaults;
    pinsWereInvalid_ = true;
  }
  layout_ = cfg.matrixLayout();
  layoutWasInvalid_ = layout_.panelWidth != cfg.panelWidth || layout_.panels != cfg.panels;
  buzzer_.setPin(pins_.buzzer);
  dfplayer_.setPins(pins_.dfRx, pins_.dfTx);
  dfplayerWired_ = pins_.dfplayerEnabled && pins_.dfRx >= 0 && pins_.dfTx >= 0;
  // Boot gestures also work when there is too little memory to start the display.
  for (int pin : {pins_.btnLeft, pins_.btnSelect, pins_.btnRight}) {
    if (pin >= 0)
      pinMode(pin, pins::activeProfile().externallyPulledUpButtons.contains(pin) ? INPUT : INPUT_PULLUP);
  }
}

void Esp32Board::begin() {
  if (pinsWereInvalid_)
    logf("gpio: stored pin map invalid, using %s defaults", pins::activeProfile().label);
  if (layoutWasInvalid_)
    logf("matrix: stored panel layout invalid, using the %dx%d default", layout_.width(),
         layout_.height());
  // 120 is only the brightness until the runtime's first frame applies the real level.
  if (!renderer_.begin(pins_.matrix, layout_, 120))
    logf("matrix: no output memory");
  // Both: LEDC and the UART share nothing, so a DFPlayer costs no melodies.
  if (pins_.buzzer >= 0) buzzer_.begin();
  if (dfplayerWired_) dfplayer_.begin();
  sensors_.setPins(pins_.i2cSda, pins_.i2cScl);
  sensors_.begin();
}

int Esp32Board::readBatteryMillivolts() {
  return pins_.battery >= 0 ? static_cast<int>(analogReadMilliVolts(pins_.battery)) : -1;
}
int Esp32Board::readLdrRaw() { return pins_.ldr >= 0 ? analogRead(pins_.ldr) : 0; }

// The buttons close to ground. Their idle level comes from the board or the internal pull-up.
void Esp32Board::pollButtons(ButtonState& out) {
  out.left = pins_.btnLeft >= 0 && digitalRead(pins_.btnLeft) == LOW;
  out.select = pins_.btnSelect >= 0 && digitalRead(pins_.btnSelect) == LOW;
  out.right = pins_.btnRight >= 0 && digitalRead(pins_.btnRight) == LOW;
}

}
