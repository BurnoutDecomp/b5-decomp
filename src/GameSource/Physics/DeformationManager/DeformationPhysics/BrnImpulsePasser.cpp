#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnImpulsePasser.h"

#define BRN_IMPULSEPASSER_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Physics/DeformationManager/DeformationPhysics/BrnImpulsePasser.cpp"

#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT

// BrnPhysics::Deformation::ImpulsePasser -- out-of-line bodies. ⭐ TU CREATED 2026-08-14
// (deformation-mount wave): the header has always said "bodies are owned by the BrnImpulsePasser
// TU", but no such TU existed -- every method was declare-only. The first in-tree caller
// (DeformableObject::ResetSensors @0x82623D60) landed this wave and needs SetCollidableBodyMap.
//
// SetCollidableBodyMap has NO out-of-line X360 export: the console INLINES it at the ResetSensors
// call site, where its body is fully attested (0x82623EB8..0x82623F00):
//   cmpwi liIndex, 0        ; blt -> assert
//   cmpwi liIndex, 0x19     ; bge -> assert   (25 == KI_MAX_COLLIDABLE_BODIES)
//   assert "liIndex >= 0 && liIndex < KI_MAX_NUM_COLLIDABLE_BODIES_PER_DEFORMABLE_OBJECT"
//          (file ../Physics/DeformationManager/DeformationPhysics/BrnImpulsePasser.cpp, line 135
//          == THIS function's authored home; non-gating tripwire, fire-and-continue)
//   stwx sensorPtr, 4*(liIndex + 0x639)(owner)  ; == mapCollidableBodies[liIndex] = lpBody
//     (owner+0x18E4 is DeformableObject::mImpulsePasser's map base; the console slot is 4 bytes,
//      the host slot is the widened pointer -- access is by member name, never raw offset).
//
// The remaining methods (Construct/Destruct/Prepare/Release/PassOnImpulse/ApplyLocalImpulse/
// ClearVariables) stay declare-only until a caller lands them with their own asm witness.

namespace BrnPhysics
{
namespace Deformation
{
    // =============================================================================================
    // ClearVariables / Construct -- ⭐⭐ ADDED 2026-08-15 (walls leg 8). The 25-slot chain map was
    // NEVER INITIALISED in this build, and that is an access violation waiting for the first real
    // pass-on: PassOnImpulse dereferences `mapCollidableBodies[index]` unconditionally (the console
    // fires-and-continues past its own NULL assert), so an uninitialised slot is a wild virtual call.
    // ⚠️⚠️ AND THE NULL ASSERT CANNOT CATCH IT: uninitialised heap is rarely zero, so
    // `mapCollidableBodies[i] != nullptr` PASSES on garbage and the crash happens anyway. (The
    // campaign has hit this exact shape before -- a non-null garbage pointer defeats a null assert.)
    // ⭐ THE ASM WITNESS WAS ALREADY ON RECORD, one wave early: BrnDeformableObject_Lifecycle.cpp's
    // ClearVariables carries a RECONCILE NOTE that the PS3 out-of-line
    // DeformableObject::ClearVariables @0x6BEEC4 also runs ImpulsePasser::Construct(&mImpulsePasser)
    // -- the "+6372 25-dword zero" an earlier read had mistaken for a scratch header. This lands
    // that note. Zeroing a pointer map cannot fabricate physics; it only makes an unbound slot
    // detectable instead of undefined.
    // =============================================================================================
    void ImpulsePasser::ClearVariables()
    {
        for ( s32 liIndex = 0; liIndex < KI_MAX_COLLIDABLE_BODIES; ++liIndex )
        {
            mapCollidableBodies[liIndex] = 0;
        }
    }

    void ImpulsePasser::Construct()
    {
        ClearVariables();
    }

    // PS3 0x6B50CC (inlined on X360 at DeformableObject::Prepare 0x826421F8..0x82642204: 25 x stw 0).
    bool ImpulsePasser::Prepare()
    {
        ClearVariables();
        return true;
    }

