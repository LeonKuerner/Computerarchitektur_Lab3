#ifndef CLOCK_IMU_H
#define CLOCK_IMU_H

#include <stdbool.h>
#include <assert.h>

bool clock_imu_init(void);
bool clock_imu_update(void);
bool clock_imu_is_analog(void);

#endif // CLOCK_IMU_H