// DirtySDK platform -- time helpers (platform/plat-time.c): the epoch clock and the
// epoch <-> struct tm conversions the tagfield epoch fields use (UTC, no time zone).

#include "platform.h"

#include <string.h>
#include <time.h>

u32 ds_timeinsecs(void)
{
    return (u32)time(NULL);
}

// ARTIST 82B304A0 and 82B30608 use compact divisions and a shared search epilogue.

struct tm* ds_secstotime(struct tm* tm, u32 elap)
{
    s32 year;
    s32 leap;
    s32 next;
    s32 days;
    s32 secs;
    const s32* mon;
    // days per month, leap year row first
    static const s32 dayspermonth[24] =
    {
        31, 29, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31,
        31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31,
    };

    days = (s32)(elap / 86400);
    secs = (s32)(elap % 86400);
    tm->tm_sec = secs % 60;
    secs /= 60;
    tm->tm_hour = secs / 60;
    tm->tm_min = secs % 60;

    // whole years; jump ahead by a lower bound of the years left, then correct
    for (year = 1970; ; year = next)
    {
        leap = (((year & 3) == 0) && (((year % 100) != 0) || ((year % 400) == 0))) ? 366 : 365;
        if (days < leap)
        {
            break;
        }
        next = year + (days / 366);
        if (next == year)
        {
            ++next;
        }
        days += (365 * (year - next)) + ((year - 1) / 400) - ((next - 1) / 400) - ((year - 1) / 100) +
                ((next - 1) / 100) + ((year - 1) / 4) - ((next - 1) / 4);
    }
    tm->tm_yday = days;
    tm->tm_year = year - 1900;

    // whole months (a 365-day year uses the second row)
    tm->tm_mon = 0;
    for (mon = dayspermonth + (12 * (leap & 1)); days >= *mon; ++mon)
    {
        days -= *mon;
        tm->tm_mon += 1;
    }
    tm->tm_isdst = 0;
    tm->tm_mday = days + 1;
    return tm;
}

// Binary search over the whole 32-bit range with ds_secstotime.
u32 ds_timetosecs(const struct tm* tm)
{
    s32 res;
    struct tm cmp;
    u32 min = 0;
    u32 max = 0xFFFFFFFFu;
    u32 mid;

    do
    {
        mid = (min >> 1) + (max >> 1) + (min & max & 1);
        ds_secstotime(&cmp, mid);
        if (((res = cmp.tm_year - tm->tm_year) == 0) && ((res = cmp.tm_mon - tm->tm_mon) == 0) &&
            ((res = cmp.tm_mday - tm->tm_mday) == 0) && ((res = cmp.tm_hour - tm->tm_hour) == 0) &&
            ((res = cmp.tm_min - tm->tm_min) == 0) && ((res = cmp.tm_sec - tm->tm_sec) == 0))
        {
            break;
        }
        if (min == max)
        {
            break;
        }
        if (res > 0)
        {
            max = mid - 1;
        }
        else
        {
            min = mid + 1;
        }
    }
    while (min <= max);

    return (res == 0) ? mid : 0;
}

// DirtySDK ds_strtotime, ARTIST 0x82B306E8 (DWARF plat-time.c:349, locals i, s, tm, wday, month; statements after the PS3 lines 358..511).





