#include "rw/core/debug/DebugCriticalSection.h"

// rw::core::debug::detail::DebugCriticalSection - store-for-store ports of the X360 wrappers.
// The X360 calls the Rtl* critical-section entry points; on PC these are the InitializeCriticalSection /
// EnterCriticalSection / LeaveCriticalSection Win32 APIs (same routines, the Rtl* names are the
// ntdll-level aliases the X360 linked against).

namespace rw { namespace core { namespace debug { namespace detail {

    // The host storage is DWARF's `char mData[32]` (debugcriticalsection.h:63); the Xenon bodies pass its address to the
    // critical-section entry points as a CRITICAL_SECTION (ARTIST 0x82BBC4A0 / 0x82BBC4D8 / 0x82BBC4F0: this + 4).

    // ARTIST 0x82BBC4A0. The XDK initializer and the DecFIGS declaration return void.
    void DebugCriticalSection::Create()
    {
        // DWARF debugcriticalsection.h:63 `char mData[32]` holds the host CRITICAL_SECTION (ARTIST 0x82BBC4B4: this + 4).
        InitializeCriticalSection(reinterpret_cast<CRITICAL_SECTION*>(mData));
        mValid = 1;
    }

    // ARTIST 0x82BBC4D8.
    void DebugCriticalSection::Enter()
    {
        if (mValid)
            // DWARF debugcriticalsection.h:63 `char mData[32]` holds the host CRITICAL_SECTION (ARTIST 0x82BBC4E4: this + 4).
            EnterCriticalSection(reinterpret_cast<CRITICAL_SECTION*>(mData));
    }

    // ARTIST 0x82BBC4F0.
    void DebugCriticalSection::Leave()
    {
        if (mValid)
            // DWARF debugcriticalsection.h:63 `char mData[32]` holds the host CRITICAL_SECTION (ARTIST 0x82BBC4FC: this + 4).
            LeaveCriticalSection(reinterpret_cast<CRITICAL_SECTION*>(mData));
    }

}}}}
