#include "GameShared/GameClasses/Memory/CgsScatterStream.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "GameShared/GameClasses/Core/X360/CgsCoreX360.h"  // CgsCore::MemCpy
#include "types.hpp"                                    // uintptr_t
#define CGS_ARTIST_CGSSCATTERSTREAM_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\memory\\CgsScatterStream.cpp"
#define CGS_ARTIST_CGSSCATTERSTREAM_X360_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\memory\\X360/CgsScatterStreamX360.cpp"
// Copies packed -> scattered. The native copy uses CgsCore::MemCpy.

namespace CgsMemory
{
    // @ 0x82867540 - move muBytesToStream bytes from the packed base out to the scattered
    // entry addresses, advancing the (entry, offset) cursor; true when the list is done.
    bool ScatterStreamBase::UpdateStream()
    {
        CGS_ASSERT_STREAM_AT(IsActive(), "Stream update called when not active\n", CGS_ARTIST_CGSSCATTERSTREAM_FILE, 72);

        u32 luAmountToMove;
        for (u32 luAmountRemaining = muBytesToStream; luAmountRemaining != 0; muStreamPosition += luAmountToMove)
        {
            CGS_ASSERT_STREAM_AT(muCurrentEntry < muListLength,
                                "Gone past end of distribution list length\n", CGS_ARTIST_CGSSCATTERSTREAM_FILE, 82);
            CGS_ASSERT_STREAM_AT(muEntryOffset < mpList[muCurrentEntry].muLength,
                                "Gone past end of entry data\n", CGS_ARTIST_CGSSCATTERSTREAM_FILE, 83);

            luAmountToMove = mpList[muCurrentEntry].muLength - muEntryOffset;
            muStreamPosition = mpList[muCurrentEntry].muPackedOffset + muEntryOffset;
            char* const lpDest = static_cast<char*>(mpList[muCurrentEntry].mpScatteredAddress) + muEntryOffset;
            u8* const lpSrc = mpBaseAddress + muStreamPosition;

            if (luAmountToMove > luAmountRemaining)
            {
                luAmountToMove = luAmountRemaining;
                CgsCore::MemCpy(lpDest, lpSrc, luAmountToMove);
                muEntryOffset += luAmountToMove;
            }
            else
            {
                CgsCore::MemCpy(lpDest, lpSrc, luAmountToMove);
                muEntryOffset = 0;
                ++muCurrentEntry;
                if (muCurrentEntry >= muListLength)
                {
                    mu32Flags &= ~1u;
                    return true;
                }
            }
            luAmountRemaining -= luAmountToMove;
        }
        return false;
    }

    ScatterStream* ScatterStream::Construct()
    {
        DistributionStream::Construct();
        return this;
    }

    // @ 0x828686B0 - validate the (128-byte aligned) list then run the base stream; an
    // inactive stream reports "done".
    bool ScatterStream::Update()
    {
        if (IsActive())
        {
            CGS_ASSERT_STREAM_AT(mpList != 0, "No distribution list\n", CGS_ARTIST_CGSSCATTERSTREAM_X360_FILE, 73);
            CGS_ASSERT_STREAM_AT((reinterpret_cast<uintptr_t>(mpList) & 0x7Fu) == 0,
                                 "Distribution list not 128 byte aligned\n", CGS_ARTIST_CGSSCATTERSTREAM_X360_FILE, 74);
            return UpdateStream();
        }
        return true;
    }
}

#undef CGS_ARTIST_CGSSCATTERSTREAM_X360_FILE
