#ifndef CGS_UNICODE_H
#define CGS_UNICODE_H

#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"

#include <cstring>

#define CGS_ARTIST_UNICODE_H_FILE "..\\..\\..\\GameShared\\GameClasses\\Fonts/CgsUnicode.h"

namespace CgsUnicode
{
    // The project's UTF-8 code-unit type (DWARF CgsUnicode.h:85 `typedef uint8_t CgsUtf8`).
    // Text buffers and string pointers throughout the GUI are CgsUtf8*/CgsUtf8[].
    typedef u8 CgsUtf8;

    // The project's UTF-16 code-unit type (DWARF). Used by UnicodeBuffer::Convert(const CgsUtf16*).
    typedef u16 CgsUtf16;

    // DWARF CgsUnicode.h:33.
    typedef u32 CgsUtf32;

    // DecFIGS CgsUnicode.h:68-69 and ARTIST 0x8283560C-0x82835610.
    const u8 KU_TRAILING_BYTE_MASK = 0xC0;
    const u8 KU_TRAILING_BYTE = 0x80;

    // DecFIGS CgsUnicode.h:88/:109. ARTIST tables at 0x820D1710/0x820D1810
    // and 0x820DE3C8/0x820DE4C8 hold identical bytes.
    const u8 KAU_TRAILING_BYTE_COUNT[256] =
    {
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255,
        255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255,
        255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255,
        255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255,
        1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
        1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
        2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2,
        3, 3, 3, 3, 3, 3, 3, 3, 255, 255, 255, 255, 255, 255, 255, 255,
    };

    const u32 KAUTF32_OFFSETS_FROM_UTF8[6] =
    {
        0x00000000u, 0x00003080u, 0x000E2080u, 0x03C82080u, 0xFA082080u, 0x82082080u
    };

    // The lead-byte marks. DecFIGS lists them at CgsUnicode.cpp:42; every ARTIST unity that includes this header holds its own
    // copy right behind the offsets table (0x820DE4E0 font, 0x820E8BB0 network, 0x82029CE0 game state), so they stand here.
    const CgsUtf8 KAUTF8_FIRST_BYTE_MARK[7] = { 0x00, 0x00, 0xC0, 0xE0, 0xF0, 0xF8, 0xFC };
    const u32 KUTF32_MAX_UTF16 = 0xFFFFu; // ARTIST 0x827E6D10 and 0x82835A9C.

    // Scratch buffer that renders a scalar/string/bool into UTF-8 text for the Print<...> string
    // formatters (LegacySrc CgsUnicode.h + DWARF CgsUnicode.h:132). Layout is DWARF-authoritative:
    // maBuffer is the first instance member (offset 0), so a UnicodeBuffer* aliases its buffer.
    class UnicodeBuffer
    {
    public:
        void Construct();
        void Reset();

        void Convert(s32 liInteger);
        void Convert(f32 lfFloat);
        void Convert(const CgsUtf8* lUtf8String);            // CgsUnicode.h:153  X360 0x82443380 (this batch)
        void Convert(const CgsUtf16* lUtf16String);          // CgsUnicode.h:157 (X360 out-of-batch)
        void Convert(bool lbBool);                           // CgsUnicode.h:161 (X360 out-of-batch)

        // CgsUnicode.h:165 -- header-inline accessor on the console (maBuffer is the
        // first member, offset 0; the Print<> formatters read the staged text through it).
        const CgsUtf8* GetBuffer() { return maBuffer; }

        void SetThousandsSeparator(const CgsUtf8* lUtf8ThousandsSeparator);  // :169
        void SetDecimalPointCharacter(const CgsUtf8* lUtf8DecimalPointChar); // :173
        void SetDecimalPlaces(u8 luDecimalPlaces);    // :177
        void SetMinimumDigits(u8 luMinimumDigits);    // :181
        static void SetTrueString(CgsUtf8* lUtf8TrueString); // :185
        static void SetFalseString(CgsUtf8* lUtf8FalseString);// :189

