#include <unity.h>
#include "../ScriptApplication.h"

#include <string>

#include "core/RuntimeState.h"
#include "core/apps/IApp.h"
#include "core/audio/AudioStats.h"
#include "core/render/Canvas.h"
#include "core/script/BerryVM.h"
#include "core/script/ScriptBindings.h"
#include "core/script/ScriptServices.h"

using namespace awtrix;

static script::ScriptServices g_svc;
static awtrix::test::ScriptApplication application;
static RuntimeState g_rt;
static std::string g_log;
static audio::FrameStats g_stats;
static bool g_fresh = true;
static int g_calls = 0;
static bool g_onScreen = false;

void setUp() {
  g_rt = RuntimeState{};
  g_log.clear();
  g_stats = audio::FrameStats{};
  g_fresh = true;
  g_calls = 0;
  g_onScreen = false;
  g_svc = script::ScriptServices{};
  application = {};
  g_svc.application = &application;
  g_svc.log = [](const std::string& s) { g_log += s; };
  g_svc.audioStats = [](int64_t, bool onScreen, audio::FrameStats& out) {
    ++g_calls;
    g_onScreen = onScreen;
    if (!g_fresh) return false;
    out = g_stats;
    return true;
  };
  script::setServices(&g_svc);
}
void tearDown() { script::setServices(nullptr); }

static void run(const char* body, int64_t nowMs = 0, Canvas* canvas = nullptr) {
  script::BerryVM vm;
  std::string err;
  TEST_ASSERT_TRUE_MESSAGE(script::installBindings(vm, err), err.c_str());
  const std::string src = std::string("def draw() ") + body + " end";
  TEST_ASSERT_TRUE_MESSAGE(vm.load(src.c_str()), vm.lastError().c_str());
  RenderCtx ctx;
  ctx.runtime = &g_rt;
  ctx.nowMs = nowMs;
  script::BindingScope s(canvas, &ctx, "T");
  TEST_ASSERT_TRUE_MESSAGE(vm.call("draw"), vm.lastError().c_str());
}

static bool logged(const char* needle) { return g_log.find(needle) != std::string::npos; }

static const char* kAll =
    "log(str(size(music.bands(4))) + '/' + str(music.bands(4)) + '/' + str(music.level()) + '/' + "
    "str(music.beat()) + '/' + str(music.playing()))";

static void test_without_a_service_everything_is_zero_never_nil() {
  g_svc.audioStats = nullptr;
  run(kAll);
  TEST_ASSERT_TRUE(logged("4/[0, 0, 0, 0]/0/false/false"));
}

static void test_n_is_clamped() {
  run("log(str(size(music.bands())) + '/' + str(size(music.bands(0))) + '/' + "
      "str(size(music.bands(99))) + '/' + str(size(music.bands(1))))");
  TEST_ASSERT_TRUE(logged("32/32/32/1"));
}

static void test_bands_merge_by_max_and_scale() {
  g_stats.bands[0] = 255;
  g_stats.bands[1] = 10;
  g_stats.bands[2] = 127;
  g_stats.bands[3] = 0;
  run("var b = music.bands(16, 8) log(str(b[0]) + '/' + str(b[1]) + '/' + "
      "str(music.bands(32)[2]) + '/' + str(music.bands(16)[1]))");
  TEST_ASSERT_TRUE(logged("8/4/127/127"));
}

static void test_stale_service_zeroes_everything() {
  g_stats.bands[0] = 200;
  g_stats.level = 200;
  g_stats.beat = true;
  g_fresh = false;
  run(kAll);
  TEST_ASSERT_TRUE(logged("4/[0, 0, 0, 0]/0/false/false"));
}

static void test_beat_level_and_active_pass_through() {
  g_stats.level = 200;
  g_stats.beat = true;
  g_rt.radioPlaying = true;
  run(kAll);
  TEST_ASSERT_TRUE(logged("4/[0, 0, 0, 0]/200/true/true"));
}

static void test_active_follows_any_other_sound_too() {
  application.audioPlayingFn = [] { return true; };
  run("log(str(music.playing()))");
  TEST_ASSERT_TRUE(logged("true"));
  TEST_ASSERT_EQUAL_INT(0, g_calls);
}

static void test_playback_query_does_not_start_microphone_analysis() {
  run("log(str(music.playing()))");
  TEST_ASSERT_TRUE(logged("false"));
  TEST_ASSERT_EQUAL_INT(0, g_calls);
}

static void test_one_fetch_per_frame() {
  run(kAll, 0);
  TEST_ASSERT_EQUAL_INT(1, g_calls);
  run(kAll, 24);
  TEST_ASSERT_EQUAL_INT(2, g_calls);
  run(kAll, 24);
  TEST_ASSERT_EQUAL_INT(2, g_calls);
}

static void test_only_a_drawing_app_is_on_screen() {
  Canvas c(32, 8);
  run("music.level()", 0, &c);
  TEST_ASSERT_EQUAL_INT(1, g_calls);
  TEST_ASSERT_TRUE(g_onScreen);
  run("music.level()", 24);
  TEST_ASSERT_EQUAL_INT(2, g_calls);
  TEST_ASSERT_FALSE(g_onScreen);
}

