/**
 * @file Implements the main loop initializing components
 *
 * Please note, for handling the button, You may need to add another file,
 * like clock_button.c and clock_button.h
 */
#include "pico/stdlib.h"
#include "Config/DEV_Config.h"
#include "hardware/ticks.h"

#include "clock.h"
#include "clock_cursor.h"
#include "clock_gui.h"
#include "clock_time.h"
#include "clock_dcf77.h"

#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"

void control_fn(void *)
{
    const TickType_t xDelay = pdMS_TO_TICKS(CLOCK_CONTROL_UPDATE_DELAY_MS);
    static uint64_t tick_us = 0;

    while (true)
    {
        bool update_gui = false;

        tick_us = time_us_64();

        /** TODO: BEGIN Insert code to check for IMU changes */
        /** TODO: END Insert code to check for IMU changes */

        // Check the cursor for movement / and whether it's supposed to hide (after a few seconds)
        if (clock_cursor_update(tick_us))
            update_gui = true;

        // Update the seconds, minutes and hours internally (DCF77 is separate)
        if (clock_time_inc_second(tick_us))
            update_gui = true;

        if (update_gui)
            clock_gui_update(tick_us);

        uint32_t time_till_next = lv_timer_handler();
        vTaskDelay(xDelay);
    }
}

int main()
{
    int ret;
    static TaskHandle_t handle_control;

    if (0 != (ret = DEV_Module_Init()))
        ERROR(ret, "DEV_Module_Init");

    /** TODO: BEGIN You may need to add Your own initialization for IMU */
    /** TODO: END You may need to add Your own initialization for IMU */
    clock_time_init();
    clock_gui_init();
    clock_dcf77_init();
    clock_cursor_init();

    // Sample Task is the highest-priority Task and has configMAX_PRIORITIES-2 (one less than timer task)
    ret = xTaskCreate(control_fn, "control_fn", 5*configMINIMAL_STACK_SIZE, NULL, CLOCK_CONTROL_TASK_PRIORITY, &handle_control);
    if (ret != pdPASS)
        ERROR(ret, "xTaskCreate for control_fn returned != pdPASS");
    assert(handle_control != NULL);
    // vTaskCoreAffinitySet(handle_control, (0x1 << 1));

    vTaskStartScheduler();

    // This is not really necessary, will never reach, dead-code-elimination
    DEV_Module_Exit();
}