    private:
        CgsUtf8 maBuffer[256];                    // CgsUnicode.h:195  KU_UNICODE_BUFFER_SIZE=256, offset 0
        CgsUtf8 maUtf8ThousandsSeparator[4];      // CgsUnicode.h:196
        CgsUtf8 maUtf8DecimalPointCharacter[4];   // CgsUnicode.h:197
        u8      muDecimalPlaces;                  // CgsUnicode.h:199
        u8      muMinimumDigits;                  // CgsUnicode.h:200

        static CgsUtf8 maUtf8TrueString[16];      // CgsUnicode.h:192
        static CgsUtf8 maUtf8FalseString[16];     // CgsUnicode.h:193
    };

    // Convert a whole NUL-terminated UTF-8 string into the caller's UTF-16 buffer (validates
    // the source with IsValidUtf8String first, asserting on failure), returning the written NUL.
    // X360 ARTIST 0x82835828 (from the register shapes: r3 = source UTF-8, r4 = target
    // UTF-16). Declared here in its canonical home; the body is its own TU
    // (GameShared/GameClasses/Fonts/CgsUnicode.cpp). Used by CgsGui::SaveLoadSystem::
    // CardRemoved to stage the XShowMessageBoxUI title/text/button strings.
    CgsUtf16* ConvertUtf8ToUtf16(const CgsUtf8* lpUtf8String, CgsUtf16* lpUtf16String);

    // DecFIGS CgsUnicode.cpp:671-735 (PS3 0xB4BE98), its declaration and locals (:675..:678) from the DWARF. Header-inline in
    // ARTIST: 44 units hold the lead-byte marks only this body reads, and no unit emits it.
    // FLAG: PS3 also asserts at :698 on a value above 0x1FFFFF, which a CgsUtf16 never holds; no build at hand
    // still has the message text, so the assert is left out here.
    inline CgsUtf8* ConvertUtf16ToUtf8(const CgsUtf16* lpUtf16Source, CgsUtf8* lpUtf8Target)
    {
        while (*lpUtf16Source != 0)
        {
            CgsUtf32 lUtf32Char = *lpUtf16Source++;
            u8 luBytes = 0;
            const CgsUtf32 lUtf32ByteMask = 0xBF;
            const CgsUtf32 lUtf32ByteMark = 0x80;

            if (lUtf32Char <= 0x7F)
            {
                luBytes = 1;
            }
            else if (lUtf32Char <= 0x7FF)
            {
                luBytes = 2;
            }
            else if (lUtf32Char <= 0xFFFF)
            {
                luBytes = 3;
            }
            else if (lUtf32Char <= 0x1FFFFF)
            {
                luBytes = 4;
            }

            lpUtf8Target += luBytes;
            switch (luBytes)
            {
                case 4:
                    *--lpUtf8Target = static_cast<CgsUtf8>((lUtf32Char | lUtf32ByteMark) & lUtf32ByteMask);
                    lUtf32Char >>= 6;
                    // fall through
                case 3:
                    *--lpUtf8Target = static_cast<CgsUtf8>((lUtf32Char | lUtf32ByteMark) & lUtf32ByteMask);
                    lUtf32Char >>= 6;
                    // fall through
                case 2:
                    *--lpUtf8Target = static_cast<CgsUtf8>((lUtf32Char | lUtf32ByteMark) & lUtf32ByteMask);
                    lUtf32Char >>= 6;
                    // fall through
                case 1:
                    *--lpUtf8Target = static_cast<CgsUtf8>(lUtf32Char | KAUTF8_FIRST_BYTE_MARK[luBytes]);
            }
            lpUtf8Target += luBytes;
        }

        *lpUtf8Target = 0;
        return lpUtf8Target;
    }

    // True iff the string is empty or contains only single-byte (ASCII, high-bit-clear) UTF-8
    // characters up to its NUL terminator. X360 ARTIST 0x824EA850 (DWARF CgsUnicode.h:828
    // `bool IsSingleByteUtf8(const CgsUtf8*)`; assigned symbol name IsSingleByteOnlyUtf8String).
    // Used by BrnGui::GuiModule::Update.
    bool IsSingleByteOnlyUtf8String(const CgsUtf8* lpUtf8String);

    // Validate the UTF-8 character at lpUtf8Char: its lead byte must be a valid lead and be
    // followed by the right number of continuation (10xxxxxx) bytes. X360 ARTIST 0x82834D10.
    // Returns 1 (valid / NUL) or 0 (invalid). Used by IsValidUtf8String.
    bool IsValidUtf8Character(const u8* lpUtf8Char);

