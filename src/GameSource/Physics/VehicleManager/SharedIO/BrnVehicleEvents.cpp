// BrnPhysics::Vehicle::RaceCarState ledger functions.
//
//   Clear()      @ 0x8229FFC8  -- zero the whole snapshot, then re-init the affine
//                                 transforms to identity, reset the above-ground test
//                                 result, and seed mfSpeedMPH from its constant.
//   RaceCarState(const RaceCarState&) @ 0x8220A4C0 -- the X360 body is a pure bitwise copy
//                                 of the entire 1120-byte object (memcpy 448 + memcpy 48 +
//                                 VMX 16-byte copies over the matrix region + word loops).
//                                 RaceCarState is trivially copyable, so `= default`
//                                 reproduces it byte-for-byte.
//
// Layout/shape authority: references/DecFIGS/dwarfdump/.../SharedIO/BrnVehicleEvents.h.
// Body authority: the X360 pseudocode/asm at 0x8229FFC8 / 0x8220A4C0. The reconstructed
// member offsets sum to sizeof(RaceCarState) == 1120, matching the memset length, which
// confirms the byte-offset -> named-member mapping below:
//   +496  -> mTransform              (identity affine: 3 unit rows + zero wAxis)
//   +560  -> maWheelTransforms[0..3] (the X360 do-while loop, stride 64, 4 iterations)
//   +480/+484/+486/+488 -> mAboveGroundTestResult.{mfVerticalDistance,mCollisionTag,mbValid}
//   +968  -> mEntityId               (the invalid id, CgsSceneManager::K_INVALID_ENTITY_ID)
// All other re-init stores in the X360 body (the +1100..+1112 bool writes, and the zeroing
// of the AGTR intersection vectors) are already covered by the memset, so they are not
// restated here.
//
// ⭐ [FX-RUMBLE3 2026-09-24] +968 IS mEntityId, NOT mfSpeedMPH. The store at 0x822A009C/0x822A00A0
// is `lwz r8, dword_82CDB5A0` / `stw r8, 0x3C8(r31)`: 0x3C8 == 968, which the u64 mCarAssetAttribKey
// widening (@960, 8 bytes -- see BrnVehicleEvents.h) made mEntityId, not mfSpeedMPH (@972). The word
// at 0x82CDB5A0 image-reads 0xFFFFFFFF (x360rd) and findinit finds only two READERS of it (this
// store and 0x82306D3C), no CRT writer -- it is the DWARF's `const EntityId K_INVALID_ENTITY_ID`
// (CgsEntityId.h), a class-typed const the compiler left in .data. The body used to write a
// "compile-safe placeholder" 0.0f into mfSpeedMPH (a no-op after the memset) and leave mEntityId
// ZERO -- a valid-looking id (owner byte 0 == the world, entity 0) that an id match can hit.

#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleEvents.h"
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"   // CgsSceneManager::K_INVALID_ENTITY_ID

#include <cstring>   // memset

namespace BrnPhysics
{
namespace Vehicle
{

// @0x8229FFC8
void RaceCarState::Clear()
{
    u32 luWheel;   // DWARF BrnVehicleEvents.h:654

    // X360: memset(this, 0, 1120). sizeof(RaceCarState) == 1120 by construction.
    memset(this, 0, sizeof(*this));

    // +496: the body transform is reset to the identity affine.
    mTransform.SetIdentity();

    // +968 (0x822A0098..0x822A00A0, before the wheel loop): the entity id is the invalid id
    // (dword_82CDB5A0 == 0xFFFFFFFF == K_INVALID_ENTITY_ID). mfSpeedMPH (@972) keeps the memset's 0.
    mEntityId = CgsSceneManager::K_INVALID_ENTITY_ID;

    // +560: each of the four wheel transforms is reset to identity (the do-while loop).
    for (luWheel = 0; luWheel < 4; ++luWheel)
    {
        maWheelTransforms[luWheel].SetIdentity();
    }

    // +448: DWARF's header-inline AboveGroundTestResult::Reset (0x822A0134..0x822A0158: vspltisw 0, two
    // stvx128, the tag halfwords, the distance, the valid byte).
    mAboveGroundTestResult.Reset();

    // 0x822A015C..0x822A0170: the trailing flag bytes and the driver type are stored explicitly after the
    // memset too (r11 == 0): mbIsDriveable +0x44C, mbIsWedgedInWorld +0x451, mbIsFrontRayOccluded +0x450,
    // mbIsHidden +0x452, mbContactingWall +0x453, meDriverType +0x458.
    mbIsDriveable        = false;
    mbIsWedgedInWorld    = false;
    mbIsFrontRayOccluded = false;
    mbIsHidden           = false;
    mbContactingWall     = false;
    meDriverType         = E_DRIVER_TYPE_PLAYER;
}

}
}
