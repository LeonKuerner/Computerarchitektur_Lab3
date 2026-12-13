/**
- @file Implements the sampling and parsing of the DCF77 signal.
-  - Setup the GPIO pin 13 as input -- don't forget to turn of pull-ups/pull-downs,
-    when pin is drawn low.
-  - Create FreeRTOS tasks for sampling (high priority) the signal and decoding the signal (lower priority),
-  - Create a FreeRTOS queue to exchange the data between these tasks.
-    Have the decoding task set the time in the clock_time module, if a valid signal is received.
 */
#include <pico/stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include <assert.h>
#include <string.h>

#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"

#include "clock.h"
#include "clock_dcf77.h"
#include "clock_time.h"

#define DCF77_FRAME_BITS 59

#define GPIO_LED_MONO   1
#define GPIO_LED_RED    5
#define GPIO_LED_GREEN  3
#define GPIO_LED_BLUE   4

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

static TaskHandle_t clock_dcf77_handle_decode = NULL;
static bool dcf77_synced = false;
static bool dcf77_has_valid_minute = false;
static int dcf77_sec_led_ms = 0;

static void dcf77_init_leds(void)
{
    gpio_init(GPIO_LED_MONO);
    gpio_set_dir(GPIO_LED_MONO, GPIO_OUT);
    gpio_put(GPIO_LED_MONO, 0);

    gpio_init(GPIO_LED_RED);
    gpio_set_dir(GPIO_LED_RED, GPIO_OUT);
    gpio_init(GPIO_LED_GREEN);
    gpio_set_dir(GPIO_LED_GREEN, GPIO_OUT);
    gpio_init(GPIO_LED_BLUE);
    gpio_set_dir(GPIO_LED_BLUE, GPIO_OUT);

    gpio_put(GPIO_LED_RED, 1);
    gpio_put(GPIO_LED_GREEN, 0);
    gpio_put(GPIO_LED_BLUE, 0);
}

static void dcf77_set_rgb_status(bool red, bool green, bool blue)
{
    gpio_put(GPIO_LED_RED, red ? 1 : 0);
    gpio_put(GPIO_LED_GREEN, green ? 1 : 0);
    gpio_put(GPIO_LED_BLUE, blue ? 1 : 0);
}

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
- Parse the bitarray and if successful return into time.
 *
- @param bitarray [in]    the 59 bits gathered
- @param time [out]       the decoded time and date with further info
 *
- @return false           once parsing failed due to parity errors, logical errors
- @return true            if parsing was successfull and time is valid
 */
static bool dcf77_parse_frame(const DCF77_Bitarray *bitarray, clock_dcf77_time_t *time)
{
    assert(bitarray != NULL);
    assert(time != NULL);

    /** TODO: BEGIN Decoding the bits */
    if (bitarray->bit_index != DCF77_FRAME_BITS)
        return false;

    for (int i = 0; i < DCF77_FRAME_BITS; i++)
    {
        if (bitarray->bits[i] > 1)
            return false;
    }

    if (bitarray->bits[20] != 1)
        return false;

    uint8_t tz_bits = (uint8_t)((bitarray->bits[18] << 1) | bitarray->bits[17]);
    if (tz_bits != 0x01 && tz_bits != 0x02)
        return false;

    int minute = 0;
    for (int i = 0; i < 4; i++)
        minute += bitarray->bits[i + 21] * bcd_1s_weights[i];
    for (int i = 0; i < 3; i++)
        minute += bitarray->bits[i + 25] * bcd_10s_weights[i];

    int hour = 0;
    for (int i = 0; i < 4; i++)
        hour += bitarray->bits[i + 29] * bcd_1s_weights[i];
    for (int i = 0; i < 2; i++)
        hour += bitarray->bits[i + 33] * bcd_10s_weights[i];

    int day = 0;
    for (int i = 0; i < 4; i++)
        day += bitarray->bits[i + 36] * bcd_1s_weights[i];
    for (int i = 0; i < 2; i++)
        day += bitarray->bits[i + 40] * bcd_10s_weights[i];

    int weekday = 0;
    for (int i = 0; i < 3; i++)
        weekday += bitarray->bits[i + 42] * bcd_1s_weights[i];

    int month = 0;
    for (int i = 0; i < 4; i++)
        month += bitarray->bits[i + 45] * bcd_1s_weights[i];
    month += bitarray->bits[49] * 10;

    int year = 0;
    for (int i = 0; i < 4; i++)
        year += bitarray->bits[i + 50] * bcd_1s_weights[i];
    for (int i = 0; i < 4; i++)
        year += bitarray->bits[i + 54] * bcd_10s_weights[i];
    year += DCF77_start_year;

    int parity_minute = bitarray->bits[28];
    int parity_hour = bitarray->bits[35];
    int parity_date = bitarray->bits[58];

    for (int i = 21; i <= 27; i++)
        parity_minute ^= bitarray->bits[i];

    for (int i = 29; i <= 34; i++)
        parity_hour ^= bitarray->bits[i];

    for (int i = 36; i <= 57; i++)
        parity_date ^= bitarray->bits[i];

    if (parity_minute != 0 ||
        parity_hour != 0 ||
        parity_date != 0)
    {
        return false;
    }

    if (minute < 0 || minute > 59)
        return false;

    if (hour < 0 || hour > 23)
        return false;

    if (day < 1 || day > 31)
        return false;

    if (weekday < 1 || weekday > 7)
        return false;

    if (month < 1 || month > 12)
        return false;

    time->A1_switch_dst = bitarray->bits[16];
    time->dst = (tz_bits == 0x02);
    time->A2_insert_leap_sec = bitarray->bits[19];

    time->minute = minute;
    time->hour = hour;
    time->day = day;
    time->weekday = weekday;
    time->month = month;
    time->year = year;

    time->valid = true;
    /** TODO: END Decoding the bits */

    return true;
}