    // DWARF CgsUnicode.h:905-908, and ARTIST 0x827E6B08: header-inline conversion.
    inline CgsUtf16 ConvertUtf8CharToUtf16Char(const CgsUtf8* lpUtf8Char)
    {
        // ARTIST 0x827E6B98 / 0x827E6BC8 select the signed 32-bit stream overload.
        CGS_ASSERT_STREAM_AT(IsValidUtf8Character(lpUtf8Char),
            "Invalid UTF8 Character " << *lpUtf8Char << " at "
            << CgsDev::E_PRINTMODE_HEX << reinterpret_cast<s32>(lpUtf8Char),
            CGS_ARTIST_UNICODE_H_FILE, 955);
        u32 lUtf32Char = 0;
        const u8 luExtraBytes = KAU_TRAILING_BYTE_COUNT[*lpUtf8Char];
        CGS_ASSERT_STREAM_AT(luExtraBytes != 255,
            "Character supplied is not a valid start UTF8 character (" << *lpUtf8Char << ")",
            CGS_ARTIST_UNICODE_H_FILE, 958);
        CGS_ASSERT_AT(luExtraBytes < 4, "luExtraBytes < 4", CGS_ARTIST_UNICODE_H_FILE, 959);
        switch (luExtraBytes)
        {
        case 3: lUtf32Char += *lpUtf8Char++; lUtf32Char <<= 6; // Fall through.
        case 2: lUtf32Char += *lpUtf8Char++; lUtf32Char <<= 6; // Fall through.
        case 1: lUtf32Char += *lpUtf8Char++; lUtf32Char <<= 6; // Fall through.
        case 0: lUtf32Char += *lpUtf8Char; break;
        default: break;
        }
        lUtf32Char -= KAUTF32_OFFSETS_FROM_UTF8[luExtraBytes];
        CGS_ASSERT_AT(lUtf32Char <= KUTF32_MAX_UTF16, "lUtf32Char <= KUTF32_MAX_UTF16",
            CGS_ARTIST_UNICODE_H_FILE, 990);
        return static_cast<CgsUtf16>(lUtf32Char);
    }

    // ARTIST 0x827E6A28, header line 914. Decode the lead byte before advancing.
    inline const CgsUtf8* IncrementUtf8Pointer(const CgsUtf8* lpUtf8Char)
    {
        CGS_ASSERT_STREAM_AT(KAU_TRAILING_BYTE_COUNT[*lpUtf8Char] != 255,
            "Character supplied is not a valid start UTF8 character (" << *lpUtf8Char << ")",
            CGS_ARTIST_UNICODE_H_FILE, 914);
        return lpUtf8Char + KAU_TRAILING_BYTE_COUNT[*lpUtf8Char] + 1;
    }

    // DecFIGS CgsUnicode.h:446. ARTIST Font::GetStringStartAndEnd inlines
    // this at 0x82835564, 0x828355BC and 0x82835604.
    inline const CgsUtf8* DecrementUtf8Pointer(const CgsUtf8** lppUtf8StringPointer)
    {
        do
        {
            --*lppUtf8StringPointer;
        }
        while ((**lppUtf8StringPointer & KU_TRAILING_BYTE_MASK) == KU_TRAILING_BYTE);
        return *lppUtf8StringPointer;
    }

    // Byte length of a NUL-terminated UTF-8 string (X360 CgsUnicode.cpp:108; DWARF
    // uint32_t ByteLength(const UnicodeBuffer::CgsUtf8*)). Declared here in its canonical
    // home; the body is its own TU. Used by CgsResource::LanguageResourceType's serialised
    // descriptor (string-table size).
    u32 ByteLength(const u8* lpUtf8String);

