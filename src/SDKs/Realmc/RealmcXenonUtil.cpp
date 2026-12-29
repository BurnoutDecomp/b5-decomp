// ===========================================================================
// RealmcIface::XenonUtil -- reconstructed from BURNOUT_X360_ARTIST.XEX.
//
// The Xenon (Xbox 360) platform back-end of the Realmc memory-card SDK: content
// package (XContent*) management, the device-selector UI (XShowDeviceSelectorUI /
// XNotifyGetNext) and Win32 file I/O. No DWARF: SHAPE and BODIES both come from the X360 pseudocode
// + asm. See RealmcXenonUtil.h for the class/State layout.
//
// Result codes materialised by the asm and reproduced verbatim (no attested enum
// to name them):
//   0 ok | 2 card removed/not present | 7 wrong device | 8 generic I/O error
//   9 not enough space | 10 truncated read | 13 not signed in | 14 cancelled
//   15 still busy.
// ===========================================================================

#define _CRT_SECURE_NO_WARNINGS   // wcsncpy / strncpy / strcpy (the X360 inlines these)

#include "SDKs/Realmc/RealmcXenonUtil.h"
#include "SDKs/Realmc/RealmcCrc32.h"

#include "SDKs/EATech/eathread/BrnEAThreadX360.h"   // EA::Thread::ThreadSleep

#include <cstring>   // memset / strncpy / strcpy / strcat
#include <cwchar>    // wcsncpy

namespace RealmcIface
{

// Shared ARTIST global dword_82F8797C. The Impl vtable setter, InitState,
// CloseState, CheckState and the Xenon content calls all access this one word.
s32 gSignedUserIndex = -1;

namespace
{
    // The X360 file-scope memory-card globals this TU owns. dword_82F8797C is the
    // signed-in user index (-1 == none); byte_83250194 caches the last observed
    // storage-device-present state. FLAGGED: modelled as internal-linkage statics;
    // the not-yet-homed XenonRunnableTask TUs share the same X360 globals and must,
    // when landed, promote these to a shared home so the symbol is single.
    const s32 KU_NO_USER = -1;            // dword_82F8797C sentinel (X360 cmpwi -1)

    bool sbDeviceChanged = false;       // byte_83250194

    // The 28-byte "MC02" file record header. ARTIST zero-fills it at construction with the three CRC words
    // stored through their own addresses (0x82B54028..0x82B54040, 0x82B5412C..0x82B54130): three 4-byte clears.
    struct FileHeader
    {
        FileHeader()
        {
            muMagic = 0;
            muReserved = 0;
            muDataSize = 0;
            muFileSize = 0;
            std::memset(&muEmptyCrc, 0, 4);
            std::memset(&muDataCrc, 0, 4);
            std::memset(&muHeaderCrc, 0, 4);
        }
        u32 muMagic;
        u32 muFileSize;
        u32 muReserved;
        u32 muDataSize;
        u32 muEmptyCrc;
        u32 muDataCrc;
        u32 muHeaderCrc;
    };

