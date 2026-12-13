#include "clock_imu.h"

#include <stdio.h>

#include "qmi8658/qmi8658.h"

#define CLOCK_IMU_TILT_ENTER_MG  500.0f
#define CLOCK_IMU_TILT_RELEASE_MG 300.0f

typedef enum
{
    TILT_NEUTRAL,
    TILT_LEFT,
    TILT_RIGHT
} tilt_state_t;

static qmi8658_dev_t imu;
static tilt_state_t tilt_state = TILT_NEUTRAL;
static bool analog_display = true;

bool clock_imu_init(void)
{
    assert(qmi8658_init(&imu) == 0);
    tilt_state = TILT_NEUTRAL;
    analog_display = true;
    return true;
}

bool clock_imu_update(void)
{
    float accel_x, accel_y, accel_z;
    if (qmi8658_read_accel_mg(&imu, &accel_x, &accel_y, &accel_z) != 0)
    {
        fprintf(stderr, "Failed to read QMI8658 accelerometer\n");
        return false;
    }

    if (tilt_state == TILT_LEFT)
    {
        if (accel_x > -CLOCK_IMU_TILT_RELEASE_MG)
            tilt_state = TILT_NEUTRAL;
        return false;
    }
    if (tilt_state == TILT_RIGHT)
    {
        if (accel_x < CLOCK_IMU_TILT_RELEASE_MG)
            tilt_state = TILT_NEUTRAL;
        return false;
    }

    if (accel_x <= -CLOCK_IMU_TILT_ENTER_MG)
    {
        tilt_state = TILT_LEFT;
        if (!analog_display)
        {
            analog_display = true;
            return true;
        }
    }
    else if (accel_x >= CLOCK_IMU_TILT_ENTER_MG)
    {
        tilt_state = TILT_RIGHT;
        if (analog_display)
        {
            analog_display = false;
            return true;
        }
    }

    return false;
}

bool clock_imu_is_analog(void)
{
    return analog_display;
}
