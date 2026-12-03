// XDK size optimization: ARTIST compiled the RenderWare core filesys library for size
// (record-form cr0 null tests, e.g. AsyncOp::DoClose 0x82BBE028 `cmplwi r3,0`;
// Stream::readcallback 0x82BC0598 and Handle::~Handle 0x82BBD6A0 match only so).
#if defined(_XBOX) && defined(_MSC_VER)
#pragma optimize("s", on)
#endif
#include "SDKs/EATech/rwcore/filesys/xenonfiledriver.h"
#include <xtl.h>
#include <cstring>
#include <cstddef>

namespace rw { namespace core { namespace filesys {
    // These are genuine native CRT-owned driver instances, not per-Manager
    // adapters. The pointer table registers DVD, cache, then network after null.
    NullFileDriver gNullFileDriver("null:");
    XenonFileDeviceDriver gDVDFileDriver("D:");
    XenonFileDeviceDriver gCacheFileDriver("CACHE:");
    XenonFileDeviceDriver gNetworkFileDriver("NET:");
    DeviceDriver* const gaBuiltinDeviceDrivers[3] =
        {&gDVDFileDriver, &gCacheFileDriver, &gNetworkFileDriver};

    // ARTIST 0x82BBE6F8 and 0x82BBE928 initialize the native 16-byte
    // file record. The X360 SDK map corroborates the DeviceFileHandle methods.
    class DeviceFileHandle
    {
    public:
        explicit DeviceFileHandle(HANDLE lhFile) : mhFile(lhFile), muPosition(0) {}

        static void* operator new(size_t luSize)
        {
            return Manager::Allocate(luSize);
        }

        static void operator delete(void* lpBlock)
        {
            gpFileSysAllocator->Free(lpBlock, 0);
        }

        HANDLE GetHandle() const { return mhFile; }
        u64 GetPos() const { return muPosition; }
        void SetPos(u64 luPosition) { muPosition = luPosition; }
        void MovePointer(unsigned long luBytes) { muPosition += luBytes; }

        static void CheckLayout()
        {
            CGS_STATIC_ASSERT(sizeof(DeviceFileHandle) == 16, "ARTIST Xenon handle allocation");
            CGS_STATIC_ASSERT(offsetof(DeviceFileHandle, mhFile) == 0, "ARTIST Xenon handle field");
            CGS_STATIC_ASSERT(offsetof(DeviceFileHandle, muPosition) == 8, "ARTIST Xenon cached cursor");
        }

    private:
        HANDLE mhFile;
        u64 muPosition;
    };

    // ARTIST 0x82BBE73C and 0x82BBE76C test the first signed char and then
    // each subsequent byte as unsigned. A null source rewrites in place.
    char* XenonFileDeviceDriver::ReplaceSlash(char* lpDest, const char* lpcSource)
    {
        char* lpPath = lpDest;
        if (!lpcSource)
            lpcSource = lpDest;
        *lpDest = *lpcSource;
        if (*lpDest)
        {
            u8 luByte;
            do
            {
                if (*lpDest == '/')
                    *lpDest = '\\';
                ++lpcSource;
                ++lpDest;
                luByte = static_cast<u8>(*lpcSource);
                *lpDest = static_cast<char>(luByte);
            } while (luByte);
        }
        return lpPath;
    }

    namespace
    {
        // ARTIST inlines this conversion in FindNext 0x82BBDD7C..0x82BBDDE8 and FindBegin
        // 0x82BBE944..0x82BBE9AC; the size-optimised filesys TU calls it (D19 remaining difference).
        void CopyFindData(DeviceDriver::FindData* lpOut, const WIN32_FIND_DATAA& lrData)
        {
            // Preserve the native FILETIME bit patterns and combine the two size words.
            const u64 luSize = (static_cast<u64>(lrData.nFileSizeHigh) << 32) | lrData.nFileSizeLow;
            u64 luCreationTime, luAccessTime, luModificationTime;
            memcpy(&luCreationTime, &lrData.ftCreationTime, sizeof(luCreationTime));
            memcpy(&luAccessTime, &lrData.ftLastAccessTime, sizeof(luAccessTime));
            memcpy(&luModificationTime, &lrData.ftLastWriteTime, sizeof(luModificationTime));
            lpOut->mCreationTime = luCreationTime;
            lpOut->mAccessTime = luAccessTime;
            lpOut->mModificationTime = luModificationTime;
            lpOut->mSize = luSize;
            strncpy(lpOut->mName, lrData.cFileName, sizeof(lpOut->mName));
            lpOut->mName[255] = 0;
            lpOut->mFlags = 0;
            if (lrData.dwFileAttributes & FILE_ATTRIBUTE_READONLY) lpOut->mFlags = 1;
            if (lrData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) lpOut->mFlags |= 2;
        }
    }

