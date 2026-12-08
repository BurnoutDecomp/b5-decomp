// Canonical RenderWare SDK home for the rwcore standard-C wrappers
// (EARenderWare rwcore, rw/core/stdc/stdc.cpp). Bodies reconstructed from the
// Burnout X360 image; see rw/core/stdc/stdc.h for the per-entry-point contracts.
//
// SCOPE NOTE: the integer/hex formatters (ConvertIToA / ConvertXToA)
// are DECLARATION-ONLY in the header. Their console bodies dispatch into private rwcore
// recursive digit-emit helpers and float/field-padding routines that are not part
// of this class' function set and have not been reconstructed; reconstructing the
// bodies here would require fabricating those callees, so they are intentionally
// left undefined (the per-TU `cl /c` gate is compile-only and does not link).
// This file homes the fourteen self-contained mem*/string* primitives, each
// matched against its disassembly, plus Vsprintf / Vsnprintf / Snprintf / StringCopy
// as the CRT wrappers their own header contracts describe -- see the FLAGs on those
// bodies.

#include "rw/core/stdc/stdc.h"

#include <cstdio>    // ::vsprintf (the Vsprintf wrapper below)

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

    // 16-byte block.
    while (luSize >= 0x10)
    {
        u32* lpWord = static_cast<u32*>(lpDst);
        lpWord[0] = luValue;
        luSize -= 16;
        lpWord[1] = luValue;
        lpWord[2] = luValue;
        lpWord[3] = luValue;
        lpDst = static_cast<u8*>(lpDst) + 16;
    }

    // 4-byte block.
    while (luSize >= 4)
    {
        // ARTIST 0x82BC7168 stores a word at the still-aligned cursor.
        *static_cast<u32*>(lpDst) = luValue;
        luSize -= 4;
        lpDst = static_cast<u8*>(lpDst) + 4;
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
            while (luSize >= 0x10)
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

// ---------------------------------------------------------------------------
// Vsprintf -- the vararg formatter (0x82BC3728). See the SCOPE NOTE at the top of
// this file: the X360 body is rwcore's own printf engine (a recursive digit-emit
// helper plus float/field-padding routines that are not in this class' function
// set), so it is NOT transcribed here.
//
// This is the header's documented contract -- "vsprintf wrapper: format lpcFormat
// with the variadic args in lvaArgs into lpcDst, returning the number of characters
// written" -- expressed as the C library call it wraps. That is the same rule the
// project applies to every other vendor SDK entry point whose real implementation
// is a standard-library equivalent: use the library, do not fabricate the engine.
//
// FLAG (formatting fidelity): rwcore's own engine and the CRT's can differ on
// corner cases (%f digit counts, %p spelling, non-standard conversions). The two
// call sites in this tree -- ICEMath::StringPrintf and ICEFileHandler::FilePrintf
// -- format debug/diagnostic text only, so a divergence is cosmetic, not
// behavioural. Revisit if a gameplay path ever formats through here.
s32 Vsprintf(char* lpcDst, const char* lpcFormat, va_list lvaArgs)
{
#if defined(_MSC_VER)
#pragma warning(suppress : 4996)   // vsprintf is the exact unbounded contract here
    return static_cast<s32>(::vsprintf(lpcDst, lpcFormat, lvaArgs));
#else
    return static_cast<s32>(::vsprintf(lpcDst, lpcFormat, lvaArgs));
#endif
}

// ---------------------------------------------------------------------------
// Vsnprintf -- the bounded vararg formatter. Same story as Vsprintf
// above: the console body is rwcore's own printf engine, which is not in this class'
// function set, so this is the header's documented contract -- "like Vsprintf, but
// bounded to liSize bytes of lpcDst" -- expressed as the C library call it wraps.
//
// FLAG (formatting fidelity): as for Vsprintf, rwcore's engine and the CRT's can
// differ on corner cases. The call sites -- ICERender::ScrPrintfArg and the ICE
// widget info list -- format on-screen debug text into fixed stack buffers, so a
// divergence is cosmetic. FLAG (truncation return): the CRT's vsnprintf returns the
// length the formatted text WOULD have had; both call sites ignore the return value.
#if defined(_XBOX)
// ARTIST Snprintf calls this entry point even when the CRT fallback can inline.
__declspec(noinline)
#endif
s32 Vsnprintf(char* lpcDst, s32 liSize, const char* lpcFormat, va_list lvaArgs)
{
    return static_cast<s32>(::vsnprintf(lpcDst, static_cast<size_t>(liSize), lpcFormat, lvaArgs));
}

// ---------------------------------------------------------------------------
// Snprintf -- the bounded vararg formatter's variadic face. The console body is the
// same rwcore printf engine Vsnprintf reaches, entered through the vararg prologue,
// so it is expressed here the way the rest of this family is: the header's contract,
// routed through the va_list sibling one line above. The two FLAGs on Vsnprintf
// (formatting fidelity, truncation return) carry over unchanged; its one in-tree
// caller, ICEAuthor::SaveTake, formats a take guid as decimal text and ignores the
// return.
s32 Snprintf(char* lpcDst, s32 liSize, const char* lpcFormat, ...)
{
    va_list lvaArgs;
    va_start(lvaArgs, lpcFormat);
    const s32 liWritten = Vsnprintf(lpcDst, liSize, lpcFormat, lvaArgs);
    va_end(lvaArgs);
    return liWritten;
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
    if (luValue != 0)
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
    if (luValue != 0)
    {
        lpcDst = XToARecurseCap(lpcDst, luValue >> 4);
        const u32 luDigit = luValue & 0xF;
        *lpcDst = static_cast<char>((luDigit < 10) ? ('0' + luDigit) : ('A' + luDigit - 10));
        ++lpcDst;
    }
    return lpcDst;
}

// ARTIST 0x82BC75F8: hexadecimal, lower-case digits.
static char* XToARecurseNoCap(char* lpcDst, u32 luValue)
{
    if (luValue != 0)
    {
        lpcDst = XToARecurseNoCap(lpcDst, luValue >> 4);
        const u32 luDigit = luValue & 0xF;
        *lpcDst = static_cast<char>((luDigit < 10) ? ('0' + luDigit) : ('a' + luDigit - 10));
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
        lpcDst[0] = '0';
        lpcDst[1] = 0;
        return lpcDst;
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

} // namespace stdc
} // namespace core
} // namespace rw
