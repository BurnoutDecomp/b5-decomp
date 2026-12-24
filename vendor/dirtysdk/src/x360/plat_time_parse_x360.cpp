// DirtySDK ds_strtotime, ARTIST 0x82B306E8 (DWARF plat-time.c:349, locals i, s, tm, wday, month; statements after the PS3 lines 358..511).
#include "types.hpp"
#include "platform.h"
#include <ctime>
#include <cstring>

extern "C" u32 ds_strtotime(const char* pStr)
{
    static const char* wday[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat", 0};
    static const char* month[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec", 0};
    s32 i;
    const char* s = pStr;
    struct tm tm;

    std::memset(&tm, -1, sizeof(tm));

    // skip leading white space
    for (; (*s != 0) && (*s <= ' '); ++s)
        ;

    // week day
    for (i = 0; wday[i] != 0; ++i)
    {
        if ((s[0] == wday[i][0]) && (s[1] == wday[i][1]) && (s[2] == wday[i][2]))
        {
            tm.tm_wday = i;
            for (; (*s != ',') && (*s != ' ') && (*s != 0); ++s)
                ;
            for (; (*s == ',') || (*s == ' '); ++s)
                ;
            break;
        }
    }

    // month name first
    if ((*s < '0') || (*s > '9'))
    {
        for (i = 0; month[i] != 0; ++i)
        {
            if ((s[0] == month[i][0]) && (s[1] == month[i][1]) && (s[2] == month[i][2]))
            {
                tm.tm_mon = i;
                for (; (*s != 0) && ((*s < '0') || (*s > '9')); ++s)
                    ;
                for (i = 0; (*s >= '0') && (*s <= '9'); ++s)
                    i = (i * 10) + (*s & 15);
                if (i > 0)
                    tm.tm_mday = i;
                break;
            }
        }
    }

    // day, then month name
    if ((tm.tm_mon < 0) && (*s >= '0') && (*s <= '9') && ((s[1] > '@') || (s[2] > '@') || (s[3] > '@')))
    {
        for (i = 0; (*s >= '0') && (*s <= '9'); ++s)
            i = (i * 10) + (*s & 15);
        tm.tm_mday = i;
        for (; *s < '@'; ++s)
            ;
        for (i = 0; month[i] != 0; ++i)
        {
            if ((s[0] == month[i][0]) && (s[1] == month[i][1]) && (s[2] == month[i][2]))
            {
                tm.tm_mon = i;
                for (; (*s != 0) && (*s != ' '); ++s)
                    ;
                break;
            }
        }
    }

    // both as numbers
    if ((*s >= '0') && (*s <= '9') && (tm.tm_mon < 0))
    {
        for (i = 0; (*s >= '0') && (*s <= '9'); ++s)
            i = (i * 10) + (*s & 15);
        tm.tm_mon = i;
        if (*s != 0)
            ++s;
        for (i = 0; (*s >= '0') && (*s <= '9'); ++s)
            i = (i * 10) + (*s & 15);
        tm.tm_mday = i;
        if (*s != 0)
            ++s;
    }

    // year
    for (; (*s != 0) && ((*s < '0') || (*s > '9')); ++s)
        ;
    if ((*s >= '0') && (*s <= '9') && (s[1] != ':') && (s[2] != ':'))
    {
        for (i = 0; (*s >= '0') && (*s <= '9'); ++s)
            i = (i * 10) + (*s & 15);
        if (i > 999)
            tm.tm_year = i;
        else if (i >= 50)
            tm.tm_year = 1900 + i;
        else
            tm.tm_year = 2000 + i;
        for (; (*s != 0) && ((*s < '0') || (*s > '9')); ++s)
            ;
    }

    // hour, minute, second
    if ((*s >= '0') && (*s <= '9'))
    {
        i = *s++ & 15;
        if ((*s >= '0') && (*s <= '9'))
            i = (i * 10) + (*s++ & 15);
        tm.tm_hour = i;
        if (*s == ':')
            ++s;
    }
    if ((*s >= '0') && (*s <= '9'))
    {
        i = *s++ & 15;
        if ((*s >= '0') && (*s <= '9'))
            i = (i * 10) + (*s++ & 15);
        tm.tm_min = i;
        if (*s == ':')
            ++s;
    }
    if ((*s >= '0') && (*s <= '9'))
    {
        i = *s++ & 15;
        if ((*s >= '0') && (*s <= '9'))
            i = (i * 10) + (*s++ & 15);
        tm.tm_sec = i;
    }

    // year after the time
    if (tm.tm_year < 0)
    {
        // As in the original (0x82B30C78..0x82B30C84, PS3 line 498): no character is below '0' and above '9', so nothing is skipped.
        for (; (*s != 0) && (*s < '0') && (*s > '9'); ++s)
            ;
        for (i = 0; (*s >= '0') && (*s <= '9'); ++s)
            i = (i * 10) + (*s & 15);
        if (i > 999)
            tm.tm_year = i;
    }

    if (tm.tm_year > 1900)
        tm.tm_year -= 1900;
    return ds_timetosecs(&tm);
}
