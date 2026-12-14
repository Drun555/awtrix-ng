#include "platform/linux/LinuxOptions.h"
#include "platform/linux/remote/RunnerOptions.h"
#include "../support.h"

#include <string>
#include <vector>

using namespace awtrix;

static void checkSize(int width, int height, bool allowed) {
  std::vector<std::string> args{"app", "--data", "data", "--width", std::to_string(width),
                                "--height", std::to_string(height), "--clock", "c0ffee",
                                "--key-file", "key", "--clock-url", "http://clock"};
  std::vector<char*> argv;
  for (auto& arg : args) argv.push_back(arg.data());
  LinuxOptions headless;
  remote::RunnerOptions runner;
  const int expected = allowed ? -1 : 2;
  test::check(parseLinuxOptions(7, argv.data(), headless) == expected, "headless display limits");
  test::check(remote::parseRunnerOptions(static_cast<int>(argv.size()), argv.data(), runner) == expected,
              "script runner display limits");
  if (allowed)
    test::check(headless.width == width && headless.height == height &&
                runner.width == width && runner.height == height, "both preserve the requested geometry");
}

int main() {
  checkSize(32, 8, true);
  checkSize(52, 16, true);
  checkSize(128, 32, true);
  checkSize(48, 56, true);
  checkSize(32, 64, true);
  checkSize(64, 64, true);
  checkSize(65, 64, false);
  checkSize(8, 65, false);
  checkSize(129, 8, false);
  checkSize(7, 8, false);
  return test::finish("display-options");
}
