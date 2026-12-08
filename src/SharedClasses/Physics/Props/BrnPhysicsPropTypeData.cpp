#include "SharedClasses/Physics/Props/BrnPhysicsPropTypeData.h"
#include "GameShared/GameClasses/System/Resource/CgsResourceLoadBase.h"  // CgsResource::GetLoadBase64
#include "rw/rwcore_structs.h"                                            // rw::Resource

// Out-of-line body for BrnPhysics::Props::PropTypeData::IsLamppost.
//
// Reconstructed store-for-store from the X360 ARTIST asm at 0x822A1A00: load the
// 32-bit id at console offset 0x58 -- muSceneUriId, per the DWARF member order (an earlier
// pass named it muGraphicsId from what this body does with it; GetGraphicsId() is retained
// as an alias accessor) -- and return true when it matches any of eight fixed lamppost
// prop ids (the literal `lis r10,N; ori r10,r10,M` constants in the disasm). Any other id
// returns false. The pseudocode renders the constants in decimal; the hex literals from
// the disasm are noted alongside each.
//
// Callers (X360 xrefs): BrnWorld::PropEntityInstance::InitialiseFromData and
// BrnPhysics::Props::PropManager::SetupAndValidatePropContact.

namespace BrnPhysics
{
namespace Props
{
    bool PropTypeData::IsLamppost() const
    {
        return muSceneUriId == 0x50F5Bu ||  // ARTIST 0x822A1A00-0x822A1A10
               muSceneUriId == 0x68984u ||  // ARTIST 0x822A1A14-0x822A1A20
               muSceneUriId == 0x689BDu ||  // ARTIST 0x822A1A24-0x822A1A30
               muSceneUriId == 0x68AE4u ||  // ARTIST 0x822A1A34-0x822A1A40
               muSceneUriId == 0x689C4u ||  // ARTIST 0x822A1A44-0x822A1A50
               muSceneUriId == 0x689CBu ||  // ARTIST 0x822A1A54-0x822A1A60
               muSceneUriId == 0x6894Cu ||  // ARTIST 0x822A1A64-0x822A1A70
               muSceneUriId == 0x68964u;    // ARTIST 0x822A1A74-0x822A1A84
    }
}
}
