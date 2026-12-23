#include "imu.h"

#include <Arduino.h>
#include <Preferences.h>
#include <Wire.h>

#include "board_pins.h"
#include "imu_power.h"

namespace imu {
namespace {
bool g_ok = false;
bool g_configured = false;
pet::ImuPower g_power;
constexpr uint8_t AK8963 = 0x0C;

bool wr(uint8_t dev, uint8_t reg, uint8_t v) {
  Wire.beginTransmission(dev);
  Wire.write(reg);
  Wire.write(v);
  return Wire.endTransmission() == 0;
}
uint8_t rd(uint8_t dev, uint8_t reg) {
  Wire.beginTransmission(dev);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return 0xFF;
  if (Wire.requestFrom(dev, uint8_t(1)) != 1) return 0xFF;
  return Wire.read();
}
// Burst-reads n big-endian 16-bit registers.
bool rdWords(uint8_t reg, int16_t* out, uint8_t n) {
  Wire.beginTransmission(pins::MPU_ADDR);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return false;
  const uint8_t bytes = uint8_t(n * 2);
  if (Wire.requestFrom(uint8_t(pins::MPU_ADDR), bytes) != bytes) return false;
  for (uint8_t i = 0; i < n; ++i) {
    const int hi = Wire.read();
    out[i] = int16_t((hi << 8) | Wire.read());
  }
  return true;
}
bool readAwake(uint8_t reg, int16_t* out, uint8_t n) {
  if (!readable()) return false;
  const bool ok = rdWords(reg, out, n);
  g_power.readDone(ok, millis());
  return ok;
}
bool probe() {  // WHO_AM_I; one lost answer at boot must not switch motion off until the next reset
  for (int i = 0; i < 3; ++i) {
    if (i) delay(10);
    if (rd(pins::MPU_ADDR, 0x75) == 0x71) return true;
  }
  return false;
}
bool configure() {
  delay(10);  // after the wake
  const bool ok = wr(pins::MPU_ADDR, 0x6C, 0x07)      // gyro x/y/z standby, accel on
                  && wr(pins::MPU_ADDR, 0x1C, 0x00)   // accel +-2 g (16384 LSB/g)
                  && wr(pins::MPU_ADDR, 0x1D, 0x03)   // accel DLPF ~41 Hz
                  && wr(pins::MPU_ADDR, 0x19, 19)     // sample rate 1 kHz / 20 = 50 Hz
                  && wr(pins::MPU_ADDR, 0x37, 0x02);  // INT_PIN_CFG: I2C bypass to reach the AK8963
  if (ok) wr(AK8963, 0x0A, 0x00);  // magnetometer power-down, also its power-on state: not worth losing motion for
  return ok;
}
void sendPower() {  // a wake counts as acknowledged only once the settings are in too
  const bool sleep = g_power.wantsSleep();
  bool ok = wr(pins::MPU_ADDR, 0x6B, sleep ? 0x41 : 0x01);  // SLEEP bit; CLKSEL=PLL
  if (ok && !sleep && !g_configured) ok = g_configured = configure();
  g_power.sent(ok, millis());
}
}  // namespace

bool begin() {
  Wire.begin(pins::I2C_SDA, pins::I2C_SCL, 400000);  // never the core's default pins
  g_ok = probe();
  if (g_ok) sendPower();
  return g_ok;
}

bool ok() { return g_ok; }

bool readable() { return g_ok && g_power.readable(millis()); }

bool read(int16_t& x, int16_t& y, int16_t& z) {
  int16_t r[3];
  if (!readAwake(0x3B, r, 3)) return false;  // ACCEL_XOUT_H..
  x = int16_t(int32_t(r[0]) * 1000 / 16384);
  y = int16_t(int32_t(r[1]) * 1000 / 16384);
  z = int16_t(int32_t(r[2]) * 1000 / 16384);
  return true;
}

bool readTemp(int16_t& raw, float& degC) {
  if (!readAwake(0x41, &raw, 1)) return false;  // TEMP_OUT_H
  degC = float(raw) / 333.87f + 21.0f;          // datasheet sensitivity; no board offset applied
  return true;
}

void powerStep() {
  if (g_ok && g_power.due(millis())) sendPower();
}

void setSleep(bool on) {
  if (!g_ok) return;
  g_power.want(on);
  powerStep();
}

bool loadCal(pet::ImuCal& c) {
  Preferences p;
  p.begin("pebblit", true);
  uint8_t b[4];
  bool ok = p.getBytes("imucal", b, 4) == 4;
  p.end();
  if (!ok || b[0] > 2 || b[2] > 2) return false;
  c.tiltAxis = b[0];
  c.tiltSign = b[1] ? 1 : -1;
  c.upAxis = b[2];
  c.upSign = b[3] ? 1 : -1;
  c.valid = true;
  return true;
}

void storeCal(const pet::ImuCal& c) {
  Preferences p;
  p.begin("pebblit", false);
  uint8_t b[4] = {c.tiltAxis, uint8_t(c.tiltSign > 0), c.upAxis, uint8_t(c.upSign > 0)};
  p.putBytes("imucal", b, 4);
  p.end();
}

}  // namespace imu
