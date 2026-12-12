// MPU9250 accelerometer (PLAN.md 4.10): own register driver. Gyro off, AK8963 powered down.
#pragma once
#include <cstdint>

#include "motion.h"

namespace imu {
bool begin();
bool ok();
bool read(int16_t& xMg, int16_t& yMg, int16_t& zMg);
void sleep();  // MPU sleep (before deep sleep; unused on USB)
bool loadCal(pet::ImuCal& c);
void storeCal(const pet::ImuCal& c);
}  // namespace imu
