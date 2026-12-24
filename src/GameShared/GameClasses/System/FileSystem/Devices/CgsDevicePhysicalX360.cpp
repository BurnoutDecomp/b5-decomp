// CgsDevicePhysicalX360.cpp — the Xbox 360 physical file device (XDK Win32 file leaf).
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX:
//   Init           @ 0x828DE998   Open           @ 0x828F9728   Close          @ 0x828F9D90
//   Read           @ 0x828DE9F0   Seek           @ 0x828DEB98
//   OpenDirectory  @ 0x828F9E40   ReadDirectory  @ 0x828DEC30   CloseDirectory @ 0x828FA8B0
//
// The device owns an embedded byte-indexed IndexedPool<FileHandleRecord,s8> (mHandlePool, this
// +0x10): Open claims a slot and stores the open HANDLE + seek cursor + resolved path there;
// Close returns the slot. The op methods receive the opaque FileHandleRecord pointer the asm
// passes directly. The failure path on every op runs the device's
// error callback and yields 5ms (Device::CallErrorCallback), then retries — the X360 did this
// inline; routed through the base helper here, faithful to the same effect.
//
// The byte transfer itself is the platform leaf: on X360 these were XDK calls against the DVD/HDD;
// reconstructed here with the host Win32 file API (marked), exactly as the PC sibling does.

#include "GameShared/GameClasses/System/FileSystem/Devices/CgsDevicePhysicalX360.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"
#include "GameShared/GameClasses/Core/CgsStringUtils.h"   // CgsCore::SPrintf

#define WIN32_LEAN_AND_MEAN
#include <xtl.h>   // CreateFileA / ReadFile / SetFilePointerEx / FindFirstFileA / CloseHandle

// ARTIST's own file name of this unit (the string its asserts load).
#define CGS_ARTIST_PHYSICAL_DEVICE_FILE \
    "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\filesystem\\Devices/CgsPhysicalX360Device.cpp"

namespace CgsFileSystem
{
    // Inlined by ARTIST829033C0.16 records and16 index bytes belong to the device.
    void DevicePhysicalX360::Construct(s32 liDriveIndex)
    {
        miDriveIndex = liDriveIndex;
        mHandlePool.Construct(maHandles, maiFreeIndices, static_cast<s8>(KI_MAX_OPEN_FILES));
        CGS_STATIC_ASSERT(sizeof(DevicePhysicalX360) == 4400, "ARTIST physical device stride");
    }

    // Init @0x828DE998 logs the connection when the message filter's bit 0
    // is set, print a one-line init trace; always return 0.
    int DevicePhysicalX360::Init()
    {
        if (CgsDev::Message::gxMessageFilterFlags & 1)
            *CgsDev::Log::gpDebugPrint << "Physical X360 device initialized\n";
        return 0;
    }

