#include "SDKs/EATech/rwcore/filesys/device.h"  // rw::core::filesys::DeviceDriver (shared home)

#include <cstring>  // strcpy

// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   rw::core::filesys::DeviceDriver::DeviceDriver @ 0x82BBD548
//
// Constructor: installs the DeviceDriver vtable at offset 0 and copies the device
// name (a null-terminated string, copied including its terminator) into the inline
// name buffer beginning at offset 4.
//
// The DeviceDriver class itself is defined once in device.h; this TU homes the
// constructor.
//
// The compiler-generated `vector deleting destructor` (0x82661060) is intentionally
// omitted â€” it is a thunk (vtable install + conditional operator delete), not source.

namespace rw
{
    namespace core
    {
        namespace filesys
        {
            DeviceDriver::DeviceDriver(const char* pName)
            {
                // ARTIST 0x82BBD560 uses the same XDK strcpy expansion as
                // the absolute path copy in Handle::Handle at 0x82BBF99C.
                ::strcpy(mDeviceName, pName);
            }
        }
    }
}
