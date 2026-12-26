#pragma once
#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

// Global legacy helper (all-caps symbol preserved for cross-build identity):
// Lower-cases up to uMaxLen characters in place (DecFIGS CgsStringUtils.cpp:46).
extern void CGSSTRNLOWER(char* pcString, u32 uMaxLen);

namespace CgsCore
{

#define CGS_ARTIST_STRING_UTILS_FILE "..\\..\\..\\GameShared\\GameClasses\\Core/CgsStringUtils.h"

    // DWARF CgsStringUtils.h:53/:63/:73 (header-inline). ARTIST inlines all three, asserts included,
    // at every call site and holds no out-of-line copy; the XDK declines them as plain `inline` even
    // under the D12 plain-if asserts (core round 3 A/B over all 3,395 objects: 28 functions leave
    // exact, e.g. PatchManager::RemapFilename 0x828E9488, ShaderConstantTable::AddShaderConstant
    // 0x823F4260, ServerInterfaceGameParamsBase::SetName 0x825411E8). Same case as D9 (BitArray):
    // the directive stays until the cause is found.
    __forceinline void StrnCpy(char* lpcDest, const char* lpcSource, u32 luBytes)
    {
        CGS_ASSERT_STREAM_AT(strlen(lpcSource) < luBytes, "String too long: " << lpcSource,
            CGS_ARTIST_STRING_UTILS_FILE, 55);
        strncpy(lpcDest, lpcSource, luBytes);
    }

    __forceinline void StrCpy(char* lpcDest, u32 luBytes, const char* lpcSource)
    {
        CGS_ASSERT_STREAM_AT(strlen(lpcSource) < luBytes, "String " << lpcSource << " is too long. Buffer size = "
            << luBytes << ", string length = " << strlen(lpcSource) << "\n", CGS_ARTIST_STRING_UTILS_FILE, 65);
        strcpy(lpcDest, lpcSource);
    }

    __forceinline void StrCat(char* lpcDest, u32 luBytes, const char* lpcSource)
    {
        CGS_ASSERT_AT((strlen(lpcSource) + strlen(lpcDest)) < luBytes - 1,
            "(strlen(lpcSource)+strlen(lpcDest))<luBytes - 1",
            CGS_ARTIST_STRING_UTILS_FILE, 75);
        strcat(lpcDest, lpcSource);
    }

    // DecFIGS CgsStringUtils.h:85 declares this va_list overload here (header-inline).
    // Inlining directive, verified baseline (D19 amendment 2026-12-04). ARTIST holds no out-of-line
    // copy of VSprintF and inlines it, bounds assert included, into StrStreamBase::AppendFormat
    // (0x82817764, the one function that uses it); the XDK keeps the plain-inline body out of line
    // there. Satisfies CgsDev::StrStreamBase::AppendFormat 0x82817720. Replace by a faithful form
    // once one passes both checks.
    __forceinline void VSprintF(char* lpcDest, u32 luBytes, const char* lpcFormat, va_list lArgs)
    {
        const s32 lNumBytesCopied = ::vsnprintf(lpcDest, luBytes, lpcFormat, lArgs);
        CGS_ASSERT_AT(lNumBytesCopied < static_cast<s32>(luBytes), "lNumBytesCopied<(int32_t)luBytes",
                      CGS_ARTIST_STRING_UTILS_FILE, 96);
    }

    // SPrintf's assert names this header at line 119.
    // DecFIGS declares the wrapper void. ARTIST returns directly after vsnprintf on
    // the success path, leaving its result in r3 incidentally; source callers ignore it.
    inline void SPrintf(char* buffer, u32 len, const char* fmt, ...)
    {
        va_list args;
        va_start(args, fmt);
        const int lNumBytesCopied = vsnprintf(buffer, len, fmt, args);
        va_end(args);

        // ARTIST @0x821F14F8 uses a signed cmpw against the signed length and
        // asserts for result >= len. A negative XDK CRT return stays negative and
        // takes the non-assert path; do not reinterpret it as an unsigned count.
        if (lNumBytesCopied >= static_cast<s32>(len))
        {
            CgsDev::Assert::BeginAssert();
            CgsDev::Assert::FireAssert(
                "lNumBytesCopied<(int32_t)luBytes",
                CGS_ASSERT_LOCATION("..\\..\\..\\GameShared\\GameClasses\\Core/CgsStringUtils.h",
                119));
            CgsDev::Assert::EndAssert();
        }
    }

    inline void SnPrintf(char* buffer, u32 len, const char* fmt, ...)
    {
        va_list args;
        va_start(args, fmt);
        vsnprintf(buffer, len, fmt, args);
        va_end(args);
    }

#undef CGS_ARTIST_STRING_UTILS_FILE

}

// ============================================================================
// [friends wave 2026-08-26] ADDITIVE PROMOTION -- declared at GLOBAL scope because
// the single out-of-line definition (body home: CgsServerInterfaceGames.cpp, which
// declares it at file scope) is a plain ::LobbyNameCmp on X360, consumed by both the
// DirtySock lobby code and BrnGui::FriendsListComponent's buddy-list passes
// (SortFullList/BuddySortFunction/ShowSpecificFriend/MoveHighlightDueToBranchOpen).
// ============================================================================
// Linkage: the DirtySock home wraps the definition in extern "C" (the X360 exports
    // one plain-global symbol); the friends-list TU must see the same linkage.
extern "C" s32 LobbyNameCmp(const char* pNameA, const char* pNameB);