static inline void dcf77_feed_event(DCF77_Bitarray *bitarray, clock_dcf77_event_t event)
{
    assert(bitarray != NULL);

    /** TODO: BEGIN: Delete Analysing the seconds pulse */
    switch (event)
    {
        case VALID_ZERO:
            dcf77_set_rgb_status(false, false, true);
            if (dcf77_synced && bitarray->bit_index < DCF77_FRAME_BITS)
            {
                bitarray->bits[bitarray->bit_index++] = 0;
            }
            break;

        case VALID_ONE:
            dcf77_set_rgb_status(false, true, false);
            if (dcf77_synced && bitarray->bit_index < DCF77_FRAME_BITS)
            {
                bitarray->bits[bitarray->bit_index++] = 1;
            }
            break;

        case VALID_SECOND:
            break;

        case VALID_MINUTE:
            if (dcf77_synced)
            {
                clock_dcf77_time_t decoded_time;
                if (dcf77_parse_frame(bitarray, &decoded_time))
                {
                    dcf77_has_valid_minute = true;
                    dcf77_set_rgb_status(false, false, false);
                    clock_time_set_from_dcf77(
                        decoded_time.hour,
                        decoded_time.minute,
                        decoded_time.day,
                        decoded_time.month,
                        decoded_time.year);
                }
                else
                {
                    dcf77_has_valid_minute = false;
                    dcf77_set_rgb_status(true, false, false);
                }
            }
            dcf77_reset(bitarray);
            dcf77_synced = true;
            break;

        case INVALID:
            dcf77_has_valid_minute = false;
            dcf77_set_rgb_status(true, false, false);
            dcf77_reset(bitarray);
            break;

        case NO_DCF77_EVENT:
        default:
            break;
    }
    /** TODO: END: Delete Analysing the seconds pulse */
}

static void DCF77_decode_fn(void *params)
{
    (void)params;
    clock_dcf77_event_t event;

    while (1)
    {
        if (xQueueReceive(clock_dcf77_queue, &event, portMAX_DELAY) == pdTRUE)
        {
            dcf77_feed_event(&dcf77_bitarray, event);
        }
    }
}

