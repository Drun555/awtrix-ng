#include <unity.h>

#include "persistence/SystemConfigApply.h"

using namespace awtrix;

void setUp() {}
void tearDown() {}

static void panel_geometry_and_pins_are_fixed() {
  DeviceConfig cfg;
  TEST_ASSERT_FALSE(cfg.panelConfigurable);
  TEST_ASSERT_FALSE(cfg.gpioConfigurable);
  TEST_ASSERT_TRUE(kEspDisplayLimits.accepts(64, 64));
  TEST_ASSERT_FALSE(kEspDisplayLimits.accepts(32, 8));

  TEST_ASSERT_EQUAL_INT(64, espMatrixWidth(64, 1));
  TEST_ASSERT_EQUAL_INT(0, espMatrixWidth(32, 2));
  MatrixLayout changed;
  changed.panelWidth = 32;
  changed.panels = 2;
  changed.panelSerpentine = true;
  changed.panelColorOrder = PanelColorOrder::Grb;
  bool corrected = false;
  const auto fixed = sanitizeMatrixLayout(changed, &corrected);
  TEST_ASSERT_TRUE(corrected);
  TEST_ASSERT_EQUAL_INT(1, fixed.panels);
  TEST_ASSERT_EQUAL_INT(64, fixed.panelWidth);
  TEST_ASSERT_FALSE(fixed.panelSerpentine);
  TEST_ASSERT_TRUE(fixed.panelColorOrder == PanelColorOrder::Rgb);

  const MatrixLayout panel = cfg.matrixLayout();
  TEST_ASSERT_EQUAL_INT(64, panel.width());
  TEST_ASSERT_EQUAL_INT(64, panel.height());
  TEST_ASSERT_EQUAL_INT(64, panel.xyToIndex(0, 1));
  TEST_ASSERT_EQUAL_INT(4095, panel.xyToIndex(63, 63));

  std::string err;
  TEST_ASSERT_TRUE(cfg.validatePins(err));
  TEST_ASSERT_EQUAL_INT(-1, cfg.pinBtnLeft);
  TEST_ASSERT_EQUAL_INT(35, cfg.pinBtnSelect);
  TEST_ASSERT_EQUAL_INT(34, cfg.pinBtnRight);
  const auto& soc = pins::activeProfile();
  TEST_ASSERT_TRUE(soc.externallyPulledUpButtons.contains(cfg.pinBtnSelect));
  TEST_ASSERT_TRUE(soc.externallyPulledUpButtons.contains(cfg.pinBtnRight));
  TEST_ASSERT_TRUE(pins::isRtcWakePin(cfg.pinBtnSelect, soc));
  TEST_ASSERT_EQUAL_INT(23, cfg.pinBuzzer);
  TEST_ASSERT_EQUAL_INT(-1, cfg.pinI2cSda);
  for (int gpio : {5, 16, 17, 18, 19, 21, 25, 26, 33, 34, 35, 36}) {
    auto pins = cfg.pinSet();
    pins.btnLeft = gpio;
    TEST_ASSERT_FALSE(awtrix::pins::validate(pins, err));
  }
}

static void a_restore_cannot_replace_the_panel_or_drive_its_select_pin() {
  DeviceConfig cfg;
  constexpr auto patch = R"({"panelWidth":32,"pinBtnLeft":26,"pinBtnRight":-1,"pinBtnSelect":27,"panels":"old","mqttPort":1884})";
  int applied = -1;
  sysconfig::ApplyError err;
  TEST_ASSERT_TRUE(sysconfig::apply(cfg, api::JsonReader(patch), applied, err,
                                    sysconfig::Origin::Restore));
  TEST_ASSERT_EQUAL_INT(1, applied);
  TEST_ASSERT_EQUAL_INT(1884, cfg.mqttPort);
  TEST_ASSERT_EQUAL_INT(64, cfg.panelWidth);
  TEST_ASSERT_EQUAL_INT(1, cfg.panels);
  TEST_ASSERT_EQUAL_INT(-1, cfg.pinBtnLeft);
  TEST_ASSERT_EQUAL_INT(35, cfg.pinBtnSelect);
  TEST_ASSERT_EQUAL_INT(34, cfg.pinBtnRight);
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(panel_geometry_and_pins_are_fixed);
  RUN_TEST(a_restore_cannot_replace_the_panel_or_drive_its_select_pin);
  return UNITY_END();
}
