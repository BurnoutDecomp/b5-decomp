// Canonical RenderWare SDK home for the rwcore standard-C wrappers
// (EARenderWare rwcore, rw/core/stdc/stdc.cpp). Bodies reconstructed from the
// Burnout X360 image; see rw/core/stdc/stdc.h for the per-entry-point contracts.
// The two formatters (Vsprintf, Vsnprintf) and the digit writers they are made of are rwcore's own.

#include "rw/core/stdc/stdc.h"

#include <cstdarg>   // va_arg (the formatters below)

namespace rw
{
namespace core
{
namespace stdc
{

// ARTIST 82BC7650 skips bytes until a digit, minus sign, or NUL.
s32 ConvertAToI(const char* lpcString)
{
    while (*lpcString && *lpcString != '-' &&
           (*lpcString < '0' || *lpcString > '9'))
        ++lpcString;

    const bool lbNegative = *lpcString == '-';
    if (lbNegative)
        ++lpcString;

    u32 luValue = 0;
    while (*lpcString >= '0' && *lpcString <= '9')
    {
        luValue = luValue * 10 + static_cast<u32>(*lpcString - '0');
        ++lpcString;
    }
    return static_cast<s32>(lbNegative ? 0u - luValue : luValue);
}

// memset-style 32-bit fill (0x82BC70B0). Splats the value across luSize bytes of
// lpDst. The X360 build head-aligns the destination to a 4-byte boundary by
// emitting the high byte of a left-rotating word, optionally consumes one extra
// word to reach 8-byte alignment, then stores 64-, 16- and 4-byte blocks of the
// 32-bit pattern before a byte-granular tail. luValue is treated as a big-endian
// 32-bit pattern: the head/tail bytes emit its most-significant byte while the
// word stores write the whole 32-bit value, so MemClear/MemFill8 (which pass an
// already-broadcast pattern) fill uniformly.
void MemFill32(void* lpDst, u32 luValue, u32 luSize)
{
    // ARTIST 0x82BC70B0-0x82BC719C advances the destination argument itself
    // through the alignment, block and tail writes.
    // Head: byte-fill until the cursor is 4-byte aligned.
    while ((reinterpret_cast<usize>(lpDst) & 3) != 0 && luSize != 0)
    {
        --luSize;
        // ARTIST 0x82BC70BC-0x82BC70CC rotates with an addition of the two disjoint parts.
        const u32 luHighByte = luValue >> 24;
        luValue = (luValue << 8) + luHighByte;
        *static_cast<u8*>(lpDst) = static_cast<u8>(luHighByte);
        lpDst = static_cast<u8*>(lpDst) + 1;
    }

    // ARTIST 0x82BC70E4 masks address bit 2 before the word store for 8-byte alignment.
    if (luSize >= 4 && (reinterpret_cast<usize>(lpDst) & 4) != 0)
    {
        // ARTIST 0x82BC70EC stores a word after the head's four-byte alignment check.
        *static_cast<u32*>(lpDst) = luValue;
        luSize -= 4;
        lpDst = static_cast<u8*>(lpDst) + 4;
    }

    // 64-byte unrolled block via paired 64-bit stores (the pattern duplicated into
    // both halves of each doubleword).
    if (luSize >= 0x40)
    {
        // ARTIST 0x82BC7100-0x82BC710C widens the pattern with a doubleword multiply.
        const u64 luQword = static_cast<u64>(luValue) * 0x100000001ull;
        do
        {
            luSize -= 64;
            u64* lpQword = static_cast<u64*>(lpDst);
            lpQword[0] = luQword;
            lpQword[1] = luQword;
            lpQword[2] = luQword;
            lpQword[3] = luQword;
            lpQword[4] = luQword;
            lpQword[5] = luQword;
            lpQword[6] = luQword;
            lpQword[7] = luQword;
            lpDst = static_cast<u8*>(lpDst) + 64;
        }
        while (luSize >= 0x40);
    }

    // 16-byte block (ARTIST 0x82BC7140 enters the loop at its test, as it does for a tested do-while built for size).
    if (luSize >= 0x10)
    {
        do
        {
            luSize -= 16;
            u32* lpWord = static_cast<u32*>(lpDst);
            lpWord[0] = luValue;
            lpWord[1] = luValue;
            lpWord[2] = luValue;
            lpWord[3] = luValue;
            lpDst = static_cast<u8*>(lpDst) + 16;
        }
        while (luSize >= 0x10);
    }

    // 4-byte block.
    if (luSize >= 4)
    {
        do
        {
            luSize -= 4;
            // ARTIST 0x82BC7168 stores a word at the still-aligned cursor.
            *static_cast<u32*>(lpDst) = luValue;
            lpDst = static_cast<u8*>(lpDst) + 4;
        }
        while (luSize >= 4);
    }

    // At most three bytes remain. ARTIST 0x82BC7184-0x82BC7198 shifts out
    // each byte without rotating it back into the low end.
    if (luSize >= 1)
    {
        do
        {
            --luSize;
            *static_cast<u8*>(lpDst) = static_cast<u8>(luValue >> 24);
            luValue <<= 8;
            lpDst = static_cast<u8*>(lpDst) + 1;
        }
        while (luSize != 0);
    }
}

// memset(dst, 0, size) (0x82BC71B8): a tail-call into MemFill32 with a zero pattern.
void MemClear(void* lpDst, u32 luSize)
{
    MemFill32(lpDst, 0, luSize);
}

// memset(dst, byte, size) (0x82BC71A0): broadcast the byte into all four lanes of a
// 32-bit pattern (byte * 0x01010101), then tail-call MemFill32.
void MemFill8(void* lpDst, u8 luValue, u32 luSize)
{
    MemFill32(lpDst, static_cast<u32>(luValue) * 0x01010101u, luSize);
}

// memcmp, signed (0x82BC71C8): compare luSize bytes of lpA against lpB, treating each
// byte as a signed char (the X360 build sign-extends before comparing). Returns -1 if
// lpA's byte is smaller, +1 if larger, 0 if all luSize bytes match.
s32 MemCompare(const void* lpA, const void* lpB, u32 luSize)
{
    const s8* lpcA = static_cast<const s8*>(lpA);
    u32 luIndex = 0;
    const s8* lpcB = static_cast<const s8*>(lpB);
    for (; luIndex < luSize; ++luIndex, ++lpcA, ++lpcB)
    {
        const s32 liB = *lpcB;
        const s32 liA = *lpcA;
        if (liA < liB)
        {
            return -1;
        }
        if (liA > liB)
        {
            return 1;
        }
    }
    return 0;
}

// memcpy (0x82BC81A0): for >= 64 bytes, head-align the source to 4, then copy 16-byte
// (4 words) blocks while the destination is word-aligned, with a byte tail; otherwise a
// straight byte copy. Word stores are used on the aligned fast path.
void MemCopy(void* lpDst, const void* lpSrc, u32 luSize)
{
    const u8* lpSrcByte = static_cast<const u8*>(lpSrc);
    u8* lpDstByte = static_cast<u8*>(lpDst);

    if (luSize >= 0x40)
    {
        // Head: byte-copy until the source is 4-byte aligned.
        while ((reinterpret_cast<usize>(lpSrcByte) & 3) != 0 && luSize != 0)
        {
            --luSize;
            *lpDstByte++ = *lpSrcByte++;
        }

        // Word fast path only when the destination is also word-aligned.
        if ((reinterpret_cast<usize>(lpDstByte) & 3) == 0)
        {
            if (luSize >= 0x10)
            {
                do
                {
                    luSize -= 16;
                    const u32* lpSrcWord = reinterpret_cast<const u32*>(lpSrcByte);
                    u32* lpDstWord = reinterpret_cast<u32*>(lpDstByte);
                    lpDstWord[0] = lpSrcWord[0];
                    lpDstWord[1] = lpSrcWord[1];
                    lpDstWord[2] = lpSrcWord[2];
                    lpDstWord[3] = lpSrcWord[3];
                    lpSrcByte += 16;
                    lpDstByte += 16;
                }
                while (luSize >= 0x10);
            }
        }

        // Byte tail.
        while (luSize != 0)
        {
            --luSize;
            *lpDstByte++ = *lpSrcByte++;
        }
    }
    else
    {
        // ARTIST 0x82BC81B8-0x82BC81CC advances the source cursor in the byte loop.
        while (luSize != 0)
        {
            --luSize;
            *lpDstByte++ = *lpSrcByte;
            ++lpSrcByte;
        }
    }
}

// strcat (0x82BC7248): walk lpcDst to its NUL, then append lpcSrc, NUL-terminate, and
// return lpcDst.
char* StringCat(char* lpcDst, const char* lpcSrc)
{
    char* lpcEnd = lpcDst;
    char lcChar = *lpcEnd;
    while (lcChar != '\0')
        lcChar = *++lpcEnd;

    StringCopy(lpcEnd, lpcSrc);
    return lpcDst;
}

// strcpy: copy lpcSrc (including its NUL) into lpcDst and return lpcDst.
//
// FLAG: no standalone symbol -- the console inlines this one at its call sites (the
// ICE widget menus and menu items copy their label text through it), so there is no
// disassembly to transcribe. Written to the header's own contract, the same way
// Vsprintf / Vsnprintf below are; strcpy has exactly one observable behaviour and
// the returned pointer is the destination.
char* StringCopy(char* lpcDst, const char* lpcSrc)
{
    char* lpcOut = lpcDst;
    while (*lpcSrc != '\0')
    {
        *lpcOut++ = *lpcSrc++;
    }
    *lpcOut = '\0';
    return lpcDst;
}

// strcmp, signed (0x82BC7298): advance while lpcA's byte is non-zero and equal to
// lpcB's, then return the sign of the (signed-char) difference of the diverging bytes.
s32 StringCompare(const char* lpcA, const char* lpcB)
{
    while (*lpcA != '\0' && *lpcA == *lpcB)
    {
        ++lpcA;
        ++lpcB;
    }

    s32 liA = static_cast<s8>(*lpcA);
    s32 liB = static_cast<s8>(*lpcB);
    if (liA > liB)
    {
        return 1;
    }
    if (liA < liB)
    {
        return -1;
    }
    return 0;
}

// stricmp (0x82BC72F0): case-fold lpcA's character toward lpcB's case each step, then
// compare. Folding: an upper-case lpcA against a lower-case lpcB is lowered (+32); a
// lower-case lpcA against an upper-case lpcB is raised (-32). The loop continues while
// both (folded) bytes are non-zero and equal; the result is the sign of the diverging
// (signed-char) byte difference.
s32 StringNoCaseCompare(const char* lpcA, const char* lpcB)
{
#include "rw/core/stdc/detail/string_compare.inl"
}

// strlen (0x82BC73A0): count characters up to the NUL.
s32 StringLength(const char* lpcString)
{
    s32 liLength = 0;
    while (*lpcString != '\0')
    {
        ++lpcString;
        ++liLength;
    }
    return liLength;
}

// strupr-copy (0x82BC73C8): copy lpcSrc into lpcDst, raising ASCII a-z to A-Z, then
// NUL-terminate and return lpcDst. Plain `char` throughout: the loop test is the unsigned byte load against 0,
// the range compares and the subtraction run on the sign-extended char (extsb), and the terminator store reuses
// the loaded NUL.
char* StringToUpperCase(char* lpcDst, const char* lpcSrc)
{
    char* lpcOut = lpcDst;
    while (*lpcSrc != 0)
    {
        char lcChar = *lpcSrc;
        ++lpcSrc;
        if (lcChar >= 'a' && lcChar <= 'z')
        {
            lcChar = lcChar - 32;
        }
        *lpcOut = lcChar;
        ++lpcOut;
    }
    *lpcOut = 0;
    return lpcDst;
}

// strncpy-style (0x82BC79B8): copy up to luCount characters of lpcSrc into lpcDst,
// stopping at the source NUL. If the copy stops because the source ended (rather than
// running the count to zero), the destination is NUL-terminated; if the count is
// exhausted first, no terminator is written. Returns lpcDst. A luCount of zero copies
// nothing.
char* StringnCopy(char* lpcDst, const char* lpcSrc, u32 luCount)
{
    char* lpcStart = lpcDst;
    if (luCount == 0)
    {
        return lpcStart;
    }

    while (luCount-- != 0)
    {
        const char lcChar = *lpcSrc;
        if (lcChar == '\0')
        {
            break;
        }
        *lpcDst++ = lcChar;
        ++lpcSrc;
    }

    // Wraparound means the loop consumed the whole count.
    if (luCount != static_cast<u32>(-1))
    {
        *lpcDst = '\0';
    }
    return lpcStart;
}

// ----------------------------------------------------------------------------------------------------------
// The integer / hex -> ASCII formatters (ARTIST 0x82BC7410..0x82BC79B4). The digit writers are recursive and
// file-local: each writes the most-significant digits first by recursing on the quotient, then its own digit,
// and returns the advanced cursor; the converters call them with the quotient of their value and write the
// last digit themselves (the XDK inlines one level of the recursion into each converter).
// Names and signatures: the PS3 symbol table (rw::core::stdc::IToARecurse(char*, int) / (char*, unsigned, int),
// I64ToARecurse(char*, long long) / (char*, unsigned long long, long long), XToARecurseCap / XToARecurseNoCap
// (char*, unsigned), ConvertIToA(int, char*, int), ConvertI64ToA(long long, char*, long long),
// ConvertXToA(unsigned, char*, HexFormat)); ARTIST exports the writers unnamed (0x82BC7410, 0x82BC7470, 0x82BC74D0,
// 0x82BC7538, 0x82BC75A0, 0x82BC75F8; identities requested in msgs/sdk-r23-names.json).
// ----------------------------------------------------------------------------------------------------------

// ARTIST 0x82BC7410: signed 32-bit, base 10.
static char* IToARecurse(char* lpcDst, s32 liValue)
{
    if (liValue > 0)
    {
        lpcDst = IToARecurse(lpcDst, liValue / 10);
        *lpcDst = static_cast<char>('0' + liValue % 10);
        ++lpcDst;
    }
    return lpcDst;
}

// ARTIST 0x82BC7470: signed 64-bit, base 10. The PS3 symbol table's I64ToARecurse(char*, long long). Internal
// linkage like its siblings: with it ConvertI64ToA expands the first level of the recursion (ARTIST's 280 bytes);
// with external linkage the converter calls the writer instead (256 B, 47.8).
static char* I64ToARecurse(char* lpcDst, s64 llValue)
{
    if (llValue > 0)
    {
        lpcDst = I64ToARecurse(lpcDst, llValue / 10);
        *lpcDst = static_cast<char>('0' + llValue % 10);
        ++lpcDst;
    }
    return lpcDst;
}

// ARTIST 0x82BC74D0: unsigned 32-bit, any radix (digits '0' + remainder).
static char* IToARecurse(char* lpcDst, u32 luValue, s32 liRadix)
{
    if (luValue > 0)
    {
        lpcDst = IToARecurse(lpcDst, luValue / static_cast<u32>(liRadix), liRadix);
        *lpcDst = static_cast<char>('0' + luValue % static_cast<u32>(liRadix));
        ++lpcDst;
    }
    return lpcDst;
}

// ARTIST 0x82BC7538: unsigned 64-bit, any radix.
static char* I64ToARecurse(char* lpcDst, u64 luValue, s64 llRadix)
{
    if (luValue > 0)
    {
        lpcDst = I64ToARecurse(lpcDst, luValue / static_cast<u32>(llRadix), llRadix);
        *lpcDst = static_cast<char>('0' + luValue % static_cast<u32>(llRadix));
        ++lpcDst;
    }
    return lpcDst;
}

// ARTIST 0x82BC75A0: hexadecimal, upper-case digits.
static char* XToARecurseCap(char* lpcDst, u32 luValue)
{
    if (luValue > 0)
    {
        lpcDst = XToARecurseCap(lpcDst, luValue >> 4);
        if ((luValue & 0xF) < 10)
            *lpcDst = static_cast<char>('0' + (luValue & 0xF));
        else
            *lpcDst = static_cast<char>('A' + (luValue & 0xF) - 10);
        ++lpcDst;
    }
    return lpcDst;
}

// ARTIST 0x82BC75F8: hexadecimal, lower-case digits.
static char* XToARecurseNoCap(char* lpcDst, u32 luValue)
{
    if (luValue > 0)
    {
        lpcDst = XToARecurseNoCap(lpcDst, luValue >> 4);
        if ((luValue & 0xF) < 10)
            *lpcDst = static_cast<char>('0' + (luValue & 0xF));
        else
            *lpcDst = static_cast<char>('a' + (luValue & 0xF) - 10);
        ++lpcDst;
    }
    return lpcDst;
}

// ARTIST 0x82BC76E0 (268 B). A negative value in base 10 is written as '-' and its magnitude (INT_MIN as its text);
// in any other radix the bits are written as an unsigned value. The XDK expands the first level of the recursive
// writer inside each converter (the quotient, a call to the writer, the last digit).
char* ConvertIToA(s32 liValue, char* lpcDst, s32 liRadix)
{
    char* lpcStart = lpcDst;
    if (liValue < 0)
    {
        if (liRadix == 10)
        {
            if (liValue == (-2147483647 - 1))
            {
                StringCopy(lpcDst, "-2147483648");
                return lpcDst;
            }
            *lpcDst = '-';
            liValue = -liValue;
            ++lpcDst;
        }
    }

    if (liValue == 0)
    {
        *lpcDst = '0';
        ++lpcDst;
        *lpcDst = 0;
        return lpcStart;
    }

    if (liRadix == 10)
    {
        lpcDst = IToARecurse(lpcDst, liValue);
    }
    else
    {
        lpcDst = IToARecurse(lpcDst, static_cast<u32>(liValue), liRadix);
    }
    *lpcDst = 0;
    return lpcStart;
}

// ARTIST 0x82BC77F0 (280 B): the 64-bit form of ConvertIToA.
char* ConvertI64ToA(s64 llValue, char* lpcDst, s64 llRadix)
{
    char* lpcStart = lpcDst;
    if (llValue < 0)
    {
        if (llRadix == 10)
        {
            if (llValue == (-9223372036854775807i64 - 1))
            {
                StringCopy(lpcDst, "-9223372036854775808");
                return lpcDst;
            }
            *lpcDst = '-';
            llValue = -llValue;
            ++lpcDst;
        }
    }

    if (llValue == 0)
    {
        lpcDst[0] = '0';
        lpcDst[1] = 0;
        return lpcStart;
    }

    if (llRadix == 10)
    {
        lpcDst = I64ToARecurse(lpcDst, llValue);
    }
    else
    {
        lpcDst = I64ToARecurse(lpcDst, static_cast<u64>(llValue), llRadix);
    }
    *lpcDst = 0;
    return lpcStart;
}

// ARTIST 0x82BC7908 (172 B): hexadecimal; the format selects the digit case ('A'..'F' for HEXFORMAT_CAP = 0, 'a'..'f' otherwise).
char* ConvertXToA(u32 luValue, char* lpcDst, HexFormat leFormat)
{
    char* lpcStart = lpcDst;
    if (luValue == 0)
    {
        *lpcDst = '0';
        ++lpcDst;
        *lpcDst = 0;
        return lpcStart;
    }

    if (leFormat == HEXFORMAT_CAP)
    {
        lpcDst = XToARecurseCap(lpcDst, luValue);
    }
    else
    {
        lpcDst = XToARecurseNoCap(lpcDst, luValue);
    }
    *lpcDst = 0;
    return lpcStart;
}

// ----------------------------------------------------------------------------------------------------------
// The floating-point, 64-bit and formatter half (ARTIST 0x82BC7A08..0x82BC97E4). Names and signatures: the PS3 symbol
// table (GetExpValue(double, double&, int&), ConvertfToARecurse(char*&, double, int, int, int&), ConvertfToA, ConverteToA,
// ConvertEToA, RemoveLeadingZeros(char*), ConvertgToA, VSNPrintFProcessFlags / Alignment / Precision, ConvertAToW,
// WStringLength(const char*), UI64ToARecurse, ConvertUI64ToA, X64ToARecurseCap / NoCap, ConvertX64ToA).
// ----------------------------------------------------------------------------------------------------------

// ARTIST 0x82BC7A08: the value as a mantissa in [1, 10) and a decimal exponent; 0 and 999 when it has none.
void GetExpValue(double ldValue, double& ldMantissa, s32& liExponent)
{
    bool lbNegative = false;
    liExponent = 0;
    if (ldValue < 0.0)
    {
        lbNegative = true;
        ldValue = -ldValue;
    }

    if (ldValue == 0.0)
    {
        ldMantissa = 0.0;
        return;
    }

    // A NaN or an infinity has the top eleven bits, with or without the sign, set (0x82BC7A3C..0x82BC7A70).
    // reinterpret_cast: the bits of the double (stfd / ld, 0x82BC7A3C / 0x82BC7A48).
    const f64 ldBits = ldValue;
    const u64 luBits = *reinterpret_cast<const u64*>(&ldBits);
    if ((luBits & 0xFFE0000000000000ull) == 0xFFE0000000000000ull || (luBits & 0x7FE0000000000000ull) == 0x7FE0000000000000ull)
    {
        ldMantissa = 0.0;
        liExponent = 999;
        return;
    }

    if (ldValue >= 1.0)
    {
        while (ldValue >= 1.0e10)
        {
            ldValue *= 1.0e-10;
            liExponent += 10;
        }
        while (ldValue >= 10.0)
        {
            ldValue *= 0.1;
            ++liExponent;
        }
    }
    else
    {
        while (ldValue <= 1.0e-10)
        {
            ldValue *= 1.0e10;
            liExponent -= 10;
        }
        while (ldValue < 1.0)
        {
            ldValue *= 10.0;
            --liExponent;
        }
    }

    if (liExponent == -312)
    {
        ldMantissa = 0.0;
        liExponent = 999;
        return;
    }

    if (lbNegative)
        ldMantissa = ldValue * -1.0;
    else
        ldMantissa = ldValue;
}

// ARTIST 0x82BC7B80: the digits of a scaled value, most significant first; the carry rounds the last digit up and the
// point is written when the precision runs out. More than 45 digits give up.
char* ConvertfToARecurse(char*& lpcDst, double ldValue, s32 liCarry, s32 liPrecision, s32& liDepth)
{
    --liPrecision;
    ++liDepth;
    if (liDepth > 45)
        return lpcDst;

    s64 llDigit;
    if (ldValue > 9.223372036854775807e18 || ldValue < -9.223372036854775807e18)
    {
        llDigit = 0;
    }
    else
    {
        s64 llValue = static_cast<s64>(ldValue);
        if (llValue < 0)
            llValue = 0;
        llDigit = llValue % 10;
    }

    if (liCarry != 0)
    {
        llDigit += liCarry;
        if (llDigit != 10)
            liCarry = 0;
        else
            llDigit = 0;
    }

    if (ldValue < 10.0 && liPrecision < 0)
    {
        if (llDigit == 0 && liCarry == 1)
        {
            *lpcDst = '1';
            ++lpcDst;
        }
    }
    else
    {
        ConvertfToARecurse(lpcDst, ldValue * 0.1, liCarry, liPrecision, liDepth);
    }

    if (liPrecision == 0)
    {
        *lpcDst = '.';
        ++lpcDst;
    }
    *lpcDst = static_cast<char>('0' + llDigit);
    ++lpcDst;
    return lpcDst;
}

// ARTIST 0x82BC7CC8.
char* ConvertfToA(char* lpcDst, double ldValue, s32 liPrecision)
{
    // reinterpret_cast: the bits of the double (stfd / ld, 0x82BC7CE8 / 0x82BC7CEC). Everything the test of GetExpValue
    // finds except the two infinities.
    const f64 ldBits = ldValue;
    const u64 luBits = *reinterpret_cast<const u64*>(&ldBits);
    if (((luBits & 0xFFE0000000000000ull) == 0xFFE0000000000000ull || (luBits & 0x7FE0000000000000ull) == 0x7FE0000000000000ull)
        && luBits != 0xFFF0000000000000ull && luBits != 0x7FF0000000000000ull)
    {
        *lpcDst = '#';
        ++lpcDst;
        *lpcDst = 'N';
        ++lpcDst;
        *lpcDst = 'A';
        ++lpcDst;
        *lpcDst = 'N';
        ++lpcDst;
        *lpcDst = 0;
        return lpcDst;
    }

    if (ldValue < 0.0)
    {
        ldValue = -ldValue;
        *lpcDst = '-';
        ++lpcDst;
    }

    double ldScale = 1.0;
    for (s32 liIndex = liPrecision; liIndex != 0; --liIndex)
        ldScale *= 10.0;
    ldValue = ldScale * ldValue;

    s32 liCarry = 0;
    const s32 liLastDigit = static_cast<s32>(static_cast<u64>(ldValue * 10.0) % 10);
    if (liLastDigit >= 5)
        liCarry = 1;

    s32 liDepth = 0;
    char* lpcStart = lpcDst;
    lpcDst = ConvertfToARecurse(lpcDst, ldValue, liCarry, liPrecision, liDepth);
    if (liDepth > 45)
    {
        lpcStart[0] = '?';
        if (liPrecision > 0)
        {
            lpcStart[1] = '.';
            for (s32 liIndex = 0; liIndex < liPrecision; ++liIndex)
                lpcStart[liIndex + 2] = '?';
            lpcStart[liPrecision + 2] = 0;
        }
        else
        {
            lpcStart[1] = 0;
        }
    }
    *lpcDst = 0;
    return lpcDst;
}

// The exponent part of the %e, %E and %g forms: 999 marks a value without one.
static char* ConverteToA(char* lpcDst, double ldValue, s32 liPrecision)
{
    double ldMantissa;
    s32 liExponent;
    GetExpValue(ldValue, ldMantissa, liExponent);
    lpcDst = ConvertfToA(lpcDst, ldMantissa, liPrecision);
    *lpcDst = 'e';
    char* lpcExponent = lpcDst + 1;
    if (liExponent == 999)
    {
        lpcExponent[0] = '?';
        lpcExponent[1] = '?';
        lpcExponent[2] = 0;
        return lpcExponent;
    }
    return ConvertIToA(liExponent, lpcExponent, 10);
}

static char* ConvertEToA(char* lpcDst, double ldValue, s32 liPrecision)
{
    double ldMantissa;
    s32 liExponent;
    GetExpValue(ldValue, ldMantissa, liExponent);
    lpcDst = ConvertfToA(lpcDst, ldMantissa, liPrecision);
    *lpcDst = 'E';
    char* lpcExponent = lpcDst + 1;
    if (liExponent == 999)
    {
        lpcExponent[0] = '?';
        lpcExponent[1] = '?';
        lpcExponent[2] = 0;
        return lpcExponent;
    }
    return ConvertIToA(liExponent, lpcExponent, 10);
}

// The zeros at the end of a written number, and the point when nothing is left behind it. (The name is the PS3's.)
inline char* RemoveLeadingZeros(char* lpcEnd)
{
    while (*(lpcEnd - 1) == '0')
    {
        --lpcEnd;
        *lpcEnd = 0;
    }
    if (*(lpcEnd - 1) == '.')
    {
        --lpcEnd;
        *lpcEnd = 0;
    }
    return lpcEnd;
}

// ARTIST 0x82BC7EA8.
void ConvertgToA(char* lpcDst, double ldValue, s32 liPrecision, bool lbCapital)
{
    double ldMantissa;
    s32 liExponent;
    GetExpValue(ldValue, ldMantissa, liExponent);
    if (liExponent >= -4 && liExponent < liPrecision)
    {
        RemoveLeadingZeros(ConvertfToA(lpcDst, ldValue, liPrecision));
        return;
    }

    lpcDst = RemoveLeadingZeros(ConvertfToA(lpcDst, ldMantissa, liPrecision));
    char* lpcExponent = lpcDst + 1;
    char lcExponent = 'E';
    if (!lbCapital)
        lcExponent = 'e';
    *lpcDst = lcExponent;
    if (liExponent == 999)
    {
        lpcExponent[0] = '?';
        lpcExponent[1] = '?';
        lpcExponent[2] = 0;
        return;
    }
    ConvertIToA(liExponent, lpcExponent, 10);
}

// ARTIST 0x82BC7FC8: unsigned 64-bit, base 10.
static char* UI64ToARecurse(char* lpcDst, u64 luValue)
{
    if (luValue > 0)
    {
        lpcDst = UI64ToARecurse(lpcDst, luValue / 10);
        *lpcDst = static_cast<char>('0' + luValue % 10);
        ++lpcDst;
    }
    return lpcDst;
}

static char* ConvertUI64ToA(u64 luValue, char* lpcDst)
{
    char* lpcStart = lpcDst;
    if (luValue == 0)
    {
        lpcDst[0] = '0';
        lpcDst[1] = 0;
        return lpcDst;
    }

    lpcDst = UI64ToARecurse(lpcDst, luValue);
    *lpcDst = 0;
    return lpcStart;
}

// ARTIST 0x82BC8028.
static char* X64ToARecurseCap(char* lpcDst, u64 luValue)
{
    if (luValue > 0)
    {
        lpcDst = X64ToARecurseCap(lpcDst, luValue >> 4);
        if ((luValue & 0xF) < 10)
            *lpcDst = static_cast<char>('0' + (luValue & 0xF));
        else
            *lpcDst = static_cast<char>('A' + (luValue & 0xF) - 10);
        ++lpcDst;
    }
    return lpcDst;
}

// ARTIST 0x82BC8088.
static char* X64ToARecurseNoCap(char* lpcDst, u64 luValue)
{
    if (luValue > 0)
    {
        lpcDst = X64ToARecurseNoCap(lpcDst, luValue >> 4);
        if ((luValue & 0xF) < 10)
            *lpcDst = static_cast<char>('0' + (luValue & 0xF));
        else
            *lpcDst = static_cast<char>('a' + (luValue & 0xF) - 10);
        ++lpcDst;
    }
    return lpcDst;
}

// ARTIST 0x82BC80E8: the 64-bit form of ConvertXToA.
char* ConvertX64ToA(u64 luValue, char* lpcDst, HexFormat leFormat)
{
    char* lpcStart = lpcDst;
    if (luValue == 0)
    {
        *lpcDst = '0';
        ++lpcDst;
        *lpcDst = 0;
        return lpcStart;
    }

    if (leFormat == HEXFORMAT_CAP)
    {
        lpcDst = X64ToARecurseCap(lpcDst, luValue);
    }
    else
    {
        lpcDst = X64ToARecurseNoCap(lpcDst, luValue);
    }
    *lpcDst = 0;
    return lpcStart;
}

inline wchar_t* ConvertAToW(wchar_t* lpwDst, const char* lpcSrc)
{
    wchar_t* lpwOut = lpwDst;
    while (*lpcSrc)
    {
        const char lcChar = *lpcSrc;
        ++lpcSrc;
        *lpwOut = static_cast<unsigned char>(lcChar);
        ++lpwOut;
    }
    *lpwOut = 0;
    return lpwDst;
}

// The length of a wide string handed over as a char pointer (the PS3's WStringLength(const char*)).
inline s32 WStringLength(const char* lpcString)
{
    const wchar_t* lpwString = reinterpret_cast<const wchar_t*>(lpcString);
    s32 liLength = 0;
    while (*lpwString)
    {
        ++lpwString;
        ++liLength;
    }
    return liLength;
}

// The six argument writers of the formatters: three for the bounded one (0x82BC8260, 0x82BC8388, 0x82BC8528; what does
// not fit is counted and dropped), three for the unbounded one (0x82BC86F0, 0x82BC87E0, 0x82BC8948). No build names
// them: ARTIST exports them unnamed and the PS3 expands them. A null argument is written as "(null)".
char* WriteString(char* lpcDst, const char* lpcSrc, u32& luSize, s32& liCount, bool lbWide)
{
    if (lbWide)
    {
        char lacNull[] = "(null)";
        wchar_t lawNull[7];
        ConvertAToW(lawNull, lacNull);
        if (!lpcSrc)
            lpcSrc = reinterpret_cast<const char*>(lawNull);
        const wchar_t* lpwSrc = reinterpret_cast<const wchar_t*>(lpcSrc);
        while (*lpwSrc)
        {
            if (luSize > 0)
            {
                *lpcDst = static_cast<char>(*lpwSrc);
                ++lpcDst;
                --luSize;
            }
            ++lpwSrc;
            ++liCount;
        }
    }
    else
    {
        char lacNull[] = "(null)";
        if (!lpcSrc)
            lpcSrc = lacNull;
        while (*lpcSrc)
        {
            if (luSize > 0)
            {
                *lpcDst = *lpcSrc;
                ++lpcDst;
                --luSize;
            }
            ++lpcSrc;
            ++liCount;
        }
    }
    return lpcDst;
}

char* WriteStringLeft(char* lpcDst, const char* lpcSrc, u32& luSize, s32& liCount, s32 liWidth, bool lbWide)
{
    s32 liLength = 0;
    if (lbWide)
    {
        char lacNull[] = "(null)";
        wchar_t lawNull[7];
        ConvertAToW(lawNull, lacNull);
        if (!lpcSrc)
            lpcSrc = reinterpret_cast<const char*>(lawNull);
        liLength = WStringLength(lpcSrc);
        const wchar_t* lpwSrc = reinterpret_cast<const wchar_t*>(lpcSrc);
        while (*lpwSrc)
        {
            if (luSize > 0)
            {
                *lpcDst = static_cast<char>(*lpwSrc);
                ++lpcDst;
                --luSize;
            }
            ++lpwSrc;
            ++liCount;
        }
    }
    else
    {
        char lacNull[] = "(null)";
        if (!lpcSrc)
            lpcSrc = lacNull;
        while (*lpcSrc)
        {
            if (luSize > 0)
            {
                *lpcDst = *lpcSrc;
                ++lpcDst;
                --luSize;
            }
            ++lpcSrc;
            ++liLength;
            ++liCount;
        }
    }

    const s32 liPadding = liWidth - liLength;
    for (s32 liIndex = 0; liIndex < liPadding; ++liIndex)
    {
        if (luSize > 0)
        {
            *lpcDst = ' ';
            ++lpcDst;
            --luSize;
        }
        ++liCount;
    }
    return lpcDst;
}

char* WriteStringRight(char* lpcDst, const char* lpcSrc, u32& luSize, s32& liCount, s32 liWidth, bool lbWide, bool lbZeroPad)
{
    s32 liLength;
    if (lbWide)
    {
        char lacNull[] = "(null)";
        wchar_t lawNull[7];
        ConvertAToW(lawNull, lacNull);
        if (!lpcSrc)
            lpcSrc = reinterpret_cast<const char*>(lawNull);
        liLength = WStringLength(lpcSrc);
    }
    else
    {
        char lacNull[] = "(null)";
        if (!lpcSrc)
            lpcSrc = lacNull;
        liLength = StringLength(lpcSrc);
    }

    const s32 liPadding = liWidth - liLength;
    for (s32 liIndex = 0; liIndex < liPadding; ++liIndex)
    {
        if (luSize != 0)
        {
            --luSize;
            if (lbZeroPad)
            {
                *lpcDst = '0';
                ++lpcDst;
            }
            else
            {
                *lpcDst = ' ';
                ++lpcDst;
            }
        }
        ++liCount;
    }

    if (lbWide)
    {
        const wchar_t* lpwSrc = reinterpret_cast<const wchar_t*>(lpcSrc);
        while (*lpwSrc)
        {
            if (luSize > 0)
            {
                *lpcDst = static_cast<char>(*lpwSrc);
                ++lpcDst;
                --luSize;
            }
            ++lpwSrc;
            ++liCount;
        }
    }
    else
    {
        while (*lpcSrc)
        {
            if (luSize > 0)
            {
                *lpcDst = *lpcSrc;
                ++lpcDst;
                --luSize;
            }
            ++lpcSrc;
            ++liCount;
        }
    }
    return lpcDst;
}

char* WriteString(char* lpcDst, const char* lpcSrc, s32& liCount, bool lbWide)
{
    if (lbWide)
    {
        char lacNull[] = "(null)";
        wchar_t lawNull[7];
        ConvertAToW(lawNull, lacNull);
        if (!lpcSrc)
            lpcSrc = reinterpret_cast<const char*>(lawNull);
        const wchar_t* lpwSrc = reinterpret_cast<const wchar_t*>(lpcSrc);
        while (*lpwSrc)
        {
            *lpcDst = static_cast<char>(*lpwSrc);
            ++lpwSrc;
            ++lpcDst;
            ++liCount;
        }
    }
    else
    {
        char lacNull[] = "(null)";
        if (!lpcSrc)
            lpcSrc = lacNull;
        while (*lpcSrc)
        {
            *lpcDst = *lpcSrc;
            ++lpcSrc;
            ++lpcDst;
            ++liCount;
        }
    }
    return lpcDst;
}

char* WriteStringLeft(char* lpcDst, const char* lpcSrc, s32& liCount, s32 liWidth, bool lbWide)
{
    s32 liLength;
    if (lbWide)
    {
        char lacNull[] = "(null)";
        wchar_t lawNull[7];
        ConvertAToW(lawNull, lacNull);
        if (!lpcSrc)
            lpcSrc = reinterpret_cast<const char*>(lawNull);
        liLength = WStringLength(lpcSrc);
        const wchar_t* lpwSrc = reinterpret_cast<const wchar_t*>(lpcSrc);
        while (*lpwSrc)
        {
            *lpcDst = static_cast<char>(*lpwSrc);
            ++lpwSrc;
            ++lpcDst;
            ++liCount;
        }
    }
    else
    {
        char lacNull[] = "(null)";
        if (!lpcSrc)
            lpcSrc = lacNull;
        liLength = StringLength(lpcSrc);
        while (*lpcSrc)
        {
            *lpcDst = *lpcSrc;
            ++lpcSrc;
            ++lpcDst;
            ++liCount;
        }
    }

    const s32 liPadding = liWidth - liLength;
    for (s32 liIndex = 0; liIndex < liPadding; ++liIndex)
    {
        *lpcDst = ' ';
        ++lpcDst;
        ++liCount;
    }
    return lpcDst;
}

char* WriteStringRight(char* lpcDst, const char* lpcSrc, s32& liCount, s32 liWidth, bool lbWide, bool lbZeroPad)
{
    s32 liLength;
    if (lbWide)
    {
        char lacNull[] = "(null)";
        wchar_t lawNull[7];
        ConvertAToW(lawNull, lacNull);
        if (!lpcSrc)
            lpcSrc = reinterpret_cast<const char*>(lawNull);
        liLength = WStringLength(lpcSrc);
    }
    else
    {
        char lacNull[] = "(null)";
        if (!lpcSrc)
            lpcSrc = lacNull;
        liLength = StringLength(lpcSrc);
    }

    const s32 liPadding = liWidth - liLength;
    for (s32 liIndex = 0; liIndex < liPadding; ++liIndex)
    {
        char lcPad = '0';
        if (!lbZeroPad)
            lcPad = ' ';
        *lpcDst = lcPad;
        ++lpcDst;
        ++liCount;
    }

    if (lbWide)
    {
        const wchar_t* lpwSrc = reinterpret_cast<const wchar_t*>(lpcSrc);
        while (*lpwSrc)
        {
            *lpcDst = static_cast<char>(*lpwSrc);
            ++lpwSrc;
            ++lpcDst;
            ++liCount;
        }
    }
    else
    {
        while (*lpcSrc)
        {
            *lpcDst = *lpcSrc;
            ++lpcSrc;
            ++lpcDst;
            ++liCount;
        }
    }
    return lpcDst;
}

// The three fields of a conversion specification.
static const char* VSNPrintFProcessFlags(const char* lpcFormat, bool& lbRight, bool& lbZeroPad)
{
    lbZeroPad = false;
    lbRight = true;
    switch (*lpcFormat)
    {
    case ' ':
    case '#':
    case '+':
        ++lpcFormat;
        break;
    case '-':
        lbRight = false;
        ++lpcFormat;
        break;
    case '0':
        lbZeroPad = true;
        ++lpcFormat;
        break;
    }
    return lpcFormat;
}

static const char* VSNPrintFProcessAlignment(const char* lpcFormat, s32& liWidth)
{
    liWidth = 0;
    if (*lpcFormat != '*')
    {
        while (*lpcFormat >= '0' && *lpcFormat <= '9')
        {
            liWidth = liWidth * 10 + *lpcFormat - '0';
            ++lpcFormat;
        }
    }
    else
    {
        liWidth = -1;
        ++lpcFormat;
    }
    return lpcFormat;
}

static const char* VSNPrintFProcessPrecision(const char* lpcFormat, s32& liPrecision)
{
    liPrecision = 6;
    if (*lpcFormat == '.')
    {
        ++lpcFormat;
        liPrecision = 0;
        while (*lpcFormat >= '0' && *lpcFormat <= '9')
        {
            liPrecision = liPrecision * 10 + *lpcFormat - '0';
            ++lpcFormat;
        }
        if (liPrecision > 10)
            liPrecision = 10;
    }
    return lpcFormat;
}

// ARTIST 0x82BC8AC0.
s32 Vsprintf(char* lpcDst, const char* lpcFormat, va_list lvaArgs)
{
    s32 liCount = 0;
    if (lpcFormat)
    {
        while (*lpcFormat)
        {
            if (*lpcFormat == '%')
            {
                bool lbRight;
                bool lbZeroPad;
                s32 liWidth;
                s32 liPrecision;
                lpcFormat = VSNPrintFProcessFlags(lpcFormat + 1, lbRight, lbZeroPad);
                lpcFormat = VSNPrintFProcessAlignment(lpcFormat, liWidth);
                if (liWidth == -1)
                    liWidth = va_arg(lvaArgs, s32);
                lpcFormat = VSNPrintFProcessPrecision(lpcFormat, liPrecision);

                bool lb64Bit = false;
                if (*lpcFormat == 'I')
                {
                    ++lpcFormat;
                    if (*lpcFormat == '6')
                    {
                        ++lpcFormat;
                        if (*lpcFormat == '4')
                        {
                            ++lpcFormat;
                            lb64Bit = true;
                        }
                    }
                }

                char lacBuffer[128];
                bool lbWrite = true;
                bool lbZeros = false;
                bool lbWide = false;
                const char* lpcString = 0;
                switch (*lpcFormat)
                {
                case 'c':
                    lacBuffer[0] = static_cast<char>(va_arg(lvaArgs, s32));
                    lacBuffer[1] = 0;
                    lpcString = lacBuffer;
                    break;

                case 'd':
                case 'i':
                    if (!lb64Bit)
                    {
                        s32 liValue = va_arg(lvaArgs, s32);
                        if (lbZeroPad && lbRight && liWidth > 0 && liValue < 0)
                        {
                            *lpcDst = '-';
                            ++lpcDst;
                            ++liCount;
                            liValue = -liValue;
                            --liWidth;
                        }
                        ConvertIToA(liValue, lacBuffer, 10);
                    }
                    else
                    {
                        s64 llValue = va_arg(lvaArgs, s64);
                        if (lbZeroPad && lbRight && liWidth > 0 && llValue < 0)
                        {
                            *lpcDst = '-';
                            ++lpcDst;
                            ++liCount;
                            llValue = -llValue;
                            --liWidth;
                        }
                        ConvertI64ToA(llValue, lacBuffer, 10);
                    }
                    lpcString = lacBuffer;
                    lbZeros = lbZeroPad;
                    break;

                case 'f':
                    ConvertfToA(lacBuffer, va_arg(lvaArgs, double), liPrecision);
                    lpcString = lacBuffer;
                    break;

                case 'e':
                    ConverteToA(lacBuffer, va_arg(lvaArgs, double), liPrecision);
                    lpcString = lacBuffer;
                    break;

                case 'E':
                    ConvertEToA(lacBuffer, va_arg(lvaArgs, double), liPrecision);
                    lpcString = lacBuffer;
                    break;

                case 'g':
                    ConvertgToA(lacBuffer, va_arg(lvaArgs, double), liPrecision, false);
                    lpcString = lacBuffer;
                    break;

                case 'G':
                    ConvertgToA(lacBuffer, va_arg(lvaArgs, double), liPrecision, true);
                    lpcString = lacBuffer;
                    break;

                case 'n':
                    *va_arg(lvaArgs, s32*) = liCount;
                    lbWrite = false;
                    break;

                case 'o':
                    ConvertIToA(va_arg(lvaArgs, s32), lacBuffer, 8);
                    lpcString = lacBuffer;
                    lbZeros = lbZeroPad;
                    break;

                case 'p':
                {
                    ConvertXToA(va_arg(lvaArgs, u32), lacBuffer, HEXFORMAT_CAP);
                    const s32 liLength = StringLength(lacBuffer);
                    if (liLength < 8)
                    {
                        const s32 liShift = 8 - liLength;
                        for (s32 liIndex = liLength; liIndex >= 0; --liIndex)
                            lacBuffer[liIndex + liShift] = lacBuffer[liIndex];
                        for (s32 liIndex = 0; liIndex < liShift; ++liIndex)
                            lacBuffer[liIndex] = '0';
                    }
                    lpcString = lacBuffer;
                    break;
                }

                case 'S':
                    lpcString = va_arg(lvaArgs, const char*);
                    lbZeros = lbZeroPad;
                    lbWide = true;
                    break;

                case 's':
                    lpcString = va_arg(lvaArgs, const char*);
                    lbZeros = lbZeroPad;
                    break;

                case 'u':
                    if (!lb64Bit)
                        ConvertI64ToA(va_arg(lvaArgs, u32), lacBuffer, 10);
                    else
                        ConvertUI64ToA(va_arg(lvaArgs, u64), lacBuffer);
                    lpcString = lacBuffer;
                    lbZeros = lbZeroPad;
                    break;

                case 'x':
                    if (!lb64Bit)
                        ConvertXToA(va_arg(lvaArgs, u32), lacBuffer, HEXFORMAT_NOCAP);
                    else
                        ConvertX64ToA(va_arg(lvaArgs, u64), lacBuffer, HEXFORMAT_NOCAP);
                    lpcString = lacBuffer;
                    lbZeros = lbZeroPad;
                    break;

                case 'X':
                    if (!lb64Bit)
                        ConvertXToA(va_arg(lvaArgs, u32), lacBuffer, HEXFORMAT_CAP);
                    else
                        ConvertX64ToA(va_arg(lvaArgs, u64), lacBuffer, HEXFORMAT_CAP);
                    lpcString = lacBuffer;
                    lbZeros = lbZeroPad;
                    break;

                case '%':
                    *lpcDst = '%';
                    ++lpcDst;
                    ++liCount;
                    lbWrite = false;
                    break;

                default:
                    lpcString = va_arg(lvaArgs, const char*);
                    lbWrite = false;
                    break;
                }

                if (*lpcFormat)
                    ++lpcFormat;

                if (lbWrite)
                {
                    if (liWidth == 0)
                        lpcDst = WriteString(lpcDst, lpcString, liCount, lbWide);
                    else if (lbRight)
                        lpcDst = WriteStringRight(lpcDst, lpcString, liCount, liWidth, lbWide, lbZeros);
                    else
                        lpcDst = WriteStringLeft(lpcDst, lpcString, liCount, liWidth, lbWide);
                }
            }
            else
            {
                *lpcDst = *lpcFormat;
                ++lpcFormat;
                ++lpcDst;
                ++liCount;
            }
        }
    }

    *lpcDst = 0;
    return liCount;
}

// ARTIST 0x82BC9120: the bounded formatter; -1 when the text does not fit.
s32 Vsnprintf(char* lpcDst, u32 luSize, const char* lpcFormat, va_list lvaArgs)
{
    s32 liCount = 0;
    const s32 liMaxSize = static_cast<s32>(luSize);
    if (luSize == 0)
        return -1;

    if (lpcFormat)
    {
        --luSize;
        while (*lpcFormat && luSize != 0)
        {
            if (*lpcFormat == '%')
            {
                bool lbRight;
                bool lbZeroPad;
                s32 liWidth;
                s32 liPrecision;
                lpcFormat = VSNPrintFProcessFlags(lpcFormat + 1, lbRight, lbZeroPad);
                lpcFormat = VSNPrintFProcessAlignment(lpcFormat, liWidth);
                // ARTIST 0x82BC91F0..0x82BC91FC reads no argument for a '*' width here, unlike Vsprintf (0x82BC8BA8).
                lpcFormat = VSNPrintFProcessPrecision(lpcFormat, liPrecision);

                bool lb64Bit = false;
                if (*lpcFormat == 'I')
                {
                    ++lpcFormat;
                    if (*lpcFormat == '6')
                    {
                        ++lpcFormat;
                        if (*lpcFormat == '4')
                        {
                            ++lpcFormat;
                            lb64Bit = true;
                        }
                    }
                }

                char lacBuffer[128];
                bool lbWrite = true;
                bool lbWide = false;
                bool lbZeros = false;
                const char* lpcString = 0;
                switch (*lpcFormat)
                {
                case 'c':
                    lacBuffer[0] = static_cast<char>(va_arg(lvaArgs, s32));
                    lacBuffer[1] = 0;
                    lpcString = lacBuffer;
                    break;

                case 'd':
                case 'i':
                    if (!lb64Bit)
                    {
                        s32 liValue = va_arg(lvaArgs, s32);
                        if (lbZeroPad && lbRight && liWidth > 0 && liValue < 0 && luSize > 0)
                        {
                            *lpcDst = '-';
                            ++lpcDst;
                            ++liCount;
                            --luSize;
                            liValue = -liValue;
                            --liWidth;
                        }
                        ConvertIToA(liValue, lacBuffer, 10);
                    }
                    else
                    {
                        s64 llValue = va_arg(lvaArgs, s64);
                        if (lbZeroPad && lbRight && liWidth > 0 && llValue < 0 && luSize > 0)
                        {
                            *lpcDst = '-';
                            ++lpcDst;
                            ++liCount;
                            --luSize;
                            llValue = -llValue;
                            --liWidth;
                        }
                        ConvertI64ToA(llValue, lacBuffer, 10);
                    }
                    lpcString = lacBuffer;
                    lbZeros = lbZeroPad;
                    break;

                case 'f':
                    ConvertfToA(lacBuffer, va_arg(lvaArgs, double), liPrecision);
                    lpcString = lacBuffer;
                    break;

                case 'e':
                    ConverteToA(lacBuffer, va_arg(lvaArgs, double), liPrecision);
                    lpcString = lacBuffer;
                    break;

                case 'E':
                    ConvertEToA(lacBuffer, va_arg(lvaArgs, double), liPrecision);
                    lpcString = lacBuffer;
                    break;

                case 'g':
                    ConvertgToA(lacBuffer, va_arg(lvaArgs, double), liPrecision, false);
                    lpcString = lacBuffer;
                    break;

                case 'G':
                    ConvertgToA(lacBuffer, va_arg(lvaArgs, double), liPrecision, true);
                    lpcString = lacBuffer;
                    break;

                case 'n':
                    *va_arg(lvaArgs, s32*) = liCount;
                    lbWrite = false;
                    break;

                case 'o':
                    ConvertIToA(va_arg(lvaArgs, s32), lacBuffer, 8);
                    lpcString = lacBuffer;
                    lbZeros = lbZeroPad;
                    break;

                case 'p':
                {
                    ConvertXToA(va_arg(lvaArgs, u32), lacBuffer, HEXFORMAT_CAP);
                    const s32 liLength = StringLength(lacBuffer);
                    if (liLength < 8)
                    {
                        const s32 liShift = 8 - liLength;
                        for (s32 liIndex = liLength; liIndex >= 0; --liIndex)
                            lacBuffer[liIndex + liShift] = lacBuffer[liIndex];
                        for (s32 liIndex = 0; liIndex < liShift; ++liIndex)
                            lacBuffer[liIndex] = '0';
                    }
                    lpcString = lacBuffer;
                    break;
                }

                case 'S':
                    lpcString = va_arg(lvaArgs, const char*);
                    lbZeros = lbZeroPad;
                    lbWide = true;
                    break;

                case 's':
                    lpcString = va_arg(lvaArgs, const char*);
                    lbZeros = lbZeroPad;
                    break;

                case 'u':
                    if (!lb64Bit)
                        ConvertI64ToA(va_arg(lvaArgs, u32), lacBuffer, 10);
                    else
                        ConvertUI64ToA(va_arg(lvaArgs, u64), lacBuffer);
                    lpcString = lacBuffer;
                    lbZeros = lbZeroPad;
                    break;

                case 'x':
                    if (!lb64Bit)
                        ConvertXToA(va_arg(lvaArgs, u32), lacBuffer, HEXFORMAT_NOCAP);
                    else
                        ConvertX64ToA(va_arg(lvaArgs, u64), lacBuffer, HEXFORMAT_NOCAP);
                    lpcString = lacBuffer;
                    lbZeros = lbZeroPad;
                    break;

                case 'X':
                    if (!lb64Bit)
                        ConvertXToA(va_arg(lvaArgs, u32), lacBuffer, HEXFORMAT_CAP);
                    else
                        ConvertX64ToA(va_arg(lvaArgs, u64), lacBuffer, HEXFORMAT_CAP);
                    lpcString = lacBuffer;
                    lbZeros = lbZeroPad;
                    break;

                case '%':
                    *lpcDst = '%';
                    ++lpcDst;
                    ++liCount;
                    --luSize;
                    lbWrite = false;
                    break;

                default:
                    lpcString = va_arg(lvaArgs, const char*);
                    lbWrite = false;
                    break;
                }

                if (*lpcFormat)
                    ++lpcFormat;

                if (lbWrite)
                {
                    if (liWidth == 0)
                        lpcDst = WriteString(lpcDst, lpcString, luSize, liCount, lbWide);
                    else if (lbRight)
                        lpcDst = WriteStringRight(lpcDst, lpcString, luSize, liCount, liWidth, lbWide, lbZeros);
                    else
                        lpcDst = WriteStringLeft(lpcDst, lpcString, luSize, liCount, liWidth, lbWide);

                    if (liMaxSize < liCount)
                    {
                        liCount = -1;
                        break;
                    }
                }
            }
            else
            {
                *lpcDst = *lpcFormat;
                ++lpcFormat;
                ++lpcDst;
                ++liCount;
                --luSize;
            }
        }
    }

    *lpcDst = 0;
    if (*lpcFormat != 0 || luSize == 0)
        liCount = -1;
    return liCount;
}

// The bounded formatter's variadic face.
s32 Snprintf(char* lpcDst, u32 luSize, const char* lpcFormat, ...)
{
    va_list lvaArgs;
    va_start(lvaArgs, lpcFormat);
    const s32 liWritten = Vsnprintf(lpcDst, luSize, lpcFormat, lvaArgs);
    va_end(lvaArgs);
    return liWritten;
}

} // namespace stdc
} // namespace core
} // namespace rw