static void DCF77_sample_fn(void *params)
{
    (void)params;
    const TickType_t xDelay = pdMS_TO_TICKS(CLOCK_DCF77_SAMPLE_INTERVAL_DELAY_MS);
    static TickType_t xLastWakeTime;
    xLastWakeTime = xTaskGetTickCount();

    /** TODO: BEGIN Initialize sampling the values */
    int low_counter = 0;
    int pulse_counter = 0;
    bool have_first_falling_edge = false;

    bool previous_signal = gpio_get(DCF77_IO);
    bool current_signal;

    while (1)
    {
        current_signal = gpio_get(DCF77_IO);

        if (have_first_falling_edge)
        {
            pulse_counter += CLOCK_DCF77_SAMPLE_INTERVAL_DELAY_MS;
        }

        dcf77_sec_led_ms += CLOCK_DCF77_SAMPLE_INTERVAL_DELAY_MS;
        if (dcf77_sec_led_ms >= 1000)
        {
            dcf77_sec_led_ms -= 1000;
            gpio_put(GPIO_LED_MONO, !gpio_get(GPIO_LED_MONO));
        }

        if (previous_signal && !current_signal)
        {
            low_counter = CLOCK_DCF77_SAMPLE_INTERVAL_DELAY_MS;

            if (!have_first_falling_edge)
            {
                have_first_falling_edge = true;
                pulse_counter = 0;
            }
            else
            {
                clock_dcf77_event_t event = INVALID;

                if (pulse_counter >= 970 && pulse_counter <= 1030)
                {
                    event = VALID_SECOND;
                }
                else if (pulse_counter >= 1900 && pulse_counter <= 2100)
                {
                    event = VALID_MINUTE;
                }

                if (clock_dcf77_queue != NULL)
                {
                    xQueueSend(clock_dcf77_queue, &event, 0);
                }

                pulse_counter = 0;
            }
        }
        else if (!current_signal)
        {
            low_counter += CLOCK_DCF77_SAMPLE_INTERVAL_DELAY_MS;
        }
        else if (!previous_signal && current_signal)
        {
            if (have_first_falling_edge)
            {
                clock_dcf77_event_t event = INVALID;

                if (low_counter >= 70 && low_counter <= 130)
                {
                    event = VALID_ZERO;
                }
                else if (low_counter >= 170 && low_counter <= 230)
                {
                    event = VALID_ONE;
                }

                if (clock_dcf77_queue != NULL)
                {
                    xQueueSend(clock_dcf77_queue, &event, 0);
                }
            }

            low_counter = 0;
        }

        previous_signal = current_signal;

        vTaskDelayUntil(&xLastWakeTime, xDelay);
    }
    /** TODO: END Sampling the values */
}

bool clock_dcf77_init(void)
{
    int ret;

    dcf77_init(&dcf77_bitarray);
    dcf77_init_leds();
    dcf77_synced = false;
    dcf77_has_valid_minute = false;
    dcf77_sec_led_ms = 0;

    // Initialize DCF77 IO as input with pull-up resistor, and set up an interrupt on the falling edge
    gpio_init(DCF77_IO);
    gpio_set_function(DCF77_IO, GPIO_FUNC_SIO);
    gpio_set_dir(DCF77_IO, GPIO_IN);
    gpio_disable_pulls(DCF77_IO);

    if (clock_dcf77_queue == NULL)
    {
        clock_dcf77_queue = xQueueCreate(32, sizeof(clock_dcf77_event_t));
        assert(clock_dcf77_queue != NULL);
    }

    if (clock_dcf77_handle_decode == NULL)
    {
        ret = xTaskCreate(
            DCF77_decode_fn,
            "DCF77_decode",
            4 * configMINIMAL_STACK_SIZE,
            NULL,
            tskIDLE_PRIORITY + 1,
            &clock_dcf77_handle_decode);
        if (ret != pdPASS)
            ERROR(ret, "xTaskCreate for DCF77_decode_fn returned != pdPASS");
        assert(clock_dcf77_handle_decode != NULL);
    }

    // Sample Task is the highest-priority Task and has configMAX_PRIORITIES-2 (one less than timer task)
    ret = xTaskCreate(DCF77_sample_fn, "DCF77_sample", 2*configMINIMAL_STACK_SIZE, NULL, CLOCK_DCF77_SAMPLE_TASK_PRIORITY, &clock_dcf77_handle_sample);
    if (ret != pdPASS)
        ERROR(ret, "xTaskCreate for DCF77_sample_fn returned != pdPASS");
    assert(clock_dcf77_handle_sample != NULL);
    // vTaskCoreAffinitySet(clock_dcf77_handle_sample, (0x1 << 1));

    return true;
}