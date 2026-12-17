#include "GameShared/GameClasses/System/Timer/PS3/CgsDateAndTimePS3.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <xtl.h>

// CgsSystem::DateAndTime - X360 ARTIST build, Win32-subset time API.
//
// Every body maps 1:1 to the recovered X360 calls. The C++ member mFileTime is accessed
// by name and only reinterpreted to the OS FILETIME at the syscall boundary (it has the
// same {dwLowDateTime, dwHighDateTime} layout). FileTime <-> FILETIME and the local
// SYSTEMTIME stack temporaries are the platform-shim seam.

namespace
{
    inline FILETIME* AsFileTime(CgsSystem::DateAndTime::FileTime& lFileTime)
    {
        return reinterpret_cast<FILETIME*>(&lFileTime);
    }

    inline const FILETIME* AsFileTime(const CgsSystem::DateAndTime::FileTime& lFileTime)
    {
        return reinterpret_cast<const FILETIME*>(&lFileTime);
    }
}

// The recorded assert location is ARTIST's own literal (its string reads exactly this text).
#define CGS_ARTIST_DATEANDTIME_X360_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\Timer/X360/CgsDateAndTimeX360.cpp"

namespace CgsSystem
{
    // 0x828D6A68 - GetLocalTime/GetSystemTime depending on mbIsLocal, then store as FILETIME.
    void DateAndTime::Update()
    {
        SYSTEMTIME lSystemTime;
        if (mbIsLocal)
        {
            GetLocalTime(&lSystemTime);
        }
        else
        {
            GetSystemTime(&lSystemTime);
        }
        SystemTimeToFileTime(&lSystemTime, AsFileTime(mFileTime));
    }

    // --- getters: FileTimeToSystemTime(this+4, &st); return the matching SYSTEMTIME field ---

    s32 DateAndTime::GetYear() const   // 0x828D6AE8 -> wYear   (+0)
    {
        SYSTEMTIME lSystemTime;
        FileTimeToSystemTime(AsFileTime(mFileTime), &lSystemTime);
        return lSystemTime.wYear;
    }

    s32 DateAndTime::GetMonth() const  // wMonth (+2)
    {
        SYSTEMTIME lSystemTime;
        FileTimeToSystemTime(AsFileTime(mFileTime), &lSystemTime);
        return lSystemTime.wMonth;
    }

    s32 DateAndTime::GetDay() const    // 0x828D6B48 -> wDay    (+6)
    {
        SYSTEMTIME lSystemTime;
        FileTimeToSystemTime(AsFileTime(mFileTime), &lSystemTime);
        return lSystemTime.wDay;
    }

    s32 DateAndTime::GetHour() const   // 0x828D6B78 -> wHour   (+8)
    {
        SYSTEMTIME lSystemTime;
        FileTimeToSystemTime(AsFileTime(mFileTime), &lSystemTime);
        return lSystemTime.wHour;
    }

    s32 DateAndTime::GetMinute() const // 0x828D6BA8 -> wMinute (+10)
    {
        SYSTEMTIME lSystemTime;
        FileTimeToSystemTime(AsFileTime(mFileTime), &lSystemTime);
        return lSystemTime.wMinute;
    }

    s32 DateAndTime::GetSecond() const // 0x828D6BD8 -> wSecond (+12)
    {
        SYSTEMTIME lSystemTime;
        FileTimeToSystemTime(AsFileTime(mFileTime), &lSystemTime);
        return lSystemTime.wSecond;
    }

    // --- setters: assert bounds; FileTimeToSystemTime; set one field; SystemTimeToFileTime back ---

    void DateAndTime::SetYear(s32 liYear)   // 0x828D6C08
    {
        CGS_ASSERT_AT(liYear >= 0,
            "liYear >= 0", CGS_ARTIST_DATEANDTIME_X360_FILE, 282 /* ARTIST 0x828D6C34 */);
        CGS_ASSERT_AT(liYear < 5000,
            "liYear < 5000", CGS_ARTIST_DATEANDTIME_X360_FILE, 283 /* ARTIST 0x828D6C58 */);
        SYSTEMTIME lSystemTime;
        FileTimeToSystemTime(AsFileTime(mFileTime), &lSystemTime);
        lSystemTime.wYear = static_cast<WORD>(liYear);
        SystemTimeToFileTime(&lSystemTime, AsFileTime(mFileTime));
    }

