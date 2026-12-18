// Test entry point for both targets: `pio test -e native` (main) and `pio test -e ttgo` (Arduino setup()).
// On the board the same pure-core suites run on the ESP32 itself (Xtensa, 32-bit long, its own libc).
#pragma once

#ifdef ARDUINO
#include <Arduino.h>
#define PET_TEST_MAIN                    \
  static int petRunTests();              \
  void setup() {                         \
    delay(2000); /* let the monitor attach */ \
    petRunTests();                       \
  }                                      \
  void loop() {}                         \
  static int petRunTests()
#else
#define PET_TEST_MAIN int main(int, char**)
#endif
