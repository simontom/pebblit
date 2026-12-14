#include <Arduino.h>

// Safe output-capable GPIOs on LilyGO TTGO TS v1.4 (ESP32-D0WDQ6),
// excluding:
//   Display (ST7735):   GPIO 5 (SCLK), 9 (RST), 16 (CS), 17 (DC), 23 (MOSI)
//   microSD:            GPIO 2 (MISO), 13 (CS), 14 (SCK), 15 (MOSI)
//   Gyroscope (MPU9250):GPIO 18 (SCL), 19 (SDA)
//   USB-UART console:   GPIO 1 (TX0), 3 (RX0)
//   Internal SPI flash: GPIO 6, 7, 8, 9, 10, 11
//   Input-only pins:    GPIO 34 (BTN_MID), 35 (BTN_LEFT), 36, 37, 38, 39 (BTN_RIGHT)
//   Non-existent GPIOs: GPIO 24, 28, 29, 30, 31 (rejected by ESP32 gpio_config)

namespace {

struct PinInfo {
  uint8_t gpio;
  const char* note;
};

constexpr PinInfo kPins[] = {
    {0, "boot strap (pull-up)"},
    {4, "free"},
    {12, "boot strap (MTDI)"},
    {20, "unbonded on D0WDQ6"},
    {21, "free"},
    {22, "on-board green LED"},
    {25, "speaker pad"},
    {26, "free header"},
    {27, "LilyGO BL label"},
    {32, "free"},
    {33, "free"},
};
constexpr size_t kNumPins = sizeof(kPins) / sizeof(kPins[0]);

constexpr uint8_t kBtnLeft = 35;
constexpr uint8_t kBtnMid = 34;
constexpr uint8_t kBtnRight = 39;

enum class PinState { High, OpenAfterHigh, Low, OpenAfterLow };

constexpr uint32_t kDriveMs = 2000;
constexpr uint32_t kOpenMs = 800;

size_t pinIdx = 0;
PinState state = PinState::High;
uint32_t stateEnteredMs = 0;
uint32_t passNum = 1;
bool paused = false;

const char* stateLabel(PinState s) {
  switch (s) {
    case PinState::High: return "HIGH";
    case PinState::Low: return "LOW ";
    case PinState::OpenAfterHigh:
    case PinState::OpenAfterLow: return "OPEN";
  }
  return "?";
}

void setAllOpen() {
  for (const auto& p : kPins) {
    pinMode(p.gpio, INPUT);  // floating Hi-Z (no pull-up / pull-down)
  }
}

void printBanner() {
  Serial.println();
  Serial.println("=== ESP32 TTGO TS v1.4 IO Pin Probe ===");
  Serial.println("Excluded: Display(5,9,16,17,23) SD(2,13,14,15) Gyro(18,19) UART(1,3) Flash(6-11) InputOnly(34-39)");
  Serial.print("Testing: ");
  for (size_t i = 0; i < kNumPins; ++i) {
    Serial.printf("%sGPIO%u", i ? ", " : "", kPins[i].gpio);
  }
  Serial.println();
  Serial.println("Controls: [p/SPACE] pause/resume | [n/ENTER] next step | [h/l/o] force state when paused | [0..33] jump to pin");
  Serial.println("Buttons:  MID=pause/resume | RIGHT=next step | LEFT=prev pin");
  Serial.printf("--- Pass %lu ---\n", (unsigned long)passNum);
}

void applyCurrentState() {
  setAllOpen();  // ensure every other tested pin is open before driving current one
  const auto& p = kPins[pinIdx];
  if (state == PinState::High) {
    pinMode(p.gpio, OUTPUT);
    digitalWrite(p.gpio, HIGH);
    Serial.printf("[pass %lu] GPIO %2u (%-20s) -> HIGH\n",
                  (unsigned long)passNum, p.gpio, p.note);
  } else if (state == PinState::Low) {
    pinMode(p.gpio, OUTPUT);
    digitalWrite(p.gpio, LOW);
    Serial.printf("[pass %lu] GPIO %2u (%-20s) -> LOW\n",
                  (unsigned long)passNum, p.gpio, p.note);
  } else {
    pinMode(p.gpio, INPUT);
    Serial.printf("[pass %lu] GPIO %2u (%-20s) -> OPEN  (Hi-Z, read=%d)\n",
                  (unsigned long)passNum, p.gpio, p.note, digitalRead(p.gpio));
  }
  stateEnteredMs = millis();
}

void advanceStep() {
  switch (state) {
    case PinState::High:
      state = PinState::OpenAfterHigh;
      break;
    case PinState::OpenAfterHigh:
      state = PinState::Low;
      break;
    case PinState::Low:
      state = PinState::OpenAfterLow;
      break;
    case PinState::OpenAfterLow:
      state = PinState::High;
      pinIdx = (pinIdx + 1) % kNumPins;
      if (pinIdx == 0) {
        ++passNum;
        printBanner();
      }
      break;
  }
  applyCurrentState();
}

void prevPin() {
  pinIdx = (pinIdx + kNumPins - 1) % kNumPins;
  state = PinState::High;
  applyCurrentState();
}

void jumpToPin(int gpio) {
  for (size_t i = 0; i < kNumPins; ++i) {
    if (kPins[i].gpio == gpio) {
      pinIdx = i;
      state = PinState::High;
      applyCurrentState();
      return;
    }
  }
  Serial.printf("GPIO %d is not in the safe probe list.\n", gpio);
}

void handleSerial() {
  static char buf[16];
  static size_t len = 0;
  while (Serial.available()) {
    char c = char(Serial.read());
    if (c == '\r') continue;
    if (c == ' ' || c == 'p' || c == 'P') {
      paused = !paused;
      Serial.printf("%s at GPIO %u (%s)\n", paused ? "== PAUSED" : "== RESUMED",
                    kPins[pinIdx].gpio, stateLabel(state));
      stateEnteredMs = millis();
      len = 0;
      continue;
    }
    if (c == '\n') {
      if (len == 0) {
        advanceStep();
      } else {
        buf[len] = 0;
        if (!strcmp(buf, "n")) advanceStep();
        else if (!strcmp(buf, "h")) { state = PinState::High; applyCurrentState(); }
        else if (!strcmp(buf, "l")) { state = PinState::Low; applyCurrentState(); }
        else if (!strcmp(buf, "o")) { state = PinState::OpenAfterLow; applyCurrentState(); }
        else if (buf[0] >= '0' && buf[0] <= '9') jumpToPin(atoi(buf));
        else Serial.println("Cmds: [p/space]=pause, [n/enter]=next, [h/l/o]=state, <gpio>=jump");
      }
      len = 0;
      continue;
    }
    if (len == 0 && (c == 'n' || c == 'N' || c == 'h' || c == 'H' || c == 'l' || c == 'L' || c == 'o' || c == 'O')) {
      if (c == 'n' || c == 'N') advanceStep();
      else if (c == 'h' || c == 'H') { state = PinState::High; applyCurrentState(); }
      else if (c == 'l' || c == 'L') { state = PinState::Low; applyCurrentState(); }
      else if (c == 'o' || c == 'O') { state = PinState::OpenAfterLow; applyCurrentState(); }
      continue;
    }
    if (len < sizeof(buf) - 1) buf[len++] = c;
  }
}

void handleButtons() {
  static bool prevL = false, prevM = false, prevR = false;
  static uint32_t lastPoll = 0;
  uint32_t now = millis();
  if (now - lastPoll < 30) return;
  lastPoll = now;
  bool l = digitalRead(kBtnLeft) == LOW;
  bool m = digitalRead(kBtnMid) == LOW;
  bool r = digitalRead(kBtnRight) == LOW;
  if (m && !prevM) {
    paused = !paused;
    Serial.printf("%s at GPIO %u (%s)\n", paused ? "== PAUSED" : "== RESUMED",
                  kPins[pinIdx].gpio, stateLabel(state));
    stateEnteredMs = now;
  }
  if (r && !prevR) advanceStep();
  if (l && !prevL) prevPin();
  prevL = l;
  prevM = m;
  prevR = r;
}

}  // namespace

void setup() {
  pinMode(kBtnLeft, INPUT);
  pinMode(kBtnMid, INPUT);
  pinMode(kBtnRight, INPUT);
  setAllOpen();

  Serial.begin(115200);
  delay(300);
  printBanner();
  applyCurrentState();
}

void loop() {
  handleSerial();
  handleButtons();
  uint32_t holdMs = (state == PinState::High || state == PinState::Low) ? kDriveMs : kOpenMs;
  if (!paused && millis() - stateEnteredMs >= holdMs) {
    advanceStep();
  }
  delay(10);
}