    // [gateui r5] ADDITIVE GROW. CHARACTER (not byte) length of a NUL-terminated UTF-8 string:
    // every byte that is not a 10xxxxxx continuation byte counts as one character, so it is
    // ByteLength's multi-byte-aware sibling. X360 ARTIST 0x828357A0; it opens with its own
    // "IsValidUtf8String(lpUtf8String)" assert (CgsUnicode.cpp:77). Reached from the
    // LanguageManager separator setters, whose tripwires read
    // "StringLength(lUtf8ThousandsSeparator) <= 1" (CgsUnicode.h:598 / :617 on the console --
    // those two lines are the header-inline UnicodeBuffer::SetThousandsSeparator /
    // SetDecimalPointCharacter, folded into every Format*String leaf that sets a separator).
    // Body in CgsUnicode.cpp.
    s32 StringLength(const CgsUtf8* lpUtf8String);

    // Validate a whole NUL-terminated UTF-8 string (every character valid). X360 ARTIST
    // 0x82834EA0. Returns 1 (empty / all valid) or 0. Used by CgsAptString::Prepare's
    // string-validity assert.
    bool IsValidUtf8String(const u8* lpUtf8String);

    // Copy lpUtf8SourceString into lpUtf8TargetString, NUL-terminating, never writing past
    // lnMaxTargetStringLength bytes and never truncating in the middle of a multi-byte UTF-8
    // character (backs up to the last leading byte when the cap is hit). Returns the target.
    // X360 ARTIST 0x82834478. Used by CgsAptString::Prepare to copy the resolved text into the
    // caller's buffer.
    CgsUtf8* CopyN(CgsUtf8* lpUtf8TargetString, const CgsUtf8* lpUtf8SourceString,
                   s32 lnMaxTargetStringLength);

    // Uppercasing copy: as CopyN, but each plain-ASCII lowercase byte (no high bit,
    // 'a'..'z') is uppercased in flight; multi-byte UTF-8 sequences pass through
    // untouched. Returns the write cursor (the target's NUL). X360 ARTIST 0x82834638
    // (LanguageManager::FormatText's E_FORMAT_ID_LOOKUP_UPPER branch). Body in
    // CgsUnicode.cpp.
    CgsUtf8* ToUpperN(CgsUtf8* lpUtf8TargetString, const CgsUtf8* lpUtf8SourceString,
                      s32 lnMaxTargetStringLength);

    // ADDITIVE GROW (BrnNetworkLoginManagerBase TU): unbounded copy of a NUL-terminated UTF-8
    // string into lpUtf8TargetString, returning a pointer to the written NUL terminator (stpcpy
    // semantics -- the X360 body advances and returns the target register, so the result points at
    // the end, NOT the original target). X360 reaches it from BrnNetwork::LoginManagerBase::
    // UpdateDownloadingTOS (CgsUnicode::Copy(mpTOS, downloadBuffer)) to copy the freshly-downloaded
    // terms-of-service text into the manager's buffer. Body in CgsUnicode.cpp (X360 0x82834448).
    CgsUtf8* Copy(CgsUtf8* lpUtf8TargetString, const CgsUtf8* lpUtf8SourceString);

    // NUL-terminate lpUtf8String within lnMaxTargetLength bytes without splitting a multi-byte
    // UTF-8 character (backs up to the last lead byte). Returns the target. Body lives in
    // CgsUnicode.cpp's own TU. Used by GuiHudMessage::GetParam after SnPrintf.
    CgsUtf8* SafelyTerminate(CgsUtf8* lpUtf8String, s32 lnMaxTargetLength);

    // Copy the source into the target substituting each "%<digit>" positional marker with the
    // matching argument string (%1 == lppUtf8Arguments[0]); capped at lnTargetStringSize bytes,
    // never splitting a multi-byte UTF-8 character at the cap. Returns the terminator position.
    // X360 ARTIST 0x82834AF0 (the ledger spells it CgsUnicode::_Print). Used by the
    // LanguageManager positional formatters (FormatTextV / Obsolete_FormatTextByArray) and the
    // Print<...> per-arity formatters below (a CgsUtf8** argument array converts by
    // qualification to the const* const* parameter).
    CgsUtf8* _Print(CgsUtf8* lpUtf8TargetString, const CgsUtf8* lpUtf8SourceString,
                    s32 lnTargetStringSize, const CgsUtf8* const* lppUtf8Arguments,
                    u8 luNumArguments);

