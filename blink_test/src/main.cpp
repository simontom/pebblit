// Only GPIO22 (green LED) is configured. No Serial, no display, no other pin.
#include <Arduino.h>

void setup() { pinMode(22, OUTPUT); }

void loop() {
  digitalWrite(22, HIGH);
  delay(500);
  digitalWrite(22, LOW);
  delay(500);
}