    // Open @0x828F9728. The name starts with a separator, then the drive token: "/drive/rest" becomes "drive:\\rest" (a name with
    // no second separator leaves the file name unset, as in ARTIST 0x828F9948). A failed open runs the error callback and
    // stops for good when that does not absorb it.
    int DevicePhysicalX360::Open(const char* lpcPath, u32 luMode,
                                 Handle::DeviceHandle* lppOutHandle)
    {
        CGS_ASSERT_STREAM_AT(lpcPath[0] == '/' || lpcPath[0] == '\\', "Name is invalid format: " << lpcPath << "\n",
                             CGS_ARTIST_PHYSICAL_DEVICE_FILE, 60);

        char lacName[256];
        CgsCore::StrCpy(lacName, sizeof(lacName), lpcPath + 1);
        for (s32 liChar = 0; lacName[liChar]; ++liChar)
        {
            if (lacName[liChar] == '/')
                lacName[liChar] = '\\';
        }

        char lacFileName[256];
        for (s32 liChar = 0; lacName[liChar]; ++liChar)
        {
            if (lacName[liChar] == '\\')
            {
                lacName[liChar] = '\0';
                CgsCore::SPrintf(lacFileName, sizeof(lacFileName), "%s:\\%s", lacName, &lacName[liChar + 1]);
                break;
            }
        }

        DWORD ldwAccess = GENERIC_READ;
        if (luMode & KU_X360_OPEN_FLAG_WRITE)
            ldwAccess = GENERIC_READ | GENERIC_WRITE;

        DWORD ldwDisposition;
        switch (luMode & KU_X360_OPEN_DISPOSITION_MASK)
        {
            case 0x0: ldwDisposition = OPEN_EXISTING;     break;
            case 0x4: ldwDisposition = CREATE_NEW;        break;
            case 0x8: ldwDisposition = TRUNCATE_EXISTING; break;
            case 0xC: ldwDisposition = CREATE_ALWAYS;     break;
        }

        HANDLE lhFile = CreateFileA(lacFileName, ldwAccess, FILE_SHARE_READ, NULL,
                                    ldwDisposition, FILE_ATTRIBUTE_NORMAL, NULL);
        if (lhFile != INVALID_HANDLE_VALUE)
        {
            FileHandleRecord* lpRecord = mHandlePool.Pop();
            CGS_ASSERT_STREAM_AT(lpRecord != 0, "Out of handles\n", CGS_ARTIST_PHYSICAL_DEVICE_FILE, 136);

            CgsCore::StrCpy(lpRecord->macPath, sizeof(lpRecord->macPath), lacFileName);
            lpRecord->mpHandle     = lhFile;
            lpRecord->mu64Position = 0;
            lpRecord->miFlags      = luMode;
            *lppOutHandle = lpRecord;
            return 0;
        }

        if (!CallErrorCallback(2))
            Sleep(INFINITE);
        return -2;
    }

    // Close @0x828F9D90. CloseHandle the record's HANDLE; on success return the slot to the pool.
    int DevicePhysicalX360::Close(Handle::DeviceHandle lpHandle)
    {
        FileHandleRecord& lRecord = *static_cast<FileHandleRecord*>(lpHandle);
        if (CloseHandle(lRecord.mpHandle))
        {
            const s8 lsIndex = mHandlePool.GetObjectIndex(&lRecord);
            mHandlePool.PushIndex(lsIndex);
            return 0;
        }

        if (!CallErrorCallback(4))
            Sleep(static_cast<DWORD>(-1));
        return -2;
    }

    // Read @0x828DE9F0. ReadFile at the record's HANDLE into lpBuffer; on success advance the
    // record's running position by the byte count and report it.
    int DevicePhysicalX360::Read(Handle::DeviceHandle lpHandle, void* lpBuffer, u32 luSize,
                                 u32* lpuOutResult)
    {
        FileHandleRecord& lRecord = *static_cast<FileHandleRecord*>(lpHandle);

        DWORD ldwRead;
        if (ReadFile(lRecord.mpHandle, lpBuffer, luSize, &ldwRead, NULL))
        {
            lRecord.mu64Position += ldwRead;
            *lpuOutResult = static_cast<u32>(ldwRead);
            return 0;
        }

        if (!CallErrorCallback(0))
            Sleep(static_cast<DWORD>(-1));
        return -2;
    }

    // ARTIST828DEAA0..828DEB90, raw original instructions. Write failures
    // return-2 directly; the read-side disk-error callback is not used here.
    int DevicePhysicalX360::Write(Handle::DeviceHandle lpHandle, const void* lpBuffer,
                                  u32 luSize, u32* lpuOutResult)
    {
        FileHandleRecord& lrRecord = *static_cast<FileHandleRecord*>(lpHandle);
        CGS_ASSERT_STREAM_AT((lrRecord.miFlags & KU_X360_OPEN_FLAG_WRITE) != 0, "File is read only\n",
            "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\filesystem\\Devices/CgsPhysicalX360Device.cpp",
            209);
        DWORD luWritten;
        if (WriteFile(lrRecord.mpHandle, lpBuffer, luSize, &luWritten, 0))
        {
            lrRecord.mu64Position += luWritten;
            *lpuOutResult = luWritten;
            return 0;
        }
        return -2;
    }

