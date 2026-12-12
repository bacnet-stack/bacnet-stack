/**
 * @file
 * @brief System time library header file.
 * @details This library provides functions for getting/setting the system time.
 * @author Steve Karg
 * @date 2009
 * @copyright SPDX-License-Identifier: GPL-2.0-or-later WITH GCC-exception-2.0
 */
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <time.h>
#include "bacnet/basic/sys/debug.h"
#include "bacport.h"
#include "bacnet/datetime.h"

/* Difference between the BACnet clock and the host clock. Kept so time
 * can be set without changing the operating-system clock. */
static struct timeval Time_Offset;

/**
 * @brief Calculate the difference between two times
 * @param t0 minuend
 * @param t1 subtrahend
 * @return t0 - t1, with tv_usec normalized to [0..999999]
 */
static struct timeval timeval_diff(struct timeval t0, struct timeval t1)
{
    struct timeval diff;

    diff.tv_sec = t0.tv_sec - t1.tv_sec;
    diff.tv_usec = t0.tv_usec - t1.tv_usec;
    if (diff.tv_usec < 0) {
        diff.tv_usec += 1000000;
        diff.tv_sec -= 1;
    }

    return diff;
}

/**
 * @brief Calculate the sum of two times
 * @param t0 first addend
 * @param t1 second addend
 * @return t0 + t1, with tv_usec normalized to [0..999999]
 */
static struct timeval timeval_sum(struct timeval t0, struct timeval t1)
{
    struct timeval sum;

    sum.tv_sec = t0.tv_sec + t1.tv_sec;
    sum.tv_usec = t0.tv_usec + t1.tv_usec;
    if (sum.tv_usec >= 1000000) {
        sum.tv_usec -= 1000000;
        sum.tv_sec += 1;
    }

    return sum;
}

/**
 * @brief Convert broken-down UTC calendar fields to seconds since the epoch
 *  without consulting the local time zone (portable timegm()).
 * @param tm - UTC calendar fields (tm_year, tm_mon, tm_mday, h:m:s)
 * @return seconds since 1970-01-01T00:00:00Z
 */
static time_t utc_tm_to_time(const struct tm *tm)
{
    /* days from civil: H. Hinnant, proleptic Gregorian calendar */
    long y = (long)tm->tm_year + 1900L;
    long m = (long)tm->tm_mon + 1L;
    long era, yoe, doy, doe, days;

    if (m <= 2) {
        y -= 1;
    }
    era = (y >= 0 ? y : y - 399) / 400;
    yoe = y - era * 400;
    doy = (153 * (m > 2 ? m - 3 : m + 9) + 2) / 5 + (long)tm->tm_mday - 1;
    doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    days = era * 146097L + doe - 719468L;

    return (time_t)days * 86400 + (time_t)tm->tm_hour * 3600 +
        (time_t)tm->tm_min * 60 + (time_t)tm->tm_sec;
}

/**
 * @brief Set offset from the system clock.
 * @param bdate BACnet Date structure to hold local time
 * @param btime BACnet Time structure to hold local time
 * @param utc - True for UTC sync, False for Local time
 * @return True if time is set
 */
void datetime_timesync(BACNET_DATE *bdate, BACNET_TIME *btime, bool utc)
{
    struct timeval tv_inp, tv_sys;
    struct tm *timeinfo;
    struct tm tm_buf;
    time_t rawtime;
    time(&rawtime);
    /* UTC fields are converted without going through the local time
       zone, so the host's current DST state cannot skew the result */
    if (utc) {
        timeinfo = gmtime_r(&rawtime, &tm_buf);
    } else {
        timeinfo = localtime_r(&rawtime, &tm_buf);
    }
    if (!timeinfo) {
        return;
    }
    /* fixme: only set the time if off by some amount */
    if (bdate) {
        timeinfo->tm_year = bdate->year - 1900;
        timeinfo->tm_mon = bdate->month - 1;
        timeinfo->tm_mday = bdate->day;
    }
    if (btime) {
        timeinfo->tm_hour = btime->hour;
        timeinfo->tm_min = btime->min;
        timeinfo->tm_sec = btime->sec;
    }
    if (utc) {
        tv_inp.tv_sec = utc_tm_to_time(timeinfo);
    } else {
        /* let mktime() decide DST for the requested local date */
        timeinfo->tm_isdst = -1;
        tv_inp.tv_sec = mktime(timeinfo);
    }
    if (btime) {
        tv_inp.tv_usec = btime->hundredths * 10000;
    } else {
        tv_inp.tv_usec = 0;
    }
    if (gettimeofday(&tv_sys, NULL) == 0) {
        Time_Offset = timeval_diff(tv_inp, tv_sys);
#if PRINT_ENABLED
        debug_printf(
            "Time offset = %ld seconds + %ld microseconds\n",
            (long)Time_Offset.tv_sec, (long)Time_Offset.tv_usec);
#endif
    }
    return;
}

