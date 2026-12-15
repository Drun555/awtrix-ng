#ifdef AWTRIX_BOARD_PIXOO64

#include "platform/esp32/Pixoo64Microphone.h"

#include <array>
#include <new>
#include <driver/gpio.h>
#include <driver/i2s.h>
#include <esp_idf_version.h>

#include "platform/esp32/Pixoo64Board.h"
#include "core/audio/PcmAnalysis.h"
#include "core/audio/PitchDetector.h"
#include "system/Log.h"

namespace awtrix::pixoo64 {
namespace {

constexpr int kRate = 32000;
constexpr int kDmaFrames = 256;
constexpr int kDmaCount = 5;  // Four completed blocks fit in the driver's receive queue.
constexpr int kQueueMs = (kDmaCount - 1) * kDmaFrames * 1000 / kRate;
constexpr int kIdleMs = 500;
constexpr int kRetryMs = 1000;
constexpr gpio_num_t kEnable = static_cast<gpio_num_t>(kMicEnablePin);

}

struct Microphone::Capture {
  // On the REV1-2, speech at listening distance peaked around -61 dBFS
  // per band. Map -69..-18 dBFS to 0..255 without amplifying the PCM.
  audio::PcmAnalysis cache{audio::SpectrumAnalyzer::Scaling::FixedWide};
  audio::PitchDetector detector;
  std::array<int32_t, audio::kFftSize> words;
  std::array<int16_t, audio::kFftSize> pcm;
  size_t filled = 0;
  int64_t polledAt = -1, windowAt = -1;
  bool statsDone = false, pitchDone = false;
  float hz = 0.f;
};

Microphone::Microphone() = default;
Microphone::~Microphone() { stop(); }

bool Microphone::start() {
  std::unique_ptr<Capture> capture(new (std::nothrow) Capture);
  if (!capture) {
    logf("pixoo: no microphone window memory");
    return false;
  }
  i2s_config_t config{};
  config.mode = static_cast<i2s_mode_t>(I2S_MODE_MASTER | I2S_MODE_RX);
  config.sample_rate = kRate;
  config.bits_per_sample = I2S_BITS_PER_SAMPLE_32BIT;
#if ESP_IDF_VERSION_MAJOR == 4 && ESP_IDF_VERSION_MINOR == 4
  // IDF 4.4's classic ESP32 mono RX swaps the labels. The panel drives physical left.
  config.channel_format = I2S_CHANNEL_FMT_ONLY_RIGHT;
#else
  config.channel_format = I2S_CHANNEL_FMT_ONLY_LEFT;
#endif
  config.communication_format = I2S_COMM_FORMAT_STAND_I2S;
  config.intr_alloc_flags = ESP_INTR_FLAG_LEVEL1;
  config.dma_buf_count = kDmaCount;
  config.dma_buf_len = kDmaFrames;
  config.use_apll = true;
  gpio_set_level(kEnable, 1);
  gpio_set_direction(kEnable, GPIO_MODE_OUTPUT);
  gpio_set_direction(static_cast<gpio_num_t>(kMicDataInPin), GPIO_MODE_INPUT);
  esp_err_t error = i2s_driver_install(I2S_NUM_0, &config, 0, nullptr);
  if (error != ESP_OK) {
    gpio_set_level(kEnable, 0);
    logf("pixoo: I2S microphone install failed (%d)", error);
    return false;
  }
  capture_ = std::move(capture);
  i2s_pin_config_t pins{};
  pins.mck_io_num = pins.data_out_num = I2S_PIN_NO_CHANGE;
  pins.bck_io_num = kMicBclkPin;
  pins.ws_io_num = kMicWordSelectPin;
  pins.data_in_num = kMicDataInPin;
  error = i2s_set_pin(I2S_NUM_0, &pins);
  if (error == ESP_OK) return true;
  logf("pixoo: I2S microphone pins failed (%d)", error);
  stop();
  return false;
}

void Microphone::stop() {
  if (!capture_) return;
  i2s_driver_uninstall(I2S_NUM_0);
  gpio_set_direction(static_cast<gpio_num_t>(kMicBclkPin), GPIO_MODE_INPUT);
  gpio_set_direction(static_cast<gpio_num_t>(kMicWordSelectPin), GPIO_MODE_INPUT);
  gpio_set_level(kEnable, 0);
  capture_.reset();
}

void Microphone::request(int64_t nowMs, bool onScreen) {
  if (!onScreen) return;
  if (nowMs < lastDemand_) retryAt_ = 0;
  lastDemand_ = nowMs;
  if (!capture_ && nowMs >= retryAt_ && !start()) retryAt_ = nowMs + kRetryMs;
}

bool Microphone::analysis(int64_t nowMs, bool onScreen, audio::FrameStats& out) {
  request(nowMs, onScreen);
  out = {};
  if (!capture_ || capture_->windowAt < 0 || nowMs < capture_->windowAt ||
      nowMs - capture_->windowAt > kIdleMs) return false;
  Capture& c = *capture_;
  if (!c.statsDone) {
    if (!c.cache.submit({c.pcm.data(), audio::kFftSize, 1, kRate}, c.windowAt)) {
      logf("pixoo: microphone analysis failed");
      stop();
      retryAt_ = nowMs + kRetryMs;
      return false;
    }
    c.statsDone = true;
  }
  return c.cache.analysis(nowMs, out);
}

float Microphone::pitch(int64_t nowMs, bool onScreen) {
  request(nowMs, onScreen);
  if (!capture_ || capture_->windowAt < 0 || nowMs < capture_->windowAt ||
      nowMs - capture_->windowAt > 300) return 0.f;
  Capture& c = *capture_;
  if (!c.pitchDone) {
    // At 8 kHz the detector still covers 70–1600 Hz. Average four adjacent
    // input samples before decimation. Preserve the full-rate window for bands.
    constexpr int kDecimation = 4;
    std::array<int16_t, audio::kFftSize / kDecimation> averaged;
    for (size_t i = 0; i < averaged.size(); ++i) {
      const auto* group = &c.pcm[i * kDecimation];
      averaged[i] = static_cast<int16_t>((group[0] + group[1] + group[2] + group[3]) / kDecimation);
    }
    c.hz = c.detector.detect(averaged.data(), averaged.size(), kRate / kDecimation);
    c.pitchDone = true;
  }
  return c.hz;
}

void Microphone::tick(int64_t nowMs) {
  if (!capture_) return;
  if (nowMs < lastDemand_ || nowMs - lastDemand_ >= kIdleMs) {
    stop();
    return;
  }
  Capture& c = *capture_;
  // A slow frame may have overrun the DMA queue. Start a fresh FFT window
  // instead of joining discontinuous samples across that gap.
  if (c.polledAt >= 0 && nowMs - c.polledAt > kQueueMs) c.filled = 0;
  c.polledAt = nowMs;
  size_t bytes = 0;
  const size_t room = (c.words.size() - c.filled) * sizeof(int32_t);
  const esp_err_t error = i2s_read(I2S_NUM_0, c.words.data() + c.filled, room, &bytes, 0);
  if (error != ESP_OK || bytes > room || bytes % sizeof(int32_t)) {
    logf("pixoo: I2S microphone read failed (%d)", error);
    stop();
    retryAt_ = nowMs + kRetryMs;
    return;
  }
  c.filled += bytes / sizeof(int32_t);
  if (c.filled < c.words.size()) return;
  // REV1.1 capture has signed 24-bit values at the high end of each slot.
  // Keep the high 16 bits for the analyzer's full-scale PCM16 convention.
  for (size_t i = 0; i < c.words.size(); ++i)
    c.pcm[i] = static_cast<int16_t>(c.words[i] >> 16);
  c.filled = 0;
  c.windowAt = nowMs;
  c.statsDone = c.pitchDone = false;
}

}

#endif