static void test_background_poll_then_draw_keeps_listening_and_shares_one_snapshot() {
  Canvas canvas(32, 8);
  for (int64_t now : {0, 24, 48}) {
    g_stats.level = 9;
    g_stats.beat = true;
    const int before = g_calls;
    g_log.clear();
    run("log(str(music.level()))", now);
    TEST_ASSERT_EQUAL_INT(before + 1, g_calls);
    TEST_ASSERT_FALSE(g_onScreen);
    TEST_ASSERT_TRUE(logged("9"));

    // A second read from the ring may have new levels and has consumed the first beat.
    g_stats.level = 87;
    g_stats.beat = false;
    g_log.clear();
    run("log(str(music.level()) + '/' + str(music.beat()))", now, &canvas);
    TEST_ASSERT_TRUE(logged("9/true"));
    TEST_ASSERT_TRUE(g_onScreen);
    run("music.level()", now);
    run("music.beat()", now, &canvas);
    TEST_ASSERT_EQUAL_INT(before + 2, g_calls);
  }
}

static void test_beat_arriving_during_foreground_demand_survives_to_the_next_frame() {
  Canvas canvas(32, 8);
  run("music.level()", 0);
  g_stats.beat = true;
  run("log(str(music.beat()))", 0, &canvas);
  TEST_ASSERT_TRUE(logged("false"));
  g_stats.beat = false;
  g_log.clear();
  run("log(str(music.beat()))", 24, &canvas);
  TEST_ASSERT_TRUE(logged("true"));
  g_log.clear();
  run("log(str(music.beat()))", 48, &canvas);
  TEST_ASSERT_TRUE(logged("false"));

  run("music.level()", 72);
  g_stats.beat = true;
  run("music.level()", 72, &canvas);
  g_stats.beat = false;
  g_log.clear();
  run("log(str(music.beat()))", 2072, &canvas);
  TEST_ASSERT_TRUE(logged("false"));
}

static void test_station_and_title_follow_the_playing_station() {
  g_rt.radioPlaying = true;
  g_rt.radioStation = "SWR3";
  g_rt.radioTitle = "Kraftwerk - Das Model";
  run("log(music.station() + '|' + music.title())");
  TEST_ASSERT_TRUE(logged("SWR3|Kraftwerk - Das Model"));
}

static void test_station_and_title_are_empty_once_the_radio_stops() {
  g_rt.radioStation = "SWR3";
  g_rt.radioTitle = "Kraftwerk - Das Model";
  run("log('[' + music.station() + '|' + music.title() + ']')");
  TEST_ASSERT_TRUE(logged("[|]"));
}

static void test_bar_chart_takes_bands_directly() {
  g_stats.bands[0] = 255;
  g_stats.bands[1] = 255;
  Canvas c(32, 8);
  run("bar_chart(music.bands(16, 8), 0x00FF00, false)", 0, &c);
  TEST_ASSERT_EQUAL_HEX32(0x00FF00u, c.getPixel(0, 0));
  TEST_ASSERT_EQUAL_HEX32(0x00FF00u, c.getPixel(0, 7));
  TEST_ASSERT_EQUAL_HEX32(0u, c.getPixel(2, 7));
}

static void test_pitch_is_absent_without_a_provider() {
  script::BerryVM vm;
  std::string err;
  TEST_ASSERT_TRUE_MESSAGE(script::installBindings(vm, err), err.c_str());
  TEST_ASSERT_FALSE(vm.load("return music.pitch"));
  TEST_ASSERT_NOT_EQUAL(std::string::npos, vm.lastError().find("no member 'pitch'"));
}

static void test_pitch_only_requests_input_from_draw() {
  g_svc.musicPitch = [](int64_t now, bool onScreen) -> float {
    g_onScreen = onScreen;
    ++g_calls;
    return now == 123 ? 440.f : 0.f;
  };
  run("log(str(int(music.pitch())))", 122);
  TEST_ASSERT_TRUE(logged("0"));
  TEST_ASSERT_FALSE(g_onScreen);
  Canvas c(64, 64);
  run("log(str(int(music.pitch())))", 123, &c);
  TEST_ASSERT_TRUE(logged("440"));
  TEST_ASSERT_TRUE(g_onScreen);
  TEST_ASSERT_EQUAL_INT(2, g_calls);
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_without_a_service_everything_is_zero_never_nil);
  RUN_TEST(test_n_is_clamped);
  RUN_TEST(test_bands_merge_by_max_and_scale);
  RUN_TEST(test_stale_service_zeroes_everything);
  RUN_TEST(test_beat_level_and_active_pass_through);
  RUN_TEST(test_active_follows_any_other_sound_too);
  RUN_TEST(test_playback_query_does_not_start_microphone_analysis);
  RUN_TEST(test_one_fetch_per_frame);
  RUN_TEST(test_only_a_drawing_app_is_on_screen);
  RUN_TEST(test_background_poll_then_draw_keeps_listening_and_shares_one_snapshot);
  RUN_TEST(test_beat_arriving_during_foreground_demand_survives_to_the_next_frame);
  RUN_TEST(test_station_and_title_follow_the_playing_station);
  RUN_TEST(test_station_and_title_are_empty_once_the_radio_stops);
  RUN_TEST(test_bar_chart_takes_bands_directly);
  RUN_TEST(test_pitch_is_absent_without_a_provider);
  RUN_TEST(test_pitch_only_requests_input_from_draw);
  return UNITY_END();
}
