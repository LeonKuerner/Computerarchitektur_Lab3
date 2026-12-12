/**
 * @file Implements the sampling and parsing of the DCF77 signal.
 *  - Setup the GPIO pin 13 as input -- don't forget to turn of pull-ups/pull-downs,
 *    when pin is drawn low.
 *  - Create FreeRTOS tasks for sampling (high priority) the signal and decoding the signal (lower priority),
 *  - Create a FreeRTOS queue to exchange the data between these tasks.
 *    Have the decoding task set the time in the clock_time module, if a valid signal is received.
 */
#include <pico/stdlib.h>
#include <stdint.h>
#include <assert.h>
#include <string.h>

#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"

#include "clock.h"
#include "clock_dcf77.h"
#include "clock_time.h"

static const int DCF77_PULSE_THRESHOLD_MIN_LOW = 180;
static const int DCF77_PULSE_THRESHOLD_MIN_HIGH = 220;
static const int DCF77_PULSE_THRESHOLD_SEC_LOW = 90;
static const int DCF77_PULSE_THRESHOLD_SEC_HIGH = 150;

static const int bcd_1s_weights[4] = {1, 2, 4, 8};
static const int bcd_10s_weights[4] = {10, 20, 40, 80};


static TaskHandle_t clock_dcf77_handle_sample = NULL;
static QueueHandle_t clock_dcf77_queue;


typedef struct
{
    uint8_t bits[59];
    int bit_index;
} DCF77_Bitarray;

static DCF77_Bitarray dcf77_bitarray;

/* XXX: BEGIN THIS MAY BE DELETED */
static int DCF77_flip_century_count = 0;
static int DCF77_start_year = DCF77_ASSUME_START_YEAR;
/* XXX: END THIS MAY BE DELETED */

/**  TODO: BEGIN delete const int definition */
static const int GPIO_RGB_LED_MONO = 1;
static const int GPIO_RGB_LED_R = 3;
static const int GPIO_RGB_LED_G = 4;
static const int GPIO_RGB_LED_B = 5;
/** TODO: END delete const int definition */

static void dcf77_init(DCF77_Bitarray *bitarray)
{
    assert(NULL != bitarray);

    bitarray->bit_index = 0;
    for (int i = 0; i < 59; ++i)
        bitarray->bits[i] = 0;
}

static void dcf77_reset(DCF77_Bitarray *bitarray)
{
    assert(NULL != bitarray);
    dcf77_init(bitarray);
}


/**
 * Parse the bitarray and if successful return into time.
 *
 * @param bitarray [in]    the 59 bits gathered
 * @param time [out]       the decoded time and date with further info
 *
 * @return false           once parsing failed due to parity errors, logical errors
 * @return true            if parsing was successfull and time is valid
 */
static bool dcf77_parse_frame(const DCF77_Bitarray *bitarray, clock_dcf77_time_t *time)
{
    assert(bitarray != NULL);
    assert(time != NULL);

    /** TODO: BEGIN Decoding the bits */
    /** TODO: END Decoding the bits */

    return true;
}

static inline void dcf77_feed_event(DCF77_Bitarray *bitarray, clock_dcf77_event_t event)
{
    assert(bitarray != NULL);

    /** TODO: BEGIN: Delete Analysing the seconds pulse */
    /** TODO: END: Delete Analysing the seconds pulse */
}


static void DCF77_sample_fn(void *params)
{
    const TickType_t xDelay = pdMS_TO_TICKS(CLOCK_DCF77_SAMPLE_INTERVAL_DELAY_MS);
    static TickType_t xLastWakeTime;
    xLastWakeTime = xTaskGetTickCount();

    /** TODO: BEGIN Initialize sampling the values */
    /** TODO: END Sampling the values */
}

bool clock_dcf77_init(void)
{
    int ret;

    dcf77_init(&dcf77_bitarray);

    // Initialize DCF77 IO as input with pull-up resistor, and set up an interrupt on the falling edge
    gpio_init(DCF77_IO);
    gpio_set_function(DCF77_IO, GPIO_FUNC_SIO);
    gpio_set_dir(DCF77_IO, GPIO_IN);
    gpio_disable_pulls(DCF77_IO);
    

    // Sample Task is the highest-priority Task and has configMAX_PRIORITIES-2 (one less than timer task)
    ret = xTaskCreate(DCF77_sample_fn, "DCF77_sample", 2*configMINIMAL_STACK_SIZE, NULL, CLOCK_DCF77_SAMPLE_TASK_PRIORITY, &clock_dcf77_handle_sample);
    if (ret != pdPASS)
        ERROR(ret, "xTaskCreate for DCF77_sample_fn returned != pdPASS");
    assert(clock_dcf77_handle_sample != NULL);
    // vTaskCoreAffinitySet(clock_dcf77_handle_sample, (0x1 << 1));

    return true;
}
