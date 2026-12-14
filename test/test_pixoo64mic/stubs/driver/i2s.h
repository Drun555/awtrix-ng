#pragma once

#include <cstddef>

using esp_err_t = int;
using i2s_mode_t = int;
constexpr int ESP_OK = 0, I2S_NUM_0 = 0, I2S_MODE_MASTER = 1, I2S_MODE_RX = 2,
              I2S_BITS_PER_SAMPLE_32BIT = 32, I2S_CHANNEL_FMT_ONLY_LEFT = 1,
              I2S_CHANNEL_FMT_ONLY_RIGHT = 2, I2S_COMM_FORMAT_STAND_I2S = 1,
              ESP_INTR_FLAG_LEVEL1 = 1, I2S_PIN_NO_CHANGE = -1;
struct i2s_config_t {
  int mode, sample_rate, bits_per_sample, channel_format, communication_format;
  int intr_alloc_flags, dma_buf_count, dma_buf_len;
  bool use_apll;
};
struct i2s_pin_config_t { int mck_io_num, data_out_num, bck_io_num, ws_io_num, data_in_num; };
int i2s_driver_install(int, const i2s_config_t*, int, void*);
int i2s_set_pin(int, const i2s_pin_config_t*);
int i2s_read(int, void*, std::size_t, std::size_t*, unsigned);
int i2s_driver_uninstall(int);