    // X360 ARTIST 0x82834740 (CgsUnicode.cpp:549 owns its one assert). Render liValue as
    // UTF-8 decimal digits into lpUtf8TargetString:
    //   * a negative value emits '-' first and is negated;
    //   * digits are accumulated least-significant-first into a scratch stack buffer, and
    //     lpUtf8ThousandsSeparator (a UTF-8 string; the EMPTY string disables it) is spliced
    //     in after every third digit;
    //   * the result is left-padded with '0' to lu8MinimumDigits;
    //   * the scratch is copied out in reverse and NUL-terminated.
    // Returns the terminator position. Used by the LanguageManager Format*String family
    // (FormatDateString / FormatIntegerString / ...) and UnicodeBuffer::Convert(s32).
    // X360 ARTIST 0x82834930 (HUD H1 wave, 2026-08-25) -- render lfValue as UTF-8 decimal
    // text: the integer part through IntToString (with the thousands separator), then, when
    // lu8DecimalPlaces > 0, the decimal-point character followed by the fraction scaled by
    // 10^lu8DecimalPlaces and rendered through IntToString with NO minimum digits (so a
    // fraction shorter than the requested places prints unpadded -- the console's own
    // behaviour, reproduced). Asserts lu8DecimalPlaces < 10 (CgsUnicode.cpp:606) and the
    // decimal character's UTF-8 lead byte (cpp:620).
    CgsUtf8* FloatToString(CgsUtf8* lpUtf8TargetString, f32 lfValue, u8 luDecimalPlaces,
                           CgsUtf8* lSeparator, CgsUtf8* lDecimalPointChar);

    CgsUtf8* IntToString(CgsUtf8* lpUtf8TargetString, s32 liValue, u8 lu8MinimumDigits,
                         const CgsUtf8* lpUtf8ThousandsSeparator);

    // Print<...> -- the per-arity string formatters the GUI in-game message renderer uses
    // (X360 ARTIST 0x824490E8 = 2-arg, 0x82449150 = 3-arg). Each stages its N string arguments
    // through a scratch UnicodeBuffer (UnicodeBuffer::Convert stages the text into maBuffer, the
    // buffer's first member, so &buffer aliases its text), gathers the N converted buffers into a
    // pointer array, and forwards to _Print with the argument count. The parameters are taken by
    // const-reference exactly as the X360 threads them (r6/r7/... = &stringPtr), and _Print
    // receives (target, source, size, args, count) -- note the X360 swaps source/target into
    // _Print's (target, source) slots. Bodies are out-of-line here; the two instantiations the
    // build uses are pinned by explicit instantiation in CgsUnicode.cpp.

    inline void UnicodeBuffer::Reset()
    {
        maBuffer[0] = 0;
    }

    inline void UnicodeBuffer::Construct()
    {
        // ARTIST 0x82861A88 initializes the ten per-buffer format bytes.
        maUtf8ThousandsSeparator[0] = 0;
        maUtf8ThousandsSeparator[1] = 0;
        maUtf8ThousandsSeparator[2] = 0;
        maUtf8ThousandsSeparator[3] = 0;
        maUtf8DecimalPointCharacter[0] = 0;
        maUtf8DecimalPointCharacter[1] = 0;
        maUtf8DecimalPointCharacter[2] = 0;
        maUtf8DecimalPointCharacter[3] = 0;
        muDecimalPlaces = 0;
        muMinimumDigits = 0;
        Reset();
    }

    inline void UnicodeBuffer::Convert(s32 liInteger)
    {
        IntToString(maBuffer, liInteger, muMinimumDigits, maUtf8ThousandsSeparator);
    }

    inline void UnicodeBuffer::Convert(f32 lfFloat)
    {
        FloatToString(maBuffer, lfFloat, muDecimalPlaces,
                      maUtf8ThousandsSeparator, maUtf8DecimalPointCharacter);
    }

    // The formatter's Unity build records a relative header path at this site.
    #define CGS_ARTIST_UNICODE_FORMAT_FILE "..\\..\\..\\GameShared\\GameClasses\\Fonts/CgsUnicode.h"

    inline void UnicodeBuffer::Convert(const CgsUtf8* lUtf8String)
    {
        const char* lpcString = reinterpret_cast<const char*>(lUtf8String);
        CGS_ASSERT_STREAM_AT(std::strlen(lpcString) < sizeof(maBuffer),
            "Parameter for a string localisation is too large to fit in the parameter buffer : "
                << std::strlen(lpcString) << " < " << sizeof(maBuffer) << "\n",
            CGS_ARTIST_UNICODE_FORMAT_FILE, 499);
        Copy(maBuffer, lUtf8String);
    }

