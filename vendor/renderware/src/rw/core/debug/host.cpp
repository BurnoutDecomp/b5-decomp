// =====================================================================================
// rw::core::debug::host -- low-level host file I/O shims used by the debug script host.
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX; the PowerPC asm is authoritative. No
// reference source and no DecFIGS DWARF hints exist for this TU.
//
//   rw::core::debug::host::Close @0x82BBC668   ->  b _close   (tail-jump)
//   rw::core::debug::host::Read  @0x82BBC670   ->  b _read    (tail-jump)
//   rw::core::debug::host::Write @0x82BBC678   ->  b _write   (tail-jump)
//
// Each entry is a single unconditional branch into the CRT POSIX low-level I/O
// routine (close/read/write over an integer file handle). On MSVC these live in
// <io.h> under the underscore-prefixed names. The shims are pass-through: same
// arguments, same return value (bytes transferred / 0 / -1 on error).
// =====================================================================================

#include "rw/core/debug/host.h"

#include <io.h>  // _open / _close / _read / _write -- the CRT POSIX low-level file API
#include <fcntl.h>
#include <malloc.h>
#include <string.h>
#include <sys/stat.h>

// PROVISIONAL NAMES: no DWARF/SDK names found. ARTIST reads these adjacent
// read-only strings at 0x82181078 and 0x8218107C from the same base register.
static const char KAC_HOST_DRIVE_PREFIX[] = "D:\\";
static const char KAC_HOST_NET_PREFIX[] = "net:\\";

// The host API uses its own compact flag word. Mode 1 is read-only; the remaining bits map to
// the CRT write/read-write/append/create/truncate/binary flags. SaveState passes 0x32
// (write + create + truncate), while ExecuteScript passes 1.
int rw::core::debug::host::Open(const char* FileName, int OpenFlag)
{
    int liFlags = 0;
    int liPermission = 0;
    if (OpenFlag & 0x02) liFlags |= _O_WRONLY;
    if (OpenFlag & 0x04) liFlags |= _O_RDWR;
    if (OpenFlag & 0x08) liFlags |= _O_APPEND;
    if (OpenFlag & 0x10)
    {
        liFlags |= _O_CREAT;
        liPermission = _S_IWRITE;
    }
    if (OpenFlag & 0x20) liFlags |= _O_TRUNC;
    if (OpenFlag & 0x40) liFlags |= _O_BINARY;

    // This Xenon host shim has no DecFIGS body. ARTIST 0x82BBC570-0x82BBC63C
    // compares the prefixes case-insensitively and builds other paths on the stack.
    const char* lpcPath = FileName;
    if (_strnicmp(KAC_HOST_DRIVE_PREFIX, FileName, sizeof(KAC_HOST_DRIVE_PREFIX) - 1) != 0 &&
        _strnicmp(KAC_HOST_NET_PREFIX, FileName, sizeof(KAC_HOST_NET_PREFIX) - 1) != 0)
    {
        // 0x82BBC5D0 reserves strlen(FileName) + four bytes for the prefix and NUL.
        char* lpcDevicePath = static_cast<char*>(_alloca(strlen(FileName) + sizeof(KAC_HOST_DRIVE_PREFIX)));
        lpcPath = lpcDevicePath;
        strcpy(lpcDevicePath, KAC_HOST_DRIVE_PREFIX);
        strcat(lpcDevicePath, FileName);
    }

    return liPermission ? _open(lpcPath, liFlags, liPermission) : _open(lpcPath, liFlags);
}

namespace rw { namespace core { namespace debug { namespace host {

    // X360 0x82BBC668:  b _close
    int Close(int FileHandle)
    {
        return _close(FileHandle);
    }

    // X360 0x82BBC670:  b _read
    int Read(int FileHandle, void* DstBuf, unsigned int MaxCharCount)
    {
        return _read(FileHandle, DstBuf, MaxCharCount);
    }

    // X360 0x82BBC678:  b _write
    int Write(int FileHandle, const void* Buf, unsigned int MaxCharCount)
    {
        return _write(FileHandle, Buf, MaxCharCount);
    }

} } } }  // namespace rw::core::debug::host
