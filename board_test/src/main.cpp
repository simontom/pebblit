#include <Arduino.h>
// Hardware test for LilyGO TTGO TS v1.4 (ESP32-D0WDQ5, 1.8" ST7735, MPU9250, SD, 3 buttons, speaker)
//
// Arduino IDE setup:
//   Board:     "ESP32 Dev Module" (esp32 core by Espressif, 2.x or 3.x)
//   Libraries: "Adafruit ST7735 and ST7789 Library" + "Adafruit GFX Library"
//   Serial monitor: 115200 baud
//
// What you should see:
//   - Screen: button states, accel/gyro/mag values, SD card info
//   - LEFT   button (GPIO35) -> LED (GPIO22) toggles
//   - MIDDLE button (GPIO34) -> beep on GPIO25 only
//   - RIGHT  button (GPIO39) -> beep on GPIO26 only
//   Whichever button beeps tells which GPIO drives the speaker.

#include <SPI.h>
#include <Wire.h>
#include <SD.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>

// ---- Pins (TTGO TS v1.4) ----
#define TFT_SCLK 5
#define TFT_MOSI 23
#define TFT_CS   16
#define TFT_DC   17
#define TFT_RST  9
#define TFT_BL   27

#define SD_CS    13
#define SD_MOSI  15
#define SD_SCK   14
#define SD_MISO  2

// Physical positions under the display (verified on hardware)
#define BTN_LEFT   35
#define BTN_MID    34
#define BTN_RIGHT  39

#define I2C_SDA  19
#define I2C_SCL  18

#define LED_PIN  22

// ---- MPU9250 ----
#define MPU_ADDR 0x68
#define AK_ADDR  0x0C

// The ST7735 controller has 132x162 pixels of RAM but the panel shows only 128x160.
// Pixels outside our drawing window keep random power-on garbage (coloured dots at the edges),
// and the panel may sit at an offset inside that RAM. This subclass can clear ALL of the RAM
// and set the column/row offset.
class TsTft : public Adafruit_ST7735 {
 public:
  using Adafruit_ST7735::Adafruit_ST7735;
  void setOffsets(int8_t col, int8_t row) { setColRowStart(col, row); }
  void clearFullRam(uint16_t color) {
    startWrite();
    writeCommand(ST77XX_MADCTL); spiWrite(0x00);            // no row/col swap; setRotation() resets it
    writeCommand(ST77XX_CASET);  spiWrite(0); spiWrite(0); spiWrite(0); spiWrite(131);
    writeCommand(ST77XX_RASET);  spiWrite(0); spiWrite(0); spiWrite(0); spiWrite(161);
    writeCommand(ST77XX_RAMWR);
    writeColor(color, 132UL * 162UL);
    endWrite();
  }
};

TsTft tft(&SPI, TFT_CS, TFT_DC, TFT_RST);

// Candidate (column, row) offsets of the visible panel inside controller RAM.
struct Offset { int8_t col, row; };
const Offset offsets[] = {{0, 0}, {2, 1}, {2, 3}, {1, 2}, {0, 2}, {2, 0}};
const int numOffsets = sizeof(offsets) / sizeof(offsets[0]);
int offsetIdx = 1;  // (2,1) is the usual offset for this kind of 1.8" panel

void applyOffset() {
  tft.clearFullRam(ST77XX_BLACK);
  tft.setOffsets(offsets[offsetIdx].col, offsets[offsetIdx].row);
  tft.setRotation(1);  // landscape 160x128
}

// Border test: a 1-px frame on the outermost pixels. With the right offset all 4 lines are
// visible and nothing coloured shows outside them. LEFT/RIGHT change offset, MIDDLE accepts.
void offsetTest() {
  while (true) {
    applyOffset();
    tft.drawRect(0, 0, 160, 128, ST77XX_WHITE);
    tft.drawRect(2, 2, 156, 124, ST77XX_RED);
    tft.setTextSize(1);
    tft.setTextColor(ST77XX_WHITE, ST77XX_BLACK);
    tft.setCursor(12, 30);  tft.print("Edge test");
    tft.setCursor(12, 46);  tft.printf("offset col=%d row=%d", offsets[offsetIdx].col, offsets[offsetIdx].row);
    tft.setCursor(12, 62);  tft.print("White frame on all 4");
    tft.setCursor(12, 72);  tft.print("sides, no dots outside?");
    tft.setCursor(12, 90);  tft.print("L/R: change  M: accept");
    Serial.printf("Edge test: offset col=%d row=%d\n", offsets[offsetIdx].col, offsets[offsetIdx].row);
    // wait for a button press (and its release)
    while (true) {
      if (digitalRead(BTN_MID) == LOW) {
        while (digitalRead(BTN_MID) == LOW) delay(10);
        Serial.printf("Accepted offset col=%d row=%d\n", offsets[offsetIdx].col, offsets[offsetIdx].row);
        return;
      }
      if (digitalRead(BTN_RIGHT) == LOW) {
        while (digitalRead(BTN_RIGHT) == LOW) delay(10);
        offsetIdx = (offsetIdx + 1) % numOffsets;
        break;
      }
      if (digitalRead(BTN_LEFT) == LOW) {
        while (digitalRead(BTN_LEFT) == LOW) delay(10);
        offsetIdx = (offsetIdx + numOffsets - 1) % numOffsets;
        break;
      }
      delay(10);
    }
  }
}
SPIClass sdSPI(HSPI);

bool ledOn = false;

bool mpuOk = false, magOk = false, sdOk = false;
uint8_t mpuWho = 0, magWho = 0;
uint64_t sdSizeMB = 0;

bool lastL = false, lastM = false, lastR = false;

// ---------- I2C helpers ----------
void i2cWrite(uint8_t addr, uint8_t reg, uint8_t val) {
  Wire.beginTransmission(addr);
  Wire.write(reg);
  Wire.write(val);
  Wire.endTransmission();
}

uint8_t i2cRead(uint8_t addr, uint8_t reg, uint8_t *buf, uint8_t len) {
  Wire.beginTransmission(addr);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return 0;
  uint8_t n = Wire.requestFrom(addr, len);
  for (uint8_t i = 0; i < n; i++) buf[i] = Wire.read();
  return n;
}

void initImu() {
  i2cRead(MPU_ADDR, 0x75, &mpuWho, 1);  // WHO_AM_I: 0x71 MPU9250, 0x73 MPU9255, 0x70 MPU6500
  mpuOk = (mpuWho == 0x71 || mpuWho == 0x73 || mpuWho == 0x70 || mpuWho == 0x68);
  if (!mpuOk) return;

  i2cWrite(MPU_ADDR, 0x6B, 0x00);  // PWR_MGMT_1: wake up
  delay(50);
  i2cWrite(MPU_ADDR, 0x1B, 0x00);  // GYRO_CONFIG: +-250 dps
  i2cWrite(MPU_ADDR, 0x1C, 0x00);  // ACCEL_CONFIG: +-2 g
  i2cWrite(MPU_ADDR, 0x37, 0x02);  // INT_PIN_CFG: I2C bypass -> magnetometer visible at 0x0C
  delay(10);

  i2cRead(AK_ADDR, 0x00, &magWho, 1);  // AK8963 WIA should be 0x48
  magOk = (magWho == 0x48);
  if (magOk) {
    i2cWrite(AK_ADDR, 0x0A, 0x00);  // power down
    delay(10);
    i2cWrite(AK_ADDR, 0x0A, 0x16);  // 16-bit, continuous mode 2 (100 Hz)
    delay(10);
  }
}

void readImu(float a[3], float g[3], int16_t m[3]) {
  uint8_t b[14];
  if (i2cRead(MPU_ADDR, 0x3B, b, 14) == 14) {
    for (int i = 0; i < 3; i++) {
      a[i] = (int16_t)(b[i * 2] << 8 | b[i * 2 + 1]) / 16384.0f;      // g
      g[i] = (int16_t)(b[8 + i * 2] << 8 | b[9 + i * 2]) / 131.0f;    // deg/s
    }
  }
  if (magOk) {
    uint8_t st1;
    i2cRead(AK_ADDR, 0x02, &st1, 1);
    if (st1 & 0x01) {
      uint8_t mb[7];  // 6 data bytes + ST2 (must be read to latch next sample)
      if (i2cRead(AK_ADDR, 0x03, mb, 7) == 7) {
        for (int i = 0; i < 3; i++) m[i] = (int16_t)(mb[i * 2 + 1] << 8 | mb[i * 2]);
      }
    }
  }
}

// ---------- SD ----------
void initSd() {
  sdSPI.begin(SD_SCK, SD_MISO, SD_MOSI, SD_CS);
  sdOk = SD.begin(SD_CS, sdSPI);
  if (sdOk) sdSizeMB = SD.cardSize() / (1024 * 1024);
}

// ---------- Speaker ----------
void beep(int pin, int freq, int ms) {
  tone(pin, freq, ms);
  delay(ms);
  noTone(pin);
}

// ---------- Display ----------
void line(int y, uint16_t color, const char *fmt, ...) {
  char buf[32];
  va_list args;
  va_start(args, fmt);
  vsnprintf(buf, sizeof(buf), fmt, args);
  va_end(args);
  // pad to full width so old text gets overwritten (no flicker from fillScreen)
  char padded[34];
  snprintf(padded, sizeof(padded), "%-26.26s", buf);
  tft.setTextColor(color, ST77XX_BLACK);
  tft.setCursor(2, y);
  tft.print(padded);
}

void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.println("\nTTGO TS v1.4 board test");

  pinMode(TFT_BL, OUTPUT);
  digitalWrite(TFT_BL, HIGH);
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);

  // GPIO 34/35/39 are input-only and have no internal pull-ups; the board provides them.
  pinMode(BTN_LEFT, INPUT);
  pinMode(BTN_MID, INPUT);
  pinMode(BTN_RIGHT, INPUT);

  SPI.begin(TFT_SCLK, -1, TFT_MOSI, TFT_CS);
  tft.initR(INITR_BLACKTAB);  // colours verified correct with BLACKTAB (BGR order)
  applyOffset();

  // Quick color check: red, green, blue bars
  tft.fillRect(0, 0, 53, 128, ST77XX_RED);
  tft.fillRect(53, 0, 54, 128, ST77XX_GREEN);
  tft.fillRect(107, 0, 53, 128, ST77XX_BLUE);
  delay(800);
  offsetTest();
  tft.fillScreen(ST77XX_BLACK);

  Wire.begin(I2C_SDA, I2C_SCL);
  initImu();
  initSd();

  Serial.printf("MPU WHO_AM_I=0x%02X (%s)\n", mpuWho, mpuOk ? "ok" : "NOT FOUND");
  Serial.printf("AK8963 WIA=0x%02X (%s)\n", magWho, magOk ? "ok" : "NOT FOUND");
  Serial.printf("SD: %s, %llu MB\n", sdOk ? "ok" : "no card / fail", sdSizeMB);

  beep(25, 1000, 100);
}

void loop() {
  // Buttons are active-low (pressed = LOW)
  bool l = digitalRead(BTN_LEFT) == LOW;
  bool m = digitalRead(BTN_MID) == LOW;
  bool r = digitalRead(BTN_RIGHT) == LOW;

  if (l && !lastL) {
    Serial.println("LEFT (GPIO35): LED toggle");
    ledOn = !ledOn;
    digitalWrite(LED_PIN, ledOn);
  }
  if (m && !lastM) {
    Serial.println("MIDDLE (GPIO34): beep on GPIO25");
    beep(25, 880, 200);
  }
  if (r && !lastR) {
    Serial.println("RIGHT (GPIO39): beep on GPIO26");
    beep(26, 880, 200);
  }
  lastL = l; lastM = m; lastR = r;

  static float acc[3] = {0}, gyr[3] = {0};
  static int16_t mag[3] = {0};
  if (mpuOk) readImu(acc, gyr, mag);

  static uint32_t lastDraw = 0;
  if (millis() - lastDraw > 100) {
    lastDraw = millis();
    tft.setTextSize(1);
    line(2,   ST77XX_YELLOW, "TTGO TS v1.4 test");
    line(14,  ST77XX_WHITE,  "BTN L:%c M:%c R:%c", l ? '#' : '.', m ? '#' : '.', r ? '#' : '.');
    if (mpuOk) {
      line(28, ST77XX_GREEN, "ACC %+.2f %+.2f %+.2f", acc[0], acc[1], acc[2]);
      line(40, ST77XX_GREEN, "GYR %+5.0f %+5.0f %+5.0f", gyr[0], gyr[1], gyr[2]);
    } else {
      line(28, ST77XX_RED, "IMU not found (0x%02X)", mpuWho);
      line(40, ST77XX_RED, "");
    }
    if (magOk) line(52, ST77XX_CYAN, "MAG %6d %6d %6d", mag[0], mag[1], mag[2]);
    else       line(52, ST77XX_RED,  "MAG not found (0x%02X)", magWho);
    if (sdOk)  line(66, ST77XX_WHITE, "SD ok: %llu MB", sdSizeMB);
    else       line(66, ST77XX_ORANGE, "SD: no card");
    line(80,  ST77XX_WHITE,  "M=beep GPIO25 R=GPIO26");
    line(92,  ST77XX_WHITE,  "LED(22): %s", ledOn ? "ON" : "off");
    line(108, 0x8410,        "L=LED  (same tone both)");
  }

  delay(10);
}