    // off_82F87978 -- the content mount root the XContent* APIs virtual-mount and
    // OpenFile prefixes onto its "<root>:\\<file>" path. IDA resolved the pointer's
    // value to the literal "rmcsave".
    // A non-const pointer: ARTIST reloads it from .data (0x82F87978 holds 0x8214862C) at every use,
    // e.g. CloseContainer 0x82B53620; a `const char* const` would be folded to the literal's address.
    const char* KPSZ_XENON_ROOT = "rmcsave";
}

// ---------------------------------------------------------------------------
// InitState @ 0x82B53350 -- initialize one 0xE0 per-user state record. ARTIST
// subscribes to system notifications and sets the content flags separately,
// resets the shared signed-user index, clears the XDK overlapped record, and
// starts the selector state with mbFieldDA set. Bytes +0xDB..+0xDF are not
// written by this function and remain the bounded opaque tail in State.
// ---------------------------------------------------------------------------
void XenonUtil::InitState(State* lpState, u32 luContentArea)
{
    lpState->mbCancel = 0;
    lpState->miResult = 0;
    gSignedUserIndex = KU_NO_USER;
    lpState->muNextContentFlags = 0;
    lpState->muContentFlags = 0;

    lpState->mhNotification = XNotifyCreateListener(XNOTIFY_SYSTEM);
    lpState->mCardData = CardData::Empty();

    lpState->mbContainerOpen = 0;
    std::memset(lpState->maPad0D4, 0, sizeof(lpState->maPad0D4));
    lpState->mbDeviceMounted = 0;
    lpState->mbFieldB1 = 0;
    lpState->mbFieldD8 = 0;
    lpState->mbFieldDA = 1;
    std::memset(&lpState->mOverlapped, 0, sizeof(lpState->mOverlapped));

    // Each arm stores +0xAC, and +0xA8 is a copy of that member (0x82B533E8, then 0x82B533EC `slwi r11,r11,0`).
    switch (luContentArea)
    {
    case 0x100:
        lpState->muNextContentFlags = 0x100;
        break;
    case 0x200:
        lpState->muNextContentFlags = 0x200;
        break;
    default:
        lpState->muNextContentFlags = 0;
        break;
    }
    lpState->muContentFlags = lpState->muNextContentFlags;
}

// ---------------------------------------------------------------------------
// CloseState @ 0x82B53400 -- close the notification/file handle and reset the
// device/overlapped/user state. Returns the CloseHandle BOOL.
// ---------------------------------------------------------------------------
BOOL XenonUtil::CloseState(State* lpState)
{
    HANDLE lHandle = lpState->mhNotification;
    lpState->mbCancel = 1;                       // *a1 = 1 (byte)
    BOOL lResult = CloseHandle(lHandle);
    lpState->mhNotification = INVALID_HANDLE_VALUE;   // -1
    std::memset(&lpState->mOverlapped, 0, sizeof(lpState->mOverlapped));        // zero the 28-byte async descriptor
    gSignedUserIndex = KU_NO_USER;                // dword_82F8797C = -1
    lpState->miResult = 0;
    return lResult;
}

// ---------------------------------------------------------------------------
// CheckState @ 0x82B53460 -- 0 if a user is signed in, else 13. Caches the code
// in State::miResult.
// ---------------------------------------------------------------------------
int XenonUtil::CheckState(State* lpState)
{
    if (gSignedUserIndex == KU_NO_USER || XUserGetSigninState(gSignedUserIndex) == 0)
    {
        lpState->miResult = 13;
        return 13;
    }
    else
    {
        lpState->miResult = 0;
        return 0;
    }
}

// ---------------------------------------------------------------------------
// UpdateDeviceInfo @ 0x82B534C0 -- re-query the current device; on error reset
// the card data and return 14 (removed) / 1 (error). 0 if still present.
// ---------------------------------------------------------------------------
int XenonUtil::UpdateDeviceInfo(State* lpState)
{
    int liResult = 0;
    if (lpState->mCardData.maCurrent.DeviceID != 0)
    {
        DWORD luErr = XContentGetDeviceData(lpState->mCardData.maCurrent.DeviceID, &lpState->mCardData.maCurrent);
        switch (luErr)
        {
        case 0:
            liResult = 0;
            break;
        case 1167:
            liResult = 14;
            break;
        default:
            liResult = 1;
            break;
        }
        if (liResult != 0)
            lpState->mCardData = CardData::Empty();
    }
    return liResult;
}

// ---------------------------------------------------------------------------
// DeviceSelectorUpdate @ 0x82B53548 (the second argument, the selected-device out id, is passed by
// DeviceSelectorShow in r4 at 0x82B53D2C and ignored by the callee) -- poll the storage-device notification and
// the pending overlapped op. 15 while still busy, 14 on cancel, 1 on error, 0 ok.
// ---------------------------------------------------------------------------
int XenonUtil::DeviceSelectorUpdate(State* lpState, DWORD* /*lpuDeviceId*/)
{
    DWORD     luId;
    ULONG_PTR luParam;
    if (XNotifyGetNext(lpState->mhNotification, 0, &luId, &luParam) && luId == 9)
        sbDeviceChanged = (luParam != 0);

    if (lpState->mOverlapped.InternalLow == 997 || sbDeviceChanged)
        return 15;

    switch (XGetOverlappedExtendedError(&lpState->mOverlapped))
    {
    case 0:
        return 0;
    case 1223:
        return 14;
    default:
        return 1;
    }
}

// ---------------------------------------------------------------------------
// CloseContainer @ 0x82B53600 -- close the open package, clear the open flag,
// then re-set the thumbnail if one is supplied.
// ---------------------------------------------------------------------------
int XenonUtil::CloseContainer(State* lpState, const XCONTENT_DATA* lpContentData,
                              const DataBuffer& lrThumbnail)
{
    XContentClose(KPSZ_XENON_ROOT, 0);
    lpState->mbContainerOpen = 0;

    int liResult = CheckState(lpState);
    // SetThumbnail's body, written out here: ARTIST 0x82B53640..0x82B53684 has no call, SaveFiles (0x82B541D8) has one.
    if (liResult == 0 && lrThumbnail.muSize != 0)
    {
        DWORD luErr = XContentSetThumbnail(gSignedUserIndex, lpContentData,
                                           static_cast<const BYTE*>(lrThumbnail.mpData), lrThumbnail.muSize, 0);
        if (luErr == 1617 || luErr == 1110)
            liResult = 2;
        else if (luErr != 0)
            liResult = 1;
    }
    return liResult;
}

// ---------------------------------------------------------------------------
// DeleteContainer @ 0x82B53698 -- delete the package; map the delete error.
// ---------------------------------------------------------------------------
int XenonUtil::DeleteContainer(State* lpState, const XCONTENT_DATA* lpContentData)
{
    int liResult = CheckState(lpState);
    if (liResult == 0)
    {
        switch (XContentDelete(gSignedUserIndex, lpContentData, 0))
        {
        case 0:
            liResult = 0;
            break;
        case 2:
            liResult = 9;
            break;
        case 80:
        case 1110:
        case 1167:
        case 1617:
        case 1627:
            liResult = 2;
            break;
        default:
            liResult = 1;
            break;
        }
    }
    return liResult;
}

// ---------------------------------------------------------------------------
// FlushContainer @ 0x82B53738 -- flush the package; map the flush error (same
// ladder as DeleteContainer).
// ---------------------------------------------------------------------------
int XenonUtil::FlushContainer(State* lpState)
{
    int liResult = CheckState(lpState);
    if (liResult == 0)
    {
        switch (XContentFlush(KPSZ_XENON_ROOT, 0))
        {
        case 0:
            liResult = 0;
            break;
        case 2:
            liResult = 9;
            break;
        case 80:
        case 1110:
        case 1167:
        case 1617:
        case 1627:
            liResult = 2;
            break;
        default:
            liResult = 1;
            break;
        }
    }
    return liResult;
}

// ---------------------------------------------------------------------------
// OpenFile @ 0x82B537C8 -- open/create "<root>:\\<name>" with the access/mode
// implied by lsFlags. Maps the CreateFileA failure to a card code.
// ---------------------------------------------------------------------------
int XenonUtil::OpenFile(State* lpState, const char* lpFileName, s32 liFlags, HANDLE* lpHandleOut)
{
    (void)lpState;   // the X360 body ignores its state argument
    int liResult = 0;
    DWORD dwAccess = 0;                              // set before the handle store (0x82B537E4)
    *lpHandleOut = INVALID_HANDLE_VALUE;             // *a4 = -1

    if (!*lpFileName)
        return 1;

    int liCreationDisposition;
    if (liFlags & 0x200)
    {
        liCreationDisposition = CREATE_ALWAYS;       // 2
        dwAccess = GENERIC_WRITE;                    // 0x40000000
    }
    else
    {
        liCreationDisposition = OPEN_EXISTING;       // 3
        if (liFlags & 1)
            dwAccess = GENERIC_READ;                 // 0x80000000
        if (liFlags & 2)
            dwAccess = GENERIC_WRITE;                // 0x40000000
    }

    // ARTIST frame 0x180 (0x82B537D0): a MAX_PATH buffer.
    char acPath[MAX_PATH];
    std::strcpy(acPath, KPSZ_XENON_ROOT);            // "rmcsave"
    std::strcat(acPath, ":\\");
    std::strcat(acPath, lpFileName);

    HANDLE lHandle = CreateFileA(acPath, dwAccess, 0, 0, liCreationDisposition,
                                 FILE_ATTRIBUTE_NORMAL, 0);
    *lpHandleOut = lHandle;
    if (lHandle == INVALID_HANDLE_VALUE)
    {
        // Signed compares (0x82B538E8 cmpwi).
        int liError = GetLastError();
        liResult = 1;
        if ((liError == 2 || liError == 123) && liCreationDisposition == OPEN_EXISTING)
            liResult = 8;
        else if (liError == 1110 || liError == 80)
            liResult = 2;
        else if (liError == 1393)
            liResult = 7;
    }
    return liResult;
}

// ---------------------------------------------------------------------------
// CloseFile @ 0x82B53938 -- close the handle and invalidate it. 1 on failure.
// ---------------------------------------------------------------------------
int XenonUtil::CloseFile(State* lpState, HANDLE* lpHandle)
{
    (void)lpState;   // the X360 body ignores its state argument
    // No DWARF for the Realmc library: ARTIST keeps the result in r30, set to 0 before CloseHandle
    // (0x82B53950) and to 1 on the failure arm (0x82B53970).
    int liResult = 0;
    if (CloseHandle(*lpHandle))
        *lpHandle = INVALID_HANDLE_VALUE;
    else
        liResult = 1;
    return liResult;
}

// ---------------------------------------------------------------------------
// WriteFile @ 0x82B53990 -- write exactly luBytes; 2 removed / 7 read-only /
// 1 short-or-error.
// ---------------------------------------------------------------------------
int XenonUtil::WriteFile(HANDLE lHandle, const void* lpBuffer, DWORD luBytes, DWORD* lpuBytesWritten)
{
    int liResult = 1;
    DWORD luWritten;
    if (::WriteFile(lHandle, lpBuffer, luBytes, &luWritten, 0))
    {
        if (luWritten == luBytes)
            liResult = 0;
    }
    else
    {
        DWORD luErr = GetLastError();
        if (luErr == 1110 || luErr == 1617)
            liResult = 2;
        else if (luErr == 1393)
            liResult = 7;
    }
    if (lpuBytesWritten)
        *lpuBytesWritten = luWritten;
    return liResult;
}

// ---------------------------------------------------------------------------
// CardExists @ 0x82B53A18 -- 0 if the named device is present, 2 otherwise.
// ---------------------------------------------------------------------------
int XenonUtil::CardExists(const XCONTENTDEVICEID* lpuDeviceId)
{
    if (*lpuDeviceId != 0)
    {
        if (XContentGetDeviceState(*lpuDeviceId, 0) == 0)
            return 0;
    }
    return 2;
}

// ---------------------------------------------------------------------------
// CheckCardChanged @ 0x82B53A58 -- consume the card-change notification. When
// the active card's device is still present the event is ignored; otherwise
// latch the 0x200 selector content flags and report the change.
// ---------------------------------------------------------------------------
int XenonUtil::CheckCardChanged(State* lpState)
{
    DWORD luNotificationId;
    ULONG_PTR luNotificationData;
    if (XNotifyGetNext(lpState->mhNotification, 11, &luNotificationId, &luNotificationData))
    {
        if (luNotificationId == 11)
        {
            if (lpState->mCardData.maCurrent.DeviceID == 0
                || XContentGetDeviceState(lpState->mCardData.maCurrent.DeviceID, 0) != 0)
            {
                lpState->muContentFlags = 0x200;
                return 1;
            }
        }
    }
    return 0;
}

// ---------------------------------------------------------------------------
// CardResultToCardStatus @ 0x82B53AD8 -- map an internal card RESULT code to
// the public card STATUS the worker tasks report. The X360 compiles this as a
// 16-entry byte jump table (byte_82148638 @ 0x82148638, rodata-attested:
// 00 40 08 40 40 40 20 28 28 30 40 00 30 38 08 40; +off from loc_82B53B08:
// 0x00=ret 0, 0x08=mbDeviceMounted?8:7, 0x20=ret 4, 0x28=ret 2, 0x30=ret 3,
// 0x38=ret 5, 0x40=ret 1). The State* second argument is real even though the
// pseudocode drops it: the 0x08 fragment reads 0xB0(r4) and every caller loads
// r4 from [task+0x10] before the call.
// ---------------------------------------------------------------------------
int XenonUtil::CardResultToCardStatus(u32 luResult, const State* lpState)
{
    switch (luResult)
    {
        case 0:                              // ok
        case 11:
            return 0;
        case 2:                              // card removed / not present
        case 14:                             // cancelled
        {
            // No DWARF covers the library. ARTIST loads the unmounted status first and overwrites it (0x82B53B14 `li r3,7`,
            // `cmplwi`, `beqlr`, 0x82B53B20 `li r3,8`): a status that is assigned, not a returned ternary (which is
            // computed branch-free with cntlzw).
            int liStatus = 7;
            if (lpState->mbDeviceMounted)
                liStatus = 8;
            return liStatus;
        }
        case 6:
            return 4;
        case 7:                              // wrong device
        case 8:                              // generic I/O error
            return 2;
        case 9:                              // not enough space
        case 12:
            return 3;
        case 13:                             // not signed in
            return 5;
        case 15:                             // the table's last label (ARTIST 0x82B53AD8: cmplwi r3,0xf, 16 entries)
            return 1;
        default:                             // 1/3/4/5/10 and anything > 15
            return 1;
    }
}

// ---------------------------------------------------------------------------
// SetThumbnail @ 0x82B53B50 -- push the supplied thumbnail to the current
// content package (no-op when the descriptor is empty).
// ---------------------------------------------------------------------------
int XenonUtil::SetThumbnail(State* lpState, const XCONTENT_DATA* lpContentData,
                            const DataBuffer& lrThumbnail)
{
    (void)lpState;   // the X360 body ignores its state argument
    // No DWARF for the Realmc library: ARTIST keeps the result in r31, set to 0 first (0x82B53B64),
    // to 2 on the removed-device errors (0x82B53BA4) and to 1 on any other failure (0x82B5439C).
    int liResult = 0;
    if (lrThumbnail.muSize != 0)
    {
        DWORD luErr = XContentSetThumbnail(gSignedUserIndex, lpContentData,
                                           static_cast<const BYTE*>(lrThumbnail.mpData), lrThumbnail.muSize, 0);
        if (luErr == 1617 || luErr == 1110)
            liResult = 2;
        else if (luErr != 0)
            liResult = 1;
    }
    return liResult;
}

// ---------------------------------------------------------------------------
// ReadFile @ 0x82B53BC0 -- read exactly luBytes; 10 on a short read, 2 on a
// removed-device error, 1 otherwise.
// ---------------------------------------------------------------------------
int XenonUtil::ReadFile(HANDLE lHandle, void* lpBuffer, u32 luBytes, DWORD* lpuBytesRead)
{
    int liResult = 1;
    DWORD luRead;   // ARTIST 0x82B53BD4: no store before the call (only &luRead is passed)
    if (::ReadFile(lHandle, lpBuffer, luBytes, &luRead, 0))
    {
        liResult = (luRead != 0 && luRead == luBytes) ? 0 : 10;
    }
    else
    {
        DWORD luErr = GetLastError();
        if (luErr == 1110 || luErr == 1617)
            liResult = 2;
    }
    if (lpuBytesRead)
        *lpuBytesRead = luRead;
    return liResult;
}

// ---------------------------------------------------------------------------
// VerifyDataIntegrity @ 0x82B53C48 -- when luDataSize is non-zero, confirm it
// matches the header's stored size and that the stored data CRC (4 bytes at
// +0x14) matches luDataCrc. A zero luDataSize short-circuits to success (the
// ReadFileLayer2 caller passes 0, making this a no-op there -- reproduced).
// ---------------------------------------------------------------------------
int XenonUtil::VerifyDataIntegrity(const u32* lpHeader, u32 luDataSize, u32 luDataCrc)
{
    if (luDataSize != 0)
    {
        if (luDataSize != lpHeader[3])
            return 8;
        // ARTIST 0x82B53C74..0x82B53C90: the byte-compare loop of the inlined memcmp of the stored CRC
        // (header + 0x14) against the argument's stack copy (0x82B53C6C `addi r10,r1,0x24`).
        if (std::memcmp(lpHeader + 5, &luDataCrc, 4) != 0)
            return 8;
    }
    return 0;
}

// ---------------------------------------------------------------------------
// DeviceSelectorShow @ 0x82B53CA8 -- run the device-selector UI, poll it to
// completion, then latch the chosen device's data into State::mCardData.
// ---------------------------------------------------------------------------
int XenonUtil::DeviceSelectorShow(State* lpState, u64 luBytesRequested, int liMode)
{
    int liResult = CheckState(lpState);
    if (liResult != 0)
        return liResult;

    DWORD luDeviceId = 0;                          // the selected device id (BYREF)
    DWORD dwContentType = (liMode == 1) ? 3 : 1;
    std::memset(&lpState->mOverlapped, 0, sizeof(lpState->mOverlapped));          // zero the async descriptor

    // Kick the selector UI until it starts (returns ERROR_IO_PENDING == 997) or
    // the operation is cancelled.
    ULARGE_INTEGER lBytesRequested;
    lBytesRequested.QuadPart = luBytesRequested;
    DWORD luShow;
    do
    {
        luShow = XShowDeviceSelectorUI(gSignedUserIndex, dwContentType, lpState->muContentFlags,
                                       lBytesRequested, &luDeviceId, &lpState->mOverlapped);
    } while (!lpState->mbCancel && luShow != 997);

    // Pump it to completion (Update returns != 15) or until cancelled.
    int liStatus;
    do
    {
        liStatus = DeviceSelectorUpdate(lpState, &luDeviceId);
        u32 luSleepMs = 10;
        EA::Thread::ThreadSleep(&luSleepMs);
    } while (!lpState->mbCancel && liStatus == 15);

    if (luDeviceId == 0)
        liStatus = 14;                              // nothing chosen == cancelled
    if (liStatus == 0)
        liStatus = CheckState(lpState);

    lpState->mCardData = CardData::Empty();

    if (liStatus == 0)
    {
        lpState->muContentFlags = lpState->muNextContentFlags;
        switch (XContentGetDeviceData(luDeviceId, &lpState->mCardData.maCurrent))
        {
        case 0:
            liStatus = 0;
            break;
        case 1167:
            liStatus = 14;
            break;
        default:
            liStatus = 1;
            break;
        }
    }
    return liStatus;
}

// ---------------------------------------------------------------------------
// OpenContainer @ 0x82B53DE8 -- build the XCONTENT_DATA and open/create the
// content package. Classifies the XContentCreate result into a card code.
// ---------------------------------------------------------------------------
int XenonUtil::OpenContainer(State* lpState, const void* lpName, s32 liFlags, int liOpenMode,
                             XCONTENT_DATA* lpContentData, bool* lpbCreatedNew)
{
    std::memset(lpContentData, 0, 308);            // memset(a5, 0, 0x134)

    int liResult = CheckState(lpState);
    if (liResult != 0)
        return liResult;

    const char* lpFileName = static_cast<const char*>(lpName) + 256;   // ascii name follows at +256 (0x82B53E30)

    lpContentData->DeviceID = lpState->mCardData.maCurrent.DeviceID;   // *a5 = *(a1+8)
    lpContentData->dwContentType = (liOpenMode == 1) ? 3 : 1;

    std::wcsncpy(lpContentData->szDisplayName, static_cast<const wchar_t*>(lpName), 127);
    lpContentData->szDisplayName[127] = 0;                            // *(a5+262) = 0
    std::strncpy(lpContentData->szFileName, lpFileName, 41);
    lpContentData->szFileName[41] = 0;                               // *(a5+305) = 0

    // liFlags is a full word in ARTIST (0x82B53E74 `rlwinm r11,r29,0,0x1e,0x1e` tests it with no extsh).
    DWORD dwContentFlags = (liFlags & 2) ? 4u : 3u;   // CREATE_ALWAYS(open-always) vs OPEN_EXISTING-create
    if (liFlags & 0x400)
        dwContentFlags |= 0x10u;

    DWORD luDisposition;
    DWORD luErr = XContentCreate(gSignedUserIndex, KPSZ_XENON_ROOT, lpContentData, dwContentFlags,
                                 &luDisposition, 0, 0);
    if (lpbCreatedNew)
        *lpbCreatedNew = (luDisposition == 2);

    // Classify the create result: ARTIST 0x82B53ED8 compares 0x456 first and splits the case set into
    // ranges (0x14..0x15, 0x48e..0x48f), the shape of one switch whose arms return in place.
    switch (luErr)
    {
    case 0:
        lpState->mbContainerOpen = 1;
        liResult = 0;
        break;
    case 3:
        liResult = 9;
        break;
    case 15:
    case 20:
    case 21:
    case 1110:
    case 1112:
    case 1166:
    case 1167:
    case 1617:
    case 1627:
        liResult = 2;
        break;
    default:
        liResult = 8;
        break;
    }
    return liResult;
}

// ---------------------------------------------------------------------------
// VerifyFileHeader @ 0x82B53F60 -- validate the "MC02" record: size field must
// equal the file size, magic must match, and the header CRC must cover the
// first 24 bytes. 0 ok, 8 on any mismatch.
// ---------------------------------------------------------------------------
int XenonUtil::VerifyFileHeader(const u32* lpHeader, u32 luFileSize)
{
    const u32 KU_MAGIC_MC02 = 0x4D433032u;   // 'MC02'
    if (lpHeader[1] == luFileSize && lpHeader[0] == KU_MAGIC_MC02)
    {
        u32 luCrc = RealmcCore::Crc32(lpHeader, 24);

        // The stored header CRC is the 4 bytes at +0x18; ARTIST 0x82B53FAC..0x82B53FC8 is the byte-compare
        // loop of the inlined memcmp against the freshly computed value on the stack.
        if (std::memcmp(lpHeader + 6, &luCrc, 4) == 0)
            return 0;
    }
    return 8;
}

// ---------------------------------------------------------------------------
// SaveDataRegular @ 0x82B53FF0 -- build a "MC02" record header for the entry's
// payload and write the header followed by the payload to the open file.
//
// The 28-byte header is: [0] 'MC02' magic, [1] total file size (payload + 28),
// [2] 0, [3] payload size, [4] the empty-input CRC seed (Crc32 of nothing),
// [5] the payload CRC, [6] the header CRC over the first 24 bytes. The write is
// a two-span loop (header span, then payload span) that stops on the first
// WriteFile error -- mirroring the X360 iovec walk.
// ---------------------------------------------------------------------------
int XenonUtil::SaveDataRegular(HANDLE lHandle, const LoadEntryInfo* lpEntry)
{
    const u32 KU_MAGIC_MC02 = 0x4D433032u;   // 'MC02'

    FileHeader lHeader;

    // Two write spans: the header, then the payload, both built before the checksums (0x82B54044..0x82B54058).
    DWORD luWritten = 0;
    const DataBuffer laSpans[2] = { DataBuffer(&lHeader, 28), lpEntry->mData };

    const DataBuffer& lrData = lpEntry->mData;
    u32 luDataCrc = RealmcCore::Crc32(lrData.mpData, lrData.muSize);
    u32 luEmptyCrc = RealmcCore::Crc32(0, 0);
    lHeader.muMagic = KU_MAGIC_MC02;
    lHeader.muDataSize = lpEntry->mData.muSize;
    lHeader.muFileSize = lpEntry->mData.muSize + 28;
    lHeader.muReserved = 0;
    lHeader.muEmptyCrc = luEmptyCrc;
    lHeader.muDataCrc = luDataCrc;
    std::memset(&lHeader.muHeaderCrc, 0, 4);            // cleared again before the header CRC (0x82B540A8)
    lHeader.muHeaderCrc = RealmcCore::Crc32(&lHeader, 24);   // header CRC over words 0..5

    int   liResult = 0;

    for (int i = 0; i < 2; ++i)
    {
        liResult = WriteFile(lHandle, laSpans[i].mpData, laSpans[i].muSize, &luWritten);
        if (liResult != 0)
            break;
    }
    return liResult;
}

// ---------------------------------------------------------------------------
// ReadFileLayer2 @ 0x82B540F0 -- read a "MC02" record from an open file into the
// entry's data buffer, verifying the header and the payload CRC.
//
//   1. read the 28-byte header, verify magic/size against the real file size;
//   2. confirm the header's stored data size matches the entry's expected size;
//   3. read exactly that many bytes into the entry's mpData buffer;
//   4. confirm the read length, then CRC the payload and verify it against the
//      header's stored data checksum.
// Any mismatch yields 8 (generic I/O error); ReadFile propagates its own codes.
// ---------------------------------------------------------------------------
int XenonUtil::ReadFileLayer2(HANDLE lHandle, const LoadEntryInfo* lpEntry)
{
    DWORD luBytesRead = 0;
    FileHeader lHeader;       // the on-disk 28-byte "MC02" record
    // ARTIST keeps the call that is given this zero (0x82B541C0..0x82B541C8); a literal 0 folds it away. The name is ours.
    u32 luExpectedSize = 0;

    DWORD luFileSize = GetFileSize(lHandle, 0);

    int liResult = ReadFile(lHandle, &lHeader, 28, &luBytesRead);
    if (liResult != 0)
        return liResult;

    liResult = VerifyFileHeader(reinterpret_cast<const u32*>(&lHeader), luFileSize);
    if (liResult != 0)
        return liResult;

    // The header's stored data size (word 3) must equal the entry's expected size.
    u32 luDataSize = lpEntry->mData.muSize;
    if (lHeader.muDataSize != luDataSize)
        return 8;

    liResult = ReadFile(lHandle, lpEntry->mData.mpData, luDataSize, &luBytesRead);
    if (liResult != 0)
        return liResult;

    if (lHeader.muDataSize != luBytesRead)
        return 8;

    u32 luDataCrc = RealmcCore::Crc32(lpEntry->mData.mpData, lpEntry->mData.muSize);
    return VerifyDataIntegrity(reinterpret_cast<const u32*>(&lHeader), luExpectedSize, luDataCrc);
}

// ---------------------------------------------------------------------------
// SaveFiles @ 0x82B541D8 -- set the thumbnail once, then iterate the entry list
// writing each file. Unlike LoadFiles this keeps iterating past a failure
// (retaining the last error code).
// ---------------------------------------------------------------------------
int XenonUtil::SaveFiles(State* lpState, const XCONTENT_DATA* lpContentData,
                         const DataBuffer& lrThumbnail, s32 liMode, int liCount,
                         const LoadEntryInfo* lpEntries)
{
    int liResult = 0;
    SetThumbnail(lpState, lpContentData, lrThumbnail);

    for (int i = 0; i < liCount; ++i)
    {
        HANDLE lHandle;   // OpenFile stores INVALID_HANDLE_VALUE first; no store here (0x82B54204)
        liResult = OpenFile(lpState, reinterpret_cast<const char*>(&lpEntries[i]), liMode, &lHandle);
        if (liResult == 0)
        {
            liResult = SaveDataRegular(lHandle, &lpEntries[i]);
            int liClose = CloseFile(lpState, &lHandle);
            if (liResult == 0)
                liResult = liClose;
        }
    }
    return liResult;
}

// ---------------------------------------------------------------------------
// LoadFiles @ 0x82B54260 -- iterate the entry list, opening each file, reading
// its layered payload and closing it; stop on the first error.
// ---------------------------------------------------------------------------
int XenonUtil::LoadFiles(State* lpState, s32 liMode, int liCount, const LoadEntryInfo* lpEntries)
{
    int liResult = 0;
    int i = 0;
    // ARTIST skips the cursor setup at 0x82B54288 when liCount is nonpositive.
    if (liCount > 0)
    {
        const LoadEntryInfo* lpEntry = lpEntries;
        do
        {
            HANDLE lHandle = INVALID_HANDLE_VALUE;
            liResult = OpenFile(lpState, reinterpret_cast<const char*>(lpEntry), liMode, &lHandle);
            if (liResult != 0)
                break;
            liResult = ReadFileLayer2(lHandle, lpEntry);
            int liClose = CloseFile(lpState, &lHandle);
            if (liResult != 0)
                break;
            liResult = liClose;
            ++i;
            ++lpEntry;
        } while (i < liCount);
    }
    return liResult;
}

} // namespace RealmcIface