    // ARTIST82BBE558. Flags select access/disposition/cache semantics; only a
    // separator-led path gets this provider's scheme prepended before conversion.
    void* XenonFileDeviceDriver::Open(const char* lpcPath, unsigned int luFlags, Handle**)
    {
        DWORD luAccess = GENERIC_READ;
        DWORD luDisposition = OPEN_EXISTING;
        DWORD luAttributes = FILE_ATTRIBUTE_NORMAL;
        if ((luFlags & 1) == 1)
            luAccess = GENERIC_READ | GENERIC_WRITE;
        switch (luFlags & 6)
        {
        case 2: luDisposition = CREATE_NEW; break;
        case 4: luDisposition = TRUNCATE_EXISTING; break;
        case 6: luDisposition = CREATE_ALWAYS; break;
        }
        if ((luFlags & 0x10) == 0x10)
            luAttributes = FILE_ATTRIBUTE_NORMAL | FILE_FLAG_NO_BUFFERING;
        if ((luFlags & 8) == 8)
            luAttributes |= FILE_FLAG_SEQUENTIAL_SCAN;
        char lacPath[256];
        if (*lpcPath == '/' || *lpcPath == '\\')
        {
            strcpy(lacPath, mDeviceName);
            strcat(lacPath, lpcPath);
        }
        else
        {
            strcpy(lacPath, lpcPath);
        }
        ReplaceSlash(lacPath, 0);
        HANDLE lHandle = CreateFileA(lacPath, luAccess, FILE_SHARE_READ, 0,
                                      luDisposition, luAttributes, 0);
        if (lHandle == INVALID_HANDLE_VALUE) return 0;
        return new DeviceFileHandle(lHandle);
    }
    void XenonFileDeviceDriver::Close(void* lpFile)
    {
        CloseHandle(static_cast<DeviceFileHandle*>(lpFile)->GetHandle());
        // ARTIST 0x82BBDA68 releases the driver record through the allocator.
        delete static_cast<DeviceFileHandle*>(lpFile);
    }

    // ARTIST82BBDAB8: failure is routed through the Manager's actual callback;
    // false stops indefinitely. The transfer count still updates the cached cursor.
    unsigned int XenonFileDeviceDriver::Read(void* lpFile, void* lpBuffer, unsigned int luSize,
                                             DeviceDriver*, void*)
    {
        DeviceFileHandle* lp = static_cast<DeviceFileHandle*>(lpFile);
        DWORD luRead;
        if (!ReadFile(lp->GetHandle(), lpBuffer, luSize, &luRead, 0))
        {
            // The handler is read before GetLastError (ARTIST r30 at 0x82BBDAE8): the callee
            // expression Manager::GetInstance()->GetErrorHandler() (DWARF manager.h:92/:134).
            if (!Manager::GetInstance()->GetErrorHandler()(GetLastError())) Sleep(INFINITE);
        }
        lp->MovePointer(luRead);
        return luRead;
    }
    unsigned int XenonFileDeviceDriver::Write(void* lpFile, const void* lpBuffer,
                                              unsigned int luSize, DeviceDriver*, void*)
    {
        DeviceFileHandle* lp = static_cast<DeviceFileHandle*>(lpFile);
        DWORD luWritten;
        WriteFile(lp->GetHandle(), lpBuffer, luSize, &luWritten, 0);
        lp->MovePointer(luWritten);
        return luWritten;
    }