    // Seek @0x828DEB98. If the request equals the record's current position, report it without a
    // syscall; otherwise SetFilePointerEx (FILE_BEGIN) and store the new position back into the
    // record. The asm compares against the record's position word at +0 and writes the result to
    // both the record and the out param.
    int DevicePhysicalX360::Seek(Handle::DeviceHandle lpHandle, u64 lu64Offset,
                                 u64* lpu64OutPosition)
    {
        FileHandleRecord& lRecord = *static_cast<FileHandleRecord*>(lpHandle);

        if (lu64Offset == lRecord.mu64Position)
        {
            *lpu64OutPosition = lRecord.mu64Position;
            return 0;
        }

        LARGE_INTEGER lDistance, lNew;
        lDistance.QuadPart = static_cast<LONGLONG>(lu64Offset);
        if (SetFilePointerEx(lRecord.mpHandle, lDistance, &lNew, FILE_BEGIN))
        {
            lRecord.mu64Position = static_cast<u64>(lNew.QuadPart);
            *lpu64OutPosition = static_cast<u64>(lNew.QuadPart);
            return 0;
        }

        if (!CallErrorCallback(1))
            Sleep(static_cast<DWORD>(-1));
        return -2;
    }

    // OpenDirectory @0x828F9E40. Validate the name format and the entry buffer; resolve the path
    // exactly as Open (normalize, "<drive>:\\<rest>"), append "\\*.*", FindFirstFileA, then fill up
    // to liMaxEntries DirectoryEntry records (FindNextFileA for the rest). Claim a pool slot to
    // hold the find HANDLE, hand back the entry count and the slot. The X360 builds the wildcard
    // path with CgsCore::AppendString and walks the results into the caller's entry array.
    int DevicePhysicalX360::OpenDirectory(const char* lpcPath, void* lpEntryBuffer,
                                          u32 luMaxEntries, u32* lpuOutCount,
                                          Handle::DeviceHandle* lppOutHandle)
    {
        CGS_ASSERT_STREAM_AT(lpcPath[0] == '/' || lpcPath[0] == '\\', "Name is invalid format: " << lpcPath << "\n",
                             CGS_ARTIST_PHYSICAL_DEVICE_FILE, 278);
        CGS_ASSERT_STREAM_AT(lpEntryBuffer != 0 && lpuOutCount != 0 && static_cast<s32>(luMaxEntries) >= 1,
                             "Must supply a buffer for at least 1 entry\n", CGS_ARTIST_PHYSICAL_DEVICE_FILE, 279);

        char lacName[256];
        CgsCore::StrCpy(lacName, sizeof(lacName), lpcPath + 1);
        for (s32 liChar = 0; lacName[liChar]; ++liChar)
        {
            if (lacName[liChar] == '/')
                lacName[liChar] = '\\';
        }

        char lacFileName[256];
        for (s32 liChar = 0; lacName[liChar]; ++liChar)
        {
            if (lacName[liChar] == '\\')
            {
                lacName[liChar] = '\0';
                CgsCore::SPrintf(lacFileName, sizeof(lacFileName), "%s:\\%s", lacName, &lacName[liChar + 1]);
                break;
            }
        }
        CgsCore::StrCat(lacFileName, sizeof(lacFileName), "\\*.*");

        DirectoryEntry* lpEntries = static_cast<DirectoryEntry*>(lpEntryBuffer);
        s32 liCount = 0;
        WIN32_FIND_DATAA lFindData;
        HANDLE lhFind = FindFirstFileA(lacFileName, &lFindData);
        if (lhFind != INVALID_HANDLE_VALUE)
        {
            CgsCore::StrCpy(lpEntries[0].macName, sizeof(lpEntries[0].macName), lFindData.cFileName);
            lpEntries[0].miType = 0;
            if (lFindData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
                lpEntries[0].miType = 1;
            else
                lpEntries[0].miType = 2;
            liCount = 1;

            while (liCount < static_cast<s32>(luMaxEntries) && FindNextFileA(lhFind, &lFindData))
            {
                CgsCore::StrCpy(lpEntries[liCount].macName, sizeof(lpEntries[liCount].macName), lFindData.cFileName);
                lpEntries[liCount].miType = 0;
                if (lFindData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
                    lpEntries[liCount].miType = 1;
                else
                    lpEntries[liCount].miType = 2;
                ++liCount;
            }
        }

        FileHandleRecord* lpRecord = mHandlePool.Pop();
        CGS_ASSERT_STREAM_AT(lpRecord != 0, "Out of handles\n", CGS_ARTIST_PHYSICAL_DEVICE_FILE, 355);

        CgsCore::StrCpy(lpRecord->macPath, sizeof(lpRecord->macPath), lacFileName);
        lpRecord->mpHandle     = lhFind;
        lpRecord->mu64Position = 0;
        lpRecord->miFlags      = 0;
        *lppOutHandle = lpRecord;
        *lpuOutCount  = liCount;
        return 0;
    }

    // CloseDirectory @0x828FA8B0. FindClose the find handle (the X360 calls CloseHandle on it,
    // treating an INVALID handle as already closed) and return the slot to the pool.
    int DevicePhysicalX360::CloseDirectory(Handle::DeviceHandle lpHandle)
    {
        FileHandleRecord& lRecord = *static_cast<FileHandleRecord*>(lpHandle);
        if (lRecord.mpHandle == INVALID_HANDLE_VALUE || CloseHandle(lRecord.mpHandle))
        {
            const s8 lsIndex = mHandlePool.GetObjectIndex(&lRecord);
            mHandlePool.PushIndex(lsIndex);
            return 0;
        }

        if (!CallErrorCallback(4))
            Sleep(static_cast<DWORD>(-1));
        return -2;
    }

    // ReadDirectory @0x828DEC30. Continue a directory walk started by OpenDirectory: FindNextFileA
    // on the record's find handle, filling up to liMaxEntries DirectoryEntry records, and report
    // how many were written. Stops early when the find handle is exhausted or invalid.
    int DevicePhysicalX360::ReadDirectory(Handle::DeviceHandle lpHandle, void* lpEntryBuffer,
                                          u32 luMaxEntries, u32* lpuOutCount)
    {
        CGS_ASSERT_STREAM_AT(lpEntryBuffer != 0 && static_cast<s32>(luMaxEntries) != 0 && lpuOutCount != 0, "Invalid params\n",
                             CGS_ARTIST_PHYSICAL_DEVICE_FILE, 394);

        FileHandleRecord* lpRecord = static_cast<FileHandleRecord*>(lpHandle);
        DirectoryEntry* lpEntries = static_cast<DirectoryEntry*>(lpEntryBuffer);
        s32 liCount = 0;
        HANDLE lhFind = lpRecord->mpHandle;
        if (lhFind != INVALID_HANDLE_VALUE)
        {
            WIN32_FIND_DATAA lFindData;
            while (liCount < static_cast<s32>(luMaxEntries) && FindNextFileA(lhFind, &lFindData))
            {
                CgsCore::StrCpy(lpEntries[liCount].macName, sizeof(lpEntries[liCount].macName), lFindData.cFileName);
                lpEntries[liCount].miType = 0;
                if (lFindData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
                    lpEntries[liCount].miType = 1;
                else
                    lpEntries[liCount].miType = 2;
                ++liCount;
            }
        }

        *lpuOutCount = liCount;
        return 0;
    }
}