    void DateAndTime::SetMonth(s32 liMonth) // 0x828D6C98
    {
        CGS_ASSERT_AT(liMonth >= 0,
            "liMonth >= 0", CGS_ARTIST_DATEANDTIME_X360_FILE, 301 /* ARTIST 0x828D6CC4 */);
        CGS_ASSERT_AT(liMonth <= 12,
            "liMonth <= 12", CGS_ARTIST_DATEANDTIME_X360_FILE, 302 /* ARTIST 0x828D6CE8 */);
        SYSTEMTIME lSystemTime;
        FileTimeToSystemTime(AsFileTime(mFileTime), &lSystemTime);
        lSystemTime.wMonth = static_cast<WORD>(liMonth);
        SystemTimeToFileTime(&lSystemTime, AsFileTime(mFileTime));
    }

    void DateAndTime::SetDay(s32 liDay)     // 0x828D6D28
    {
        CGS_ASSERT_AT(liDay >= 0,
            "liDay >= 0", CGS_ARTIST_DATEANDTIME_X360_FILE, 320 /* ARTIST 0x828D6D54 */);
        CGS_ASSERT_AT(liDay <= 31,
            "liDay <= 31", CGS_ARTIST_DATEANDTIME_X360_FILE, 321 /* ARTIST 0x828D6D78 */);
        SYSTEMTIME lSystemTime;
        FileTimeToSystemTime(AsFileTime(mFileTime), &lSystemTime);
        lSystemTime.wDay = static_cast<WORD>(liDay);
        SystemTimeToFileTime(&lSystemTime, AsFileTime(mFileTime));
    }

    void DateAndTime::SetHour(s32 liHour)   // 0x828D6DB8
    {
        CGS_ASSERT_AT(liHour >= 0,
            "liHour >= 0", CGS_ARTIST_DATEANDTIME_X360_FILE, 339 /* ARTIST 0x828D6DE4 */);
        CGS_ASSERT_AT(liHour < 24,
            "liHour < 24", CGS_ARTIST_DATEANDTIME_X360_FILE, 340 /* ARTIST 0x828D6E08 */);
        SYSTEMTIME lSystemTime;
        FileTimeToSystemTime(AsFileTime(mFileTime), &lSystemTime);
        lSystemTime.wHour = static_cast<WORD>(liHour);
        SystemTimeToFileTime(&lSystemTime, AsFileTime(mFileTime));
    }

    void DateAndTime::SetMinute(s32 liMinute) // 0x828D6E48
    {
        CGS_ASSERT_AT(liMinute >= 0,
            "liMinute >= 0", CGS_ARTIST_DATEANDTIME_X360_FILE, 359 /* ARTIST 0x828D6E74 */);
        CGS_ASSERT_AT(liMinute < 60,
            "liMinute < 60", CGS_ARTIST_DATEANDTIME_X360_FILE, 360 /* ARTIST 0x828D6E98 */);
        SYSTEMTIME lSystemTime;
        FileTimeToSystemTime(AsFileTime(mFileTime), &lSystemTime);
        lSystemTime.wMinute = static_cast<WORD>(liMinute);
        SystemTimeToFileTime(&lSystemTime, AsFileTime(mFileTime));
    }

    void DateAndTime::SetSecond(s32 liSecond) // 0x828D6ED8
    {
        CGS_ASSERT_AT(liSecond >= 0,
            "liSecond >= 0", CGS_ARTIST_DATEANDTIME_X360_FILE, 379 /* ARTIST 0x828D6F04 */);
        CGS_ASSERT_AT(liSecond < 60,
            "liSecond < 60", CGS_ARTIST_DATEANDTIME_X360_FILE, 380 /* ARTIST 0x828D6F28 */);
        SYSTEMTIME lSystemTime;
        FileTimeToSystemTime(AsFileTime(mFileTime), &lSystemTime);
        lSystemTime.wSecond = static_cast<WORD>(liSecond);
        SystemTimeToFileTime(&lSystemTime, AsFileTime(mFileTime));
    }

    // 0x828D6F68 - the raw 64-bit time key.
    //
    // The X360 composes this in STORAGE ORDER, not in Win32-FILETIME-semantic order:
    // the asm does `(*(this+4) << 32) + *(this+8)` (lwz r11,4 ; extldi r11,r11,64,32 ;
    // lwz r10,8 ; add). Since mFileTime.muLowDateTime lives at +4 and muHighDateTime at
    // +8, that places the FILETIME's LOW dword in the HIGH 32 bits -- i.e. NOT the
    // semantic (high<<32)|low FILETIME value. This is faithful to the binary: the value
    // is only ever used as a monotonic comparison/subtraction key (the operators and
    // GetDifferenceInSeconds all run on it), and matching the X360 composition exactly is
    // what keeps those callers (e.g. BrnProgression::Profile) in parity. Do NOT "correct"
    // this to the semantic FILETIME order.
    u64 DateAndTime::GetRawTimeValue() const
    {
        return (static_cast<u64>(mFileTime.muLowDateTime) << 32)
             + static_cast<u64>(mFileTime.muHighDateTime);
    }

