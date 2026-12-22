#ifdef AWTRIX_BOARD_PIXOO64

#include "media/MatrixRenderer.h"

#include <Arduino.h>
#include <Preferences.h>
#include <SPI.h>
#include <esp_heap_caps.h>
#include <esp_system.h>
#include <new>

#include "media/Pixoo64Packet.h"
#include "system/DisplayProbe.h"
#include "system/Log.h"

namespace awtrix {
namespace {

// The single SPI bus owns one DMA buffer for the lifetime of the firmware.
pixoo64::FramePacket* g_frame = nullptr;
int g_appliedPercent = -1;
constexpr uint32_t kSpiHz = 8000000;

void transmit(const uint8_t* bytes, std::size_t size) {
  SPI.beginTransaction(SPISettings(kSpiHz, MSBFIRST, SPI_MODE0));
  digitalWrite(pixoo64::kSelectPin, LOW);
  SPI.writeBytes(bytes, size);
  digitalWrite(pixoo64::kSelectPin, HIGH);
  SPI.endTransaction();
}

template <std::size_t N>
void sendCommand(uint8_t command, const uint8_t (&payload)[N]) {
  alignas(uint32_t) uint8_t bytes[pixoo64::kChunkBytes];
  pixoo64::packCommand(bytes, command, payload);
  transmit(bytes, sizeof(bytes));
}

// Inrush from an abrupt turn-on can sag 3V3 and reset the ESP32, so the gate is ramped by PWM.
// If the previous attempt never finished, or the last reset was a brownout, this boot leaves the
// panel dark: the web interface has to stay reachable for an update.
void enableLedRail() {
  constexpr int kChannel = 8;  // low-speed group; the Pixoo build drives no other LEDC output
  constexpr int kBits = 8;
  constexpr int kRampMs = 120;
  constexpr uint32_t kSettleMs = 250;
  constexpr const char* kPendingKey = "pending";

  Preferences prefs;
  const bool stored = prefs.begin("pixoorail", false);
  const bool unfinished = stored && prefs.getBool(kPendingKey, false);
  if (unfinished || esp_reset_reason() == ESP_RST_BROWNOUT) {
    if (unfinished) prefs.putBool(kPendingKey, false);
    pinMode(pixoo64::kLedRailPin, OUTPUT);
    digitalWrite(pixoo64::kLedRailPin, LOW);
    logf("pixoo: LED rail left off after a %s", unfinished ? "failed power-up" : "brownout");
    return;
  }
  if (stored) prefs.putBool(kPendingKey, true);

  bool ramped = ledcSetup(kChannel, 1000, kBits) != 0;
  if (ramped) {
    ledcWrite(kChannel, 0);
    ledcAttachPin(pixoo64::kLedRailPin, kChannel);
    for (int ms = 1; ms <= kRampMs; ++ms) {
      ledcWrite(kChannel, (ms << kBits) / kRampMs);
      delay(1);
    }
    // The output latch goes high before the pin returns to it, so the rail never drops.
    gpio_set_level(static_cast<gpio_num_t>(pixoo64::kLedRailPin), 1);
    ledcDetachPin(pixoo64::kLedRailPin);
  }
  pinMode(pixoo64::kLedRailPin, OUTPUT);
  digitalWrite(pixoo64::kLedRailPin, HIGH);
  delay(kSettleMs);
  if (stored) prefs.putBool(kPendingKey, false);
  logf("pixoo: LED rail on (GPIO%d%s)", pixoo64::kLedRailPin, ramped ? ", ramped" : "");
}

}

uint32_t MatrixRenderer::estimatedWireTimeUs(const MatrixLayout&) {
  return static_cast<uint32_t>(pixoo64::kFrameBytes * 8ULL * 1000000 / kSpiHz);
}

bool MatrixRenderer::begin(int /*pin*/, const MatrixLayout& layout, uint8_t brightness) {
  if (ready()) return true;
  if (layout.width() != pixoo64::kPanelSide || layout.height() != pixoo64::kPanelSide) {
    logf("pixoo: unexpected canvas dimensions %dx%d", layout.width(), layout.height());
    return false;
  }

  constexpr auto caps = MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL;
  void* memory = heap_caps_malloc(sizeof(pixoo64::FramePacket), caps);
  if (!memory) {
    logf("pixoo: SPI frame needs %u bytes, largest internal DMA block %u",
         static_cast<unsigned>(sizeof(pixoo64::FramePacket)),
         static_cast<unsigned>(heap_caps_get_largest_free_block(caps)));
    return false;
  }
  SPI.begin(pixoo64::kClockPin, -1, pixoo64::kDataPin, pixoo64::kSelectPin);
  if (!SPI.bus()) {
    heap_caps_free(memory);
    logf("pixoo: SPI initialization failed");
    return false;
  }
  pinMode(pixoo64::kSelectPin, OUTPUT);
  digitalWrite(pixoo64::kSelectPin, HIGH);
  g_frame = new (memory) pixoo64::FramePacket;
  layout_ = layout;
  ledsAllocated_ = layout_.ledCount();
  const uint8_t current[] = {75, 75, 75};
  sendCommand(0x22, current);
  setBrightness(brightness);
  transmit(g_frame->bytes, pixoo64::kFrameBytes);
  enableLedRail();
  return true;
}

void MatrixRenderer::setBrightness(uint8_t brightness) {
  const uint8_t percent = pixoo64::brightnessPercent(brightness);
  if (!ready() || g_appliedPercent == percent) return;
  const uint8_t light[] = {percent};
  sendCommand(0x01, light);
  g_appliedPercent = percent;
}

void MatrixRenderer::show(const Canvas& canvas) {
  if (!ready() || canvas.width() != pixoo64::kPanelSide || canvas.height() != pixoo64::kPanelSide)
    return;
  const uint32_t mappingStart = displayprobe::start();
  // Brightness lives in the LED board's LIGHT register. The grade keeps full
  // brightness and still applies the user's gamma, tint, saturation and balance.
  for (int y = 0; y < pixoo64::kPanelSide; ++y) {
    for (int x = 0; x < pixoo64::kPanelSide; ++x)
      g_frame->setPixel(x, y, grade_.applyPixel(canvas.getPixel(x, y)));
  }
  displayprobe::record(displayprobe::Phase::Mapping, mappingStart);
  const uint32_t outputStart = displayprobe::start();
  transmit(g_frame->bytes, pixoo64::kFrameBytes);
  displayprobe::record(displayprobe::Phase::Output, outputStart);
  displayprobe::presented();
}

}

#endif