    #undef CGS_ARTIST_UNICODE_FORMAT_FILE

    #define CGS_ARTIST_UNICODE_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\fonts\\CgsUnicode.h"

    // ARTIST tests both separator lengths with unsigned cmplwi before copying the UTF-8 value.
    inline void UnicodeBuffer::SetThousandsSeparator(const CgsUtf8* lUtf8ThousandsSeparator)
    {
        CGS_ASSERT_AT(static_cast<u32>(StringLength(lUtf8ThousandsSeparator)) <= 1,
                      "StringLength(lUtf8ThousandsSeparator) <= 1", CGS_ARTIST_UNICODE_FILE, 598);
        Copy(maUtf8ThousandsSeparator, lUtf8ThousandsSeparator);
    }

    inline void UnicodeBuffer::SetDecimalPointCharacter(const CgsUtf8* lUtf8DecimalPointCharacter)
    {
        CGS_ASSERT_AT(static_cast<u32>(StringLength(lUtf8DecimalPointCharacter)) <= 1,
                      "StringLength(lUtf8DecimalPointCharacter) <= 1", CGS_ARTIST_UNICODE_FILE, 617);
        Copy(maUtf8DecimalPointCharacter, lUtf8DecimalPointCharacter);
    }

    #undef CGS_ARTIST_UNICODE_FILE

    inline void UnicodeBuffer::SetDecimalPlaces(u8 luDecimalPlaces)
    {
        muDecimalPlaces = luDecimalPlaces > 9 ? 9 : luDecimalPlaces;
    }

    inline void UnicodeBuffer::SetMinimumDigits(u8 luMinimumDigits)
    {
        muMinimumDigits = luMinimumDigits > 9 ? 9 : luMinimumDigits;
    }

    template<typename T0>
    CgsUtf8* Print(const CgsUtf8* lpUtf8SourceString,
                   CgsUtf8* lpUtf8TargetString, s32 lnTargetStringSize, const T0& lrArg0)
    {
        UnicodeBuffer lBuffer;
        lBuffer.Convert(lrArg0);
        const CgsUtf8* lapArgs[1] = { lBuffer.GetBuffer() };
        return _Print(lpUtf8TargetString, lpUtf8SourceString, lnTargetStringSize, lapArgs, 1);
    }

    template< typename T0, typename T1 >
    CgsUtf8* Print(const CgsUtf8* lpUtf8SourceString,
                   CgsUtf8*       lpUtf8TargetString,
                   s32            lnTargetStringSize,
                   const T0&      lrArg0,
                   const T1&      lrArg1)
    {
        UnicodeBuffer laBuffer0;
        UnicodeBuffer laBuffer1;
        laBuffer0.Convert(lrArg0);
        laBuffer1.Convert(lrArg1);

        const CgsUtf8* lapArgs[2] =
        {
            laBuffer0.GetBuffer(),
            laBuffer1.GetBuffer(),
        };
        return _Print(lpUtf8TargetString, lpUtf8SourceString, lnTargetStringSize, lapArgs, 2);
    }

    template< typename T0, typename T1, typename T2 >
    CgsUtf8* Print(const CgsUtf8* lpUtf8SourceString,
                   CgsUtf8*       lpUtf8TargetString,
                   s32            lnTargetStringSize,
                   const T0&      lrArg0,
                   const T1&      lrArg1,
                   const T2&      lrArg2)
    {
        UnicodeBuffer laBuffer0;
        UnicodeBuffer laBuffer1;
        UnicodeBuffer laBuffer2;
        laBuffer0.Convert(lrArg0);
        laBuffer1.Convert(lrArg1);
        laBuffer2.Convert(lrArg2);

        const CgsUtf8* lapArgs[3] =
        {
            laBuffer0.GetBuffer(),
            laBuffer1.GetBuffer(),
            laBuffer2.GetBuffer(),
        };
        return _Print(lpUtf8TargetString, lpUtf8SourceString, lnTargetStringSize, lapArgs, 3);
    }
}

#endif