    // 0x828E12E0 - difference in whole seconds between two times.
    //
    // The X360 body asserts both operands are initialised (high and low both non-zero; streamed
    // "Time not initalised\n" at lines 143 / 144, li r5,0x8f / 0x90 at 0x828E1378 / 0x828E13E4),
    // then computes the signed 64-bit raw-time delta and divides by 10,000,000 (0x989680, divd at
    // 0x828E142C). The result must stay below 0x7FFFFFFF (cmpd / blt at 0x828E1430..0x828E1434);
    // otherwise line 161 (li r5,0xa1) streams "Difference is : " <delta> " Hex: " <delta in hex> " high low: "
    // <+4> " " <+8> " as hex : " <+4 hex> " " <+8 hex> "\n" (0x828E1438..0x828E1578; the PrintMode
    // store `stw 2, 4(r31)` is E_PRINTMODE_HEXONCE, the 64-bit insertions are the unity's own copy
    // of operator<<(u64) at 0x828E0518, the 32-bit ones the s32 overload 0x821F0E50).
    s32 DateAndTime::GetDifferenceInSeconds(const DateAndTime& lDateAndTime) const
    {
        CGS_ASSERT_STREAM_AT(mFileTime.muHighDateTime != 0 && mFileTime.muLowDateTime != 0,
                             "Time not initalised\n", CGS_ARTIST_DATEANDTIME_X360_FILE, 143);
        CGS_ASSERT_STREAM_AT(lDateAndTime.mFileTime.muHighDateTime != 0 && lDateAndTime.mFileTime.muLowDateTime != 0,
                             "Time not initalised\n", CGS_ARTIST_DATEANDTIME_X360_FILE, 144);

        const s64 lDifference = static_cast<s64>(GetRawTimeValue() - lDateAndTime.GetRawTimeValue()) / 10000000;

        CGS_ASSERT_STREAM_AT(lDifference < 0x7FFFFFFF,
                             "Difference is : " << static_cast<u64>(lDifference)
                             << " Hex: " << CgsDev::E_PRINTMODE_HEXONCE << static_cast<u64>(lDifference)
                             << " high low: " << static_cast<s32>(mFileTime.muLowDateTime)
                             << " " << static_cast<s32>(mFileTime.muHighDateTime)
                             << " as hex : " << CgsDev::E_PRINTMODE_HEXONCE << static_cast<s32>(mFileTime.muLowDateTime)
                             << " " << CgsDev::E_PRINTMODE_HEXONCE << static_cast<s32>(mFileTime.muHighDateTime)
                             << "\n",
                             CGS_ARTIST_DATEANDTIME_X360_FILE, 161);

        return static_cast<s32>(lDifference);
    }

    // --- inlined-only in the X360 build (no standalone address); behaviour from DWARF ---

    bool DateAndTime::IsLocal() const
    {
        return mbIsLocal;
    }

    bool DateAndTime::operator==(const DateAndTime& lDateAndTime) const
    {
        return GetRawTimeValue() == lDateAndTime.GetRawTimeValue();
    }

    // 0x828D6AB8: the asm compares the two FILETIME halves independently, low (+4) first with a
    // `bgt` straight to the false result, then the high half (+8), and materialises the bool
    // (`li r11,1 ; blt ; li r11,0`), i.e. (low <= rhs.low) && (high < rhs.high), one expression.
    bool DateAndTime::operator<(const DateAndTime& lDateAndTime) const
    {
        return mFileTime.muLowDateTime <= lDateAndTime.mFileTime.muLowDateTime
            && mFileTime.muHighDateTime < lDateAndTime.mFileTime.muHighDateTime;
    }

    bool DateAndTime::operator<=(const DateAndTime& lDateAndTime) const
    {
        return GetRawTimeValue() <= lDateAndTime.GetRawTimeValue();
    }

    bool DateAndTime::operator>(const DateAndTime& lDateAndTime) const
    {
        return GetRawTimeValue() > lDateAndTime.GetRawTimeValue();
    }

    bool DateAndTime::operator>=(const DateAndTime& lDateAndTime) const
    {
        return GetRawTimeValue() >= lDateAndTime.GetRawTimeValue();
    }
}
