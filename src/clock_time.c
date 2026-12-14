/**
 * @file Time and date handling
 */
#include <pico/stdlib.h>

#include "FreeRTOS.h"
#include "semphr.h"

#include "clock.h"
#include "clock_dcf77.h"
#include "clock_time.h"

/********************** Type definitions **********************/
typedef struct timezone_def {
    char name_short[8];
    char name[32];
    int hour_offset_UTC;
} timezone_def_t;


/********************** Local variables **********************/
static int seconds = CLOCK_TIME_START_SECOND;
static int minutes = CLOCK_TIME_START_MINUTE;
static int hours = CLOCK_TIME_START_HOUR;

static int days = CLOCK_TIME_START_DAY;
static int months = CLOCK_TIME_START_MONTH;
static int years = CLOCK_TIME_START_YEAR;

static int weekday = 1; // 1 = Monday, 7 = Sunday

static int timezone_offset_hours = CLOCK_TIME_START_OFFSET_HOUR;
static uint64_t last_tick_us = 0;

static timezone_def_t timezone_def[] = {
    {"UTC",   "Coordinated Universal Time", 0},
    {"WET",   "Western European Time", 0},
    {"WEST",  "Western European Summer Time", 1},
    {"EST",   "Eastern Standard Time", -5}
};

static timezones_t current_timezone = TIMEZONE_WEST; //placeholder für über dcf77 erhaltene timezone

#ifdef CLOCK_NEED_MUTEX
static SemaphoreHandle_t clock_semaphore_time = NULL;
#define LOCK   do { xSemaphoreTake(clock_semaphore_time, portMAX_DELAY); } while(0)
#define UNLOCK do { xSemaphoreGive(clock_semaphore_time);  } while(0)
#else
#define LOCK
#define UNLOCK
#endif

bool clock_time_init(void)
{
    clock_semaphore_time = xSemaphoreCreateMutex();
    assert (NULL != clock_semaphore_time);

    return true;
}

bool clock_time_inc_second(uint64_t tick_us)
{
    if ((tick_us - last_tick_us) < (1000*1000))
        return false;

    LOCK;
    last_tick_us += (1000*1000);
    if (seconds++ == 59)
    {
        if (minutes++ == 59)
        {
            if (hours++ == 23)
                hours = 0;
            minutes = 0;
        }
        seconds = 0;
    }
    UNLOCK;

    return true;
}

void clock_time_set_utc(int hour, int minute, int second) {
    assert (hour >= 0 && hour < 24);
    assert (minute >= 0 && minute < 60);
    assert (second >= 0 && second < 60);

    LOCK;
    hours = hour;
    minutes = minute;
    seconds = second;
    UNLOCK;
}


void clock_time_get_utc(int * hour, int * minute, int * second) {
    assert (hour != NULL);
    assert (minute != NULL);
    assert (second != NULL);

    LOCK;
    *hour = hours;
    *minute = minutes;
    *second = seconds;
    UNLOCK;
}

void clock_time_get_local(int * hour, int * minute, int * second) {
    assert (hour != NULL);
    assert (minute != NULL);
    assert (second != NULL);

    LOCK;
    *hour = (hours + timezone_offset_hours) % 24;
    if (*hour < 0)
        *hour += 24;
    *minute = minutes;
    *second = seconds;
    UNLOCK;
}

void clock_time_get_local_date(int * hour, int * minute, int * second, int * day, int * month, int * year) {
    assert (hour != NULL);
    assert (minute != NULL);
    assert (second != NULL);
    assert (day != NULL);
    assert (month != NULL);
    assert (year != NULL);

    LOCK;
    *hour = (hours + timezone_offset_hours) % 24;
    if (*hour < 0)
        *hour += 24;
    *minute = minutes;
    *second = seconds;
    *day = days;
    *month = months;
    *year = years;
    UNLOCK;

}

void clock_time_set_from_dcf77(clock_dcf77_time_t* decoded_time) {    
    assert (decoded_time->hour >= 0 && decoded_time->hour < 24);
    assert (decoded_time->minute >= 0 && decoded_time->minute < 60);
    assert (decoded_time->day >= 1 && decoded_time->day <= 31);
    assert (decoded_time->month >= 1 && decoded_time->month <= 12);
    assert (decoded_time->year >= 1970); // We only support years from 1970 onwards
    assert (decoded_time->weekday >= 1 && decoded_time->weekday <= 7);

    LOCK;
    hours = decoded_time->hour;
    minutes = decoded_time->minute;
    days = decoded_time->day;
    months = decoded_time->month;
    years = decoded_time->year;
    weekday = decoded_time->weekday;

    if(decoded_time->dst) {
        current_timezone = TIMEZONE_WEST; // MESZ
        timezone_offset_hours = timezone_def[TIMEZONE_WEST].hour_offset_UTC;
    } else {
        current_timezone = TIMEZONE_WET; // MEZ
        timezone_offset_hours = timezone_def[TIMEZONE_WET].hour_offset_UTC;
    }

    seconds = 0;
    last_tick_us = time_us_64();
    UNLOCK;
}

void clock_time_get_current_timezone(timezones_t *tz) {
    assert (tz != NULL);

    LOCK;
    *tz = current_timezone;
    UNLOCK;
}

void clock_time_set_date(int current_day, int current_month, int current_year) {
    assert (current_day >= 1 && current_day <= 31);
    assert (current_month >= 1 && current_month <= 12);
    assert (current_year >= 1970); // We only support years from 1970 onwards

    LOCK;
    days = current_day;
    months = current_month;
    years = current_year;
    UNLOCK;
}

void clock_time_get_date(int * day, int * month, int * year) {
    assert (day != NULL);
    assert (month != NULL);
    assert (year != NULL);

    LOCK;
    *day = days;
    *month = months;
    *year = years;
    UNLOCK;
}

void clock_time_get_weekday(int * weekday_out) {
    assert (weekday_out != NULL);

    LOCK;
    *weekday_out = weekday;
    UNLOCK;
}

void clock_time_set_timezone(timezones_t tz) {
    assert (tz >= 0 && tz < TIMEZONE_COUNT);

    LOCK;
    current_timezone = tz;
    timezone_offset_hours = timezone_def[tz].hour_offset_UTC;
    UNLOCK;
}


void clock_time_change_hour_utc(int change_value) {
    assert (change_value >= 0 && change_value < 24);

    LOCK;
    hours += change_value;
    UNLOCK;
}

void clock_time_change_minute_utc(int change_value) {
    assert (change_value >= 0 && change_value < 60);

    LOCK;
    minutes += change_value;
    UNLOCK;
}
