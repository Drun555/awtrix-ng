#include <unity.h>

#include <algorithm>
#include <array>
#include <cmath>

#include "platform/esp32/Pixoo64Microphone.cpp"

namespace {
struct FakeI2s {
  std::array<int, 40> levels{}, modes{};
  int installs = 0, uninstalls = 0, reads = 0, windows = 0, gpioWrites = 0;
  bool rejectInstall = false, rejectPins = false, rejectRead = false;
  size_t available = 0;
  int frequency = -1;
  int sampleIndex = 0;
  double amplitude = 0.125;
} hw;
}

int gpio_set_level(gpio_num_t pin, int level) { ++hw.gpioWrites; hw.levels[pin] = level; return 0; }
int gpio_set_direction(gpio_num_t pin, int mode) { ++hw.gpioWrites; hw.modes[pin] = mode; return 0; }
int i2s_driver_install(int, const i2s_config_t* c, int, void*) {
  ++hw.installs;
  TEST_ASSERT_EQUAL_INT(1, hw.levels[21]);
  TEST_ASSERT_EQUAL_INT(32000, c->sample_rate);
  TEST_ASSERT_EQUAL_INT(I2S_MODE_MASTER | I2S_MODE_RX, c->mode);
  TEST_ASSERT_EQUAL_INT(I2S_BITS_PER_SAMPLE_32BIT, c->bits_per_sample);
  TEST_ASSERT_EQUAL_INT(I2S_CHANNEL_FMT_ONLY_RIGHT, c->channel_format);
  TEST_ASSERT_TRUE(c->use_apll);
  return hw.rejectInstall ? -1 : 0;
}
int i2s_set_pin(int, const i2s_pin_config_t* pins) {
  TEST_ASSERT_EQUAL_INT(18, pins->bck_io_num);
  TEST_ASSERT_EQUAL_INT(19, pins->ws_io_num);
  TEST_ASSERT_EQUAL_INT(5, pins->data_in_num);
  TEST_ASSERT_EQUAL_INT(-1, pins->mck_io_num);
  TEST_ASSERT_EQUAL_INT(-1, pins->data_out_num);
  return hw.rejectPins ? -1 : 0;
}
int i2s_driver_uninstall(int) { ++hw.uninstalls; return 0; }
int i2s_read(int, void* dst, size_t room, size_t* bytes, unsigned wait) {
  ++hw.reads;
  TEST_ASSERT_EQUAL_UINT(0, wait);
  size_t count = std::min(hw.available, room / sizeof(int32_t));
  for (size_t i = 0; i < count; ++i) {
    const auto index = hw.sampleIndex++;
    const double sample = hw.frequency < 0 ? (index % 32 < 16 ? 1.0 : -1.0) :
        std::sin(6.28318530718 * hw.frequency * index / 32000.0);
    static_cast<int32_t*>(dst)[i] = static_cast<int32_t>(sample * hw.amplitude * 2147483648.0);
  }
  hw.available -= count;
  *bytes = count * sizeof(int32_t);
  if (*bytes == room) ++hw.windows;
  return hw.rejectRead ? -1 : 0;
}
namespace awtrix { void logf(const char*, ...) {} }

void setUp() { hw = {}; }
void tearDown() {}

static void test_only_visible_demand_starts_capture_and_idle_releases_it() {
  awtrix::pixoo64::Microphone mic;
  awtrix::audio::FrameStats stats;
  mic.tick(0);
  TEST_ASSERT_FALSE(mic.analysis(10, false, stats));
  TEST_ASSERT_EQUAL_INT(0, hw.installs);
  TEST_ASSERT_EQUAL_INT(0, hw.reads);
  TEST_ASSERT_EQUAL_INT(0, hw.levels[21]);
  TEST_ASSERT_EQUAL_INT(0, hw.gpioWrites);
  TEST_ASSERT_FALSE(mic.analysis(10, true, stats));
  TEST_ASSERT_EQUAL_INT(GPIO_MODE_INPUT, hw.modes[5]);
  mic.tick(11); // Empty RX queue.
  hw.available = 512;
  mic.tick(27);
  TEST_ASSERT_FALSE(mic.analysis(28, false, stats));
  hw.available = 512;
  mic.tick(43);
  TEST_ASSERT_TRUE(mic.analysis(43, false, stats));
  // +/- 1/8 full scale is -18 dBFS and sits at the top of the mic's fixed scale.
  TEST_ASSERT_EQUAL_UINT8(255, stats.level);
  TEST_ASSERT_EQUAL_INT(1, hw.installs);
  TEST_ASSERT_EQUAL_INT(0, hw.uninstalls);
  mic.tick(510);
  TEST_ASSERT_EQUAL_INT(1, hw.uninstalls);
  TEST_ASSERT_EQUAL_INT(0, hw.levels[21]);
  TEST_ASSERT_EQUAL_INT(GPIO_MODE_INPUT, hw.modes[18]);
  TEST_ASSERT_EQUAL_INT(GPIO_MODE_INPUT, hw.modes[19]);
  TEST_ASSERT_FALSE(mic.analysis(520, false, stats));
  TEST_ASSERT_FALSE(mic.analysis(525, true, stats));
  TEST_ASSERT_EQUAL_INT(2, hw.installs);
}

static void test_quiet_voice_band_survives_but_room_floor_stays_dark() {
  for (int db : {-79, -70, -64, -54, -36}) {
    hw = {};
    hw.frequency = 1000;
    hw.amplitude = std::sqrt(2.0) * std::pow(10.0, db / 20.0);
    awtrix::pixoo64::Microphone mic;
    awtrix::audio::FrameStats stats;
    TEST_ASSERT_FALSE(mic.analysis(0, true, stats));
    hw.available = 1024;
    mic.tick(32);
    TEST_ASSERT_TRUE(mic.analysis(32, true, stats));
    const auto strongest = *std::max_element(std::begin(stats.bands), std::end(stats.bands));
    TEST_ASSERT_INT_WITHIN(1, std::max(0, (db + 69) * 5), stats.level);
    if (db < -69) TEST_ASSERT_EQUAL_UINT8(0, strongest);
    else TEST_ASSERT_GREATER_THAN_UINT8(0, strongest);
  }
}

static void test_failures_power_down_and_only_release_an_owned_port() {
  awtrix::pixoo64::Microphone mic;
  awtrix::audio::FrameStats stats;
  hw.rejectInstall = true;
  TEST_ASSERT_FALSE(mic.analysis(0, true, stats));
  TEST_ASSERT_EQUAL_INT(0, hw.levels[21]);
  TEST_ASSERT_EQUAL_INT(0, hw.uninstalls);
  TEST_ASSERT_FALSE(mic.analysis(100, true, stats));
  TEST_ASSERT_EQUAL_INT(1, hw.installs);
  hw.rejectInstall = false;
  hw.rejectPins = true;
  TEST_ASSERT_FALSE(mic.analysis(1000, true, stats));
  TEST_ASSERT_EQUAL_INT(0, hw.levels[21]);
  TEST_ASSERT_EQUAL_INT(1, hw.uninstalls);
  hw.rejectPins = false;
  TEST_ASSERT_FALSE(mic.analysis(2000, true, stats));
  hw.rejectRead = true;
  mic.tick(2001);
  TEST_ASSERT_EQUAL_INT(0, hw.levels[21]);
  TEST_ASSERT_EQUAL_INT(2, hw.uninstalls);
  TEST_ASSERT_FALSE(mic.analysis(2002, true, stats));
  TEST_ASSERT_EQUAL_INT(3, hw.installs);
}

// Emulate the IDF queue: one 256-word block arrives every 8 ms; when it
// overflows, the driver discards the oldest completed block.
static void check_render_cadence(int fps) {
  hw = {};
  awtrix::pixoo64::Microphone mic;
  awtrix::audio::FrameStats stats;
  int blocks = 0;
  TEST_ASSERT_FALSE(mic.analysis(0, true, stats));
  for (int frame = 1; frame <= fps; ++frame) {
    const int now = frame * 1000 / fps;
    const int blocksReady = now / 8;
    hw.available = std::min<size_t>(1024, hw.available + 256 * (blocksReady - blocks));
    blocks = blocksReady;
    mic.tick(now);
    if (now >= 34) TEST_ASSERT_TRUE(mic.analysis(now, true, stats));
  }
  TEST_ASSERT_INT_WITHIN(1, 30, hw.windows);
  TEST_ASSERT_EQUAL_INT(1, hw.installs);
}
static void test_keeps_delivering_windows_at_30_and_60_fps() {
  check_render_cadence(30);
  check_render_cadence(60);
}

static void test_pitch_only_listens_on_demand_and_returns_fresh_mono_pitch() {
  awtrix::pixoo64::Microphone mic;
  TEST_ASSERT_EQUAL_FLOAT(0.f, mic.pitch(0, false));
  TEST_ASSERT_EQUAL_INT(0, hw.gpioWrites);
  TEST_ASSERT_EQUAL_FLOAT(0.f, mic.pitch(0, true));
  hw.frequency = 440;
  hw.available = 1024;
  mic.tick(32);
  TEST_ASSERT_FLOAT_WITHIN(2.f, 440.f, mic.pitch(32, true));
  TEST_ASSERT_FLOAT_WITHIN(2.f, 440.f, mic.pitch(33, false));
  TEST_ASSERT_EQUAL_INT(1, hw.reads);
  TEST_ASSERT_EQUAL_FLOAT(0.f, mic.pitch(333, false)); // Expired even before the lease ends.
  hw.frequency = 0;
  hw.available = 1024;
  mic.tick(350);
  TEST_ASSERT_EQUAL_FLOAT(0.f, mic.pitch(350, true));
  mic.tick(850);
  TEST_ASSERT_EQUAL_INT(0, hw.levels[21]);
  TEST_ASSERT_EQUAL_FLOAT(0.f, mic.pitch(851, false));
  TEST_ASSERT_EQUAL_INT(1, hw.installs);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_only_visible_demand_starts_capture_and_idle_releases_it);
  RUN_TEST(test_quiet_voice_band_survives_but_room_floor_stays_dark);
  RUN_TEST(test_failures_power_down_and_only_release_an_owned_port);
  RUN_TEST(test_keeps_delivering_windows_at_30_and_60_fps);
  RUN_TEST(test_pitch_only_listens_on_demand_and_returns_fresh_mono_pitch);
  return UNITY_END();
}
