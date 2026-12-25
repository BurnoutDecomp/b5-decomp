#include "types.hpp"
#include "GameSource/Physics/ContactSpies/BrnContactSpyInterface.h"  // BrnPhysics::ContactSpy::ContactSpyInterface (canonical home)
#include "GameShared/GameClasses/Core/CgsAssert.h"                    // CGS_ASSERT

// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   (BrnPhysics::ContactSpy::ContactSpyInterface)
//
//   Construct @ 0x82A61A18:
//       *this = 0;
//       return this;
//
// Trivial in-place constructor shared by every IO input-buffer (16 call sites):
// it clears the leading 32-bit field of the contact-spy interface and returns
// the object pointer. The struct definition now lives in the canonical header
// (above) so the RaceCarEntityModuleIO IO-buffer unlock can embed it by value.

namespace BrnPhysics
{
namespace ContactSpy
{
    ContactSpyInterface* ContactSpyInterface::Construct()
    {
        // The console clears the (32-bit) pointer slot; on this host the slot IS the pointer.
        // (PROMOTED 2026-08-06: was `muField0 = 0;` over a u32 stand-in slot -- see the header.)
        mpData = 0;
        return this;
    }

}
}
