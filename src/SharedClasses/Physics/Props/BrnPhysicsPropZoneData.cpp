#include "SharedClasses/Physics/Props/BrnPhysicsPropZoneData.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"  // StrStreamBase (the PropCellId trace formatter below)

// BrnPhysics::Props::PropZoneData methods.
// Reconstructed from BURNOUT_X360_ARTIST.XEX. All asserts are non-gating tripwires (execution
// continues past a failed assert), matching the X360 control flow exactly.
namespace BrnPhysics
{
namespace Props
{
    // ========================================================================
    // X360 @ 0x822A3FD0 (48 insns) -- the cell-id trace formatter.
    // ------------------------------------------------------------------------
    // Used by PropCellManager::ActivateCell / DeactivateCell's "Activating cell: " /
    // "Deactivating cell: " debug lines, so it is on the prop streaming path whenever the
    // log channel is enabled.
    //
    // The asm spills the by-value cell id to the stack and reads it back as TWO halfwords
    // (`lhz r30, arg_1C` / `lhz r29, arg_1C+2`) -- i.e. muX then muZ, never as one 32-bit
    // word. That is the same two-u16 convention the header banner pins, and it is why this
    // body reads the named fields: a u32 view would print (X<<16)|Z on the big-endian
    // console but (Z<<16)|X on our little-endian host.
    //
    // Validity is tested X-first then Z (0x822A3FEC / 0x822A3FF8, each against 0xFFFF),
    // which is exactly PropCellId::IsValid(). The two numeric appends go through
    // sub_821F0E50, whose format string is "%d" -- the SIGNED overload, which is what the
    // u16 -> int integral promotion selects here anyway.
    CgsDev::StrStreamBase& operator<<(CgsDev::StrStreamBase& lrStream, PropCellId lCellId)
    {
        if (lCellId.IsValid())
        {
            lrStream << "X: " << lCellId.GetX() << " Z: " << lCellId.GetZ();
        }
        else
        {
            lrStream << "Invalid Cell Id";
        }
        return lrStream;
    }
}
}