u32 ds_strtotime(const char* pStr)
{
    static const char* wday[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat", 0};
    static const char* month[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec", 0};
    s32 i;
    const char* s;
    struct tm tm;

    memset(&tm, -1, sizeof(tm));

    // skip leading white space
    for (; (*pStr != 0) && (*pStr <= ' '); ++pStr)
        ;

    // week day
    for (i = 0; (s = wday[i]) != 0; ++i)
    {
        if ((pStr[0] == s[0]) && (pStr[1] == s[1]) && (pStr[2] == s[2]))
        {
            tm.tm_wday = i;
            for (; (*pStr != ',') && (*pStr != ' ') && (*pStr != 0); ++pStr)
                ;
            for (; (*pStr == ',') || (*pStr == ' '); ++pStr)
                ;
            break;
        }
    }

    // month name first
    if ((*pStr < '0') || (*pStr > '9'))
    {
        for (i = 0; (s = month[i]) != 0; ++i)
        {
            if ((pStr[0] == s[0]) && (pStr[1] == s[1]) && (pStr[2] == s[2]))
            {
                tm.tm_mon = i;
                for (; (*pStr != 0) && ((*pStr < '0') || (*pStr > '9')); ++pStr)
                    ;
                for (i = 0; (*pStr >= '0') && (*pStr <= '9'); ++pStr)
                    i = (i * 10) + (*pStr & 15);
                if (i > 0)
                    tm.tm_mday = i;
                break;
            }
        }
    }

    // day, then month name
    if ((tm.tm_mon < 0) && (*pStr >= '0') && (*pStr <= '9') && ((pStr[1] > '@') || (pStr[2] > '@') || (pStr[3] > '@')))
    {
        for (i = 0; (*pStr >= '0') && (*pStr <= '9'); ++pStr)
            i = (i * 10) + (*pStr & 15);
        tm.tm_mday = i;
        for (; *pStr < '@'; ++pStr)
            ;
        for (i = 0; (s = month[i]) != 0; ++i)
        {
            if ((pStr[0] == s[0]) && (pStr[1] == s[1]) && (pStr[2] == s[2]))
            {
                tm.tm_mon = i;
                for (; (*pStr != 0) && (*pStr != ' '); ++pStr)
                    ;
                break;
            }
        }
    }

    // both as numbers
    if ((*pStr >= '0') && (*pStr <= '9') && (tm.tm_mon < 0))
    {
        for (i = 0; (*pStr >= '0') && (*pStr <= '9'); ++pStr)
            i = (i * 10) + (*pStr & 15);
        tm.tm_mon = i;
        if (*pStr != 0)
            ++pStr;
        for (i = 0; (*pStr >= '0') && (*pStr <= '9'); ++pStr)
            i = (i * 10) + (*pStr & 15);
        tm.tm_mday = i;
        if (*pStr != 0)
            ++pStr;
    }

    // year
    for (; (*pStr != 0) && ((*pStr < '0') || (*pStr > '9')); ++pStr)
        ;
    if ((*pStr >= '0') && (*pStr <= '9') && (pStr[1] != ':') && (pStr[2] != ':'))
    {
        for (i = 0; (*pStr >= '0') && (*pStr <= '9'); ++pStr)
            i = (i * 10) + (*pStr & 15);
        if (i > 999)
            tm.tm_year = i;
        else if (i >= 50)
            tm.tm_year = 1900 + i;
        else
            tm.tm_year = 2000 + i;
        for (; (*pStr != 0) && ((*pStr < '0') || (*pStr > '9')); ++pStr)
            ;
    }

    // hour, minute, second
    if ((*pStr >= '0') && (*pStr <= '9'))
    {
        i = *pStr++ & 15;
        if ((*pStr >= '0') && (*pStr <= '9'))
            i = (i * 10) + (*pStr++ & 15);
        tm.tm_hour = i;
        if (*pStr == ':')
            ++pStr;
    }
    if ((*pStr >= '0') && (*pStr <= '9'))
    {
        i = *pStr++ & 15;
        if ((*pStr >= '0') && (*pStr <= '9'))
            i = (i * 10) + (*pStr++ & 15);
        tm.tm_min = i;
        if (*pStr == ':')
            ++pStr;
    }
    if ((*pStr >= '0') && (*pStr <= '9'))
    {
        i = *pStr++ & 15;
        if ((*pStr >= '0') && (*pStr <= '9'))
            i = (i * 10) + (*pStr++ & 15);
        tm.tm_sec = i;
    }

    // year after the time
    if (tm.tm_year < 0)
    {
        // As in the original (0x82B30C78..0x82B30C84, PS3 line 498): no character is below '0' and above '9', so nothing is skipped.
        for (; (*pStr != 0) && (*pStr < '0') && (*pStr > '9'); ++pStr)
            ;
        for (i = 0; (*pStr >= '0') && (*pStr <= '9'); ++pStr)
            i = (i * 10) + (*pStr & 15);
        if (i > 999)
            tm.tm_year = i;
    }

    if (tm.tm_year > 1900)
        tm.tm_year -= 1900;
    return ds_timetosecs(&tm);
}