/**
 * @brief Get the date, time, timezone, and UTC offset from system
 * @param utc_time - the BACnet Date and Time structure to hold UTC time
 * @param local_time - the BACnet Date and Time structure to hold local time
 * @param utc_offset_minutes - BACnet UTC_Offset in minutes: local standard
 * time is UTC minus this value (135-2024 12.11.25). For example,
 * +6*60 represents 6.00 hours behind UTC/GMT. Positive = WEST of UTC.
 * @param true if DST is enabled and active
 * @return true if local time was retrieved
 */
bool datetime_local(
    BACNET_DATE *bdate,
    BACNET_TIME *btime,
    int16_t *utc_offset_minutes,
    bool *dst_active)
{
    bool status = false;
    struct tm *tblock = NULL;
    struct timeval tv;
    time_t seconds = 0;

    if (gettimeofday(&tv, NULL) == 0) {
        tv = timeval_sum(tv, Time_Offset);
        seconds = tv.tv_sec;
        tblock = (struct tm *)localtime((const time_t *)&seconds);
    }
    if (tblock) {
        status = true;
        /** struct tm
         *   int    tm_sec   Seconds [0,60].
         *   int    tm_min   Minutes [0,59].
         *   int    tm_hour  Hour [0,23].
         *   int    tm_mday  Day of month [1,31].
         *   int    tm_mon   Month of year [0,11].
         *   int    tm_year  Years since 1900.
         *   int    tm_wday  Day of week [0,6] (Sunday =0).
         *   int    tm_yday  Day of year [0,365].
         *   int    tm_isdst Daylight Savings flag.
         *   long   tm_gmtoff offset from UTC in seconds
         */
        datetime_set_date(
            bdate, (uint16_t)tblock->tm_year + 1900,
            (uint8_t)tblock->tm_mon + 1, (uint8_t)tblock->tm_mday);
        datetime_set_time(
            btime, (uint8_t)tblock->tm_hour, (uint8_t)tblock->tm_min,
            (uint8_t)tblock->tm_sec, (uint8_t)(tv.tv_usec / 10000));
        if (dst_active) {
            /* The value of tm_isdst is:
               - positive if Daylight Saving Time is in effect,
               - 0 if Daylight Saving Time is not in effect, and
               - negative if the information is not available. */
            if (tblock->tm_isdst > 0) {
                *dst_active = true;
            } else {
                *dst_active = false;
            }
        }
        /* note: timezone is declared in <time.h> stdlib. */
        if (utc_offset_minutes) {
#if defined(__time_gmtoff) || defined(_DEFAULT_SOURCE) || defined(__linux__)
            /* tm_gmtoff is set to the difference, in seconds,
                between Coordinated Universal Time (UTC) and
                local standard time. Positive = EAST of UTC.
                tm_gmtoff includes the active daylight-saving adjustment */
            *utc_offset_minutes =
                -(tblock->tm_gmtoff - ((tblock->tm_isdst > 0) ? 3600 : 0)) / 60;
#else
            /* Fallback: Must call tzset() first to populate
               external 'timezone' variable */
            tzset();
            /* timezone is set to the difference, in seconds,
               between Coordinated Universal Time (UTC) and
               local standard time. Positive = WEST of UTC. */
            *utc_offset_minutes = timezone / 60;
#endif
        }
    }

    return status;
}

/**
 * @brief Set the UTC offset in minutes
 * @param minutes [in] The UTC offset in minutes
 * @return true if successful, false on error
 * @note BACnet UTC Offset is inverse of common practice.
 * If your UTC offset is -5hours of GMT,
 * then BACnet UTC offset is +5hours.
 * BACnet UTC offset is expressed in minutes.
 */
bool datetime_utc_offset_minutes_set(int16_t minutes)
{
    (void)minutes;
    return false;
}

/**
 * initialize the date time
 */
void datetime_init(void)
{
    /* nothing to do */
}
