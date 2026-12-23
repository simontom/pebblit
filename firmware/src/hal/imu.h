// MPU9250 accelerometer and die temperature (PLAN.md 4.10): own register driver. Gyro off, AK8963 powered down.
#pragma once
#include <cstdint>

#include "motion.h"

namespace imu {
bool begin();
bool ok();
bool read(int16_t& xMg, int16_t& yMg, int16_t& zMg);
bool readTemp(int16_t& raw, float& degC);  // die temperature: warmer than the room; false asleep, settling or on I2C error
void setSleep(bool on);  // MPU9250 hardware sleep (~8 uA) while screen is off
void powerStep();         // every loop: repeats a sleep/wake command the IMU did not acknowledge
bool loadCal(pet::ImuCal& c);
void storeCal(const pet::ImuCal& c);
}  // namespace imu