    // ARTIST82BBDBA0 ignores the generic origin argument and seeks absolutely.
    // On failure the32-bit current-position query is zero-extended into the cursor.
    u64 XenonFileDeviceDriver::Seek(void* lpFile, u64 luPosition, int, DeviceDriver*, void*)
    {
        DeviceFileHandle* lp = static_cast<DeviceFileHandle*>(lpFile);
        if (luPosition == lp->GetPos()) return luPosition;
        LARGE_INTEGER lPosition, lResult;
        lPosition.QuadPart = static_cast<LONGLONG>(luPosition);
        u64 luResult;
        if (!SetFilePointerEx(lp->GetHandle(), lPosition, &lResult, FILE_BEGIN))
            luResult = static_cast<u32>(SetFilePointer(lp->GetHandle(), 0, 0, FILE_CURRENT));
        else
            luResult = static_cast<u64>(lResult.QuadPart);
        lp->SetPos(luResult);
        return luResult;
    }
    u64 XenonFileDeviceDriver::GetSize(void* lpFile)
    {
        const HANDLE lhFile = static_cast<DeviceFileHandle*>(lpFile)->GetHandle();
        LARGE_INTEGER lSize;
        const BOOL lbSucceeded = ::GetFileSizeEx(lhFile, &lSize);
        u64 luSize;
        if (lbSucceeded == TRUE)
            luSize = static_cast<u64>(lSize.QuadPart);
        else
            luSize = 0;
        return luSize;
    }
    bool XenonFileDeviceDriver::Resize(void* lpFile, u64 luSize)
    {
        DeviceFileHandle* lp = static_cast<DeviceFileHandle*>(lpFile);
        HANDLE lhFile = lp->GetHandle();
        LARGE_INTEGER lZero, lPrevious, lSize;
        lZero.QuadPart = 0;
        lSize.QuadPart = static_cast<LONGLONG>(luSize);
        const BOOL lbResult = SetFilePointerEx(lhFile, lZero, &lPrevious, FILE_CURRENT) &&
            SetFilePointerEx(lhFile, lSize, 0, FILE_BEGIN) &&
            SetEndOfFile(lhFile) &&
            SetFilePointerEx(lhFile, lPrevious, 0, FILE_BEGIN);
        if (lbResult)
            lp->SetPos(static_cast<u64>(lPrevious.QuadPart));
        return lbResult == TRUE;
    }
    u64 XenonFileDeviceDriver::QueryLocation(void* lpFile)
    {
        const u64 lu64Key = XGetFilePhysicalSortKey(static_cast<DeviceFileHandle*>(lpFile)->GetHandle());
        u64 lu64Location = 0;
        if (lu64Key != static_cast<DWORD>(-1))
            lu64Location = lu64Key << 11;
        return lu64Location;
    }
    bool XenonFileDeviceDriver::Delete(const char* lpcPath)
    {
        char lacPath[256];
        ReplaceSlash(lacPath, lpcPath);
        return DeleteFileA(lacPath) == TRUE;
    }
    bool XenonFileDeviceDriver::Move(const char* lpcFrom, const char* lpcTo)
    {
        char lacTo[256], lacFrom[256];
        ReplaceSlash(lacTo, lpcTo);
        ReplaceSlash(lacFrom, lpcFrom);
        return MoveFileA(lacFrom, lacTo) == TRUE;
    }
    void* XenonFileDeviceDriver::FindBegin(const char* lpcPath, FindData* lpData)
    {
        DeviceFileHandle* lpFile = 0;
        char lacPath[256];
        ReplaceSlash(lacPath, lpcPath);
        WIN32_FIND_DATAA lData;
        HANDLE lHandle = FindFirstFileA(lacPath, &lData);
        if (lHandle != INVALID_HANDLE_VALUE)
        {
            lpFile = new DeviceFileHandle(lHandle);
            if (lpData)
                CopyFindData(lpData, lData);
        }
        return lpFile;
    }
    bool XenonFileDeviceDriver::FindNext(void* lpFind, FindData* lpData)
    {
        const HANDLE lHandle = static_cast<DeviceFileHandle*>(lpFind)->GetHandle();
        WIN32_FIND_DATAA lData;
        const bool lbResult = FindNextFileA(lHandle, &lData) == TRUE;
        if (lbResult && lpData) CopyFindData(lpData, lData);
        return lbResult;
    }
    bool XenonFileDeviceDriver::FindEnd(void* lpFind)
    {
        const bool lbResult = CloseHandle(static_cast<DeviceFileHandle*>(lpFind)->GetHandle()) == TRUE;
        delete static_cast<DeviceFileHandle*>(lpFind);
        return lbResult;
    }
    bool XenonFileDeviceDriver::DirectoryCreate(const char* lpcPath)
    {
        char lacPath[256];
        ReplaceSlash(lacPath, lpcPath);
        return CreateDirectoryA(lacPath, 0) == TRUE;
    }
    bool XenonFileDeviceDriver::DirectoryRemove(const char* lpcPath)
    {
        char lacPath[256];
        ReplaceSlash(lacPath, lpcPath);
        return RemoveDirectoryA(lacPath) == TRUE;
    }
    void XenonFileDeviceDriver::AssertNativeLayout()
    {
        CGS_STATIC_ASSERT(sizeof(NullFileDriver) == 20, "ARTIST null driver span");
        CGS_STATIC_ASSERT(sizeof(XenonFileDeviceDriver) == 20, "ARTIST Xenon driver span");
        DeviceFileHandle::CheckLayout();
        CGS_STATIC_ASSERT(sizeof(WIN32_FIND_DATAA) == 0x140, "ARTIST native find-data stack extent");
        CGS_STATIC_ASSERT(offsetof(WIN32_FIND_DATAA, ftCreationTime) == 4, "ARTIST native creation time");
        CGS_STATIC_ASSERT(offsetof(WIN32_FIND_DATAA, nFileSizeHigh) == 0x1C, "ARTIST native high file size");
        CGS_STATIC_ASSERT(offsetof(WIN32_FIND_DATAA, cFileName) == 0x2C, "ARTIST native filename");
        CGS_STATIC_ASSERT(sizeof(FindData) == 296, "ARTIST filesystem find data");
        CGS_STATIC_ASSERT(offsetof(FindData, mName) == 40, "ARTIST filesystem find name");
    }
}}}