    // Inline-attested at ResetSensors @0x82623EB8..0x82623F00 (see the TU banner).
    void ImpulsePasser::SetCollidableBodyMap(s32 liIndex, CollidableBody* lpBody)
    {
        CGS_ASSERT_AT(liIndex >= 0 && liIndex < KI_MAX_COLLIDABLE_BODIES,
                      "liIndex >= 0 && liIndex < KI_MAX_NUM_COLLIDABLE_BODIES_PER_DEFORMABLE_OBJECT",
                      "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Physics/DeformationManager/DeformationPhysics/BrnImpulsePasser.cpp", 135);
        mapCollidableBodies[liIndex] = lpBody;
    }

    // =============================================================================================
    // PassOnImpulse -- ⭐ ADDED 2026-08-14 (deformation-mount wave) from the PS3 twin.
    //
    // ⭐⭐ THE X360 HOLE IS CLOSED 2026-09-05 (momentum wave) AND IT CONFIRMS THE PS3-DERIVED BODY
    // POINT FOR POINT. ApplyLocalImpulse's `bl 0x825BA400` names the entry; ppcdis.py now decodes
    // VMX128 (tools/re/build_vmx_table.py), so 0x825BA400..0x825BA4A4 reads straight out of the
    // image: r3 == this, r4 == the index byte (`clrlwi r31, r4, 0x18`), r5 == the params, v1 ==
    // the passed magnitude (`vmr128 v127, v1`).
    //     0x825BA428  cmplwi r31, 0x19          the index < 25 bound
    //     0x825BA434  BeginAssert/FireAssert/EndAssert, line 0x9C == 156 -- FIRE AND CONTINUE
    //     0x825BA450  slwi r31,r31,2 ; lwzx r11,r31,r29     mapCollidableBodies[index]
    //     0x825BA45C  the != NULL assert, line 0x9D == 157 -- ALSO fire-and-continue, and the
    //                 console then RE-LOADS the same slot at 0x825BA47C and calls it anyway
    //     0x825BA488  lwz r11,0(r3) ; lwz r11,4(r11) ; bctrl    VTABLE SLOT 1
    // i.e. exactly what this body already did. Both asserts are non-gating on ARTIST as well as
    // on PS3, and slot 1 of CollidableBody is RecievePassedOnImpulse. Nothing changed; the
    // provenance did.
    //
    // The PS3 twin (@0x6B4FB8, 61 instr, DecFIGS) says the same:
    //   * assert lu8ReceivingBodyIndex < 25 ("lu8ReceivingBodyIndex < KI_MAX_NUM_COLLIDABLE_
    //     BODIES_PER_DEFORMABLE_OBJECT", BrnImpulsePasser.cpp:156, fire-and-continue);
    //   * assert the slot is wired ("mapCollidableBodies[lu8ReceivingBodyIndex] != NULL", :157,
    //     fire-and-continue -- the PS3 falls back through and CALLS anyway; kept);
    //   * virtual-dispatch the impulse into the slot's body: the PS3 calls vtable slot 1
    //     (`lwz r11, 4(vptr)`), which in CollidableBody's declared order is
    //     RecievePassedOnImpulse -- semantically the pass-on receipt.
    // Caller: DeformationSensor::RecievePassedOnImpulse (the chain forward).
    // =============================================================================================
    void ImpulsePasser::PassOnImpulse(u8 lu8Index, const ImpulseParams* lpImpulseParams,
                                      VecFloat lvfHierarchicalImpulse)
    {
        // Asserts on the unity path's BrnImpulsePasser.cpp:156/157 (string 0x820929A8).
        CGS_ASSERT_AT(static_cast<s32>(lu8Index) < KI_MAX_COLLIDABLE_BODIES,
                      "lu8ReceivingBodyIndex < KI_MAX_NUM_COLLIDABLE_BODIES_PER_DEFORMABLE_OBJECT",
                      BRN_IMPULSEPASSER_CPP_FILE, 156);
        CGS_ASSERT_AT(mapCollidableBodies[lu8Index] != 0,
                      "mapCollidableBodies[lu8ReceivingBodyIndex] != NULL",
                      BRN_IMPULSEPASSER_CPP_FILE, 157);

        // The console calls through regardless (fire-and-continue past both asserts).
        mapCollidableBodies[lu8Index]->RecievePassedOnImpulse(lpImpulseParams, lvfHierarchicalImpulse);
    }
}
}
