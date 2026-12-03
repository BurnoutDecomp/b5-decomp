#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnDeformableObject.h"
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"   // CgsSceneManager::EntityId
#define CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Physics/DeformationManager/DeformationPhysics/BrnDeformableObject.cpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"          // CGS_ASSERT
#include "GameShared/GameClasses/Numeric/CgsRandom.h"       // CgsNumeric::Random
#include "rw/math/vpu/vector3_operation.h"                  // rw::math::vpu::{Dot, Cross, Subtract, ...}

// BrnPhysics::Deformation::DeformableObject::ApplyCarCarImpulse  @0x82624C08
//
// The two-body CAR-ON-CAR shunt impulse ORCHESTRATOR. The hard physics (the impulse solver) lives
// in ExternalPhysicsBody::CalculateCollisionImpulseWithBody; this function wires it up: it computes
// the closing velocity at the contact, early-outs if the cars are separating, asks the solver for
// the impulse, applies the showtime/bounce-boost SHAPING (the part that makes Burnout's takedowns
// feel punchy), and then applies the equal-and-opposite impulse to BOTH cars via ApplySensorImpulse
// (this car with the contact as-is, the other car with the reversed contact + negated impulse).
//
// The X360 build is VMX128 inline assembly. Per project convention (cf. ExternalPhysicsBody.cpp,
// BrnTagPoint.cpp) the body below is the DE-SIMD'd scalar/Vector3 equivalent written against the
// reconstructed members BY NAME -- no __asm, no raw offset pokes. The control flow + the named
// locals are recovered from the DecFIGS body hint (BrnDeformableObject.cpp:1518, which names every
// local: lPointVel/lPoint2Vel/lRelativeMotion/lvfClosingSpeed/lImpulse/lvfInvInertiaA/lvfInvInertiaB/
// lvfRestitution/lvfImpulseMagnitude/lParams/lReverseContact + the bounce-block locals
// lpRaceCarPhysics/lfNormalStressMagnitude/lfMinBouncePower/lfMassFactorScale/lScale/lLinearVelocity)
// and the X360 pseudocode/asm. Bounce constants are pinned to their ARTIST static initializers.

namespace BrnPhysics
{
namespace Deformation
{
    namespace vpu = rw::math::vpu;

    // ARTIST bounce constants, recovered from the CRT initializers named below.
    static const f32     KF_MIN_BOUNCE_STRESS_SQ   = 2000000.0f;                  // unk_82FB81F0 @82C5D598 <- flt_8209D734
    static const Vector3 KVF_BOUNCE_BOOST_SCALE(VecFloat(2.79999995f).mV); // unk_82FB8210 @82C5D4A8 <- flt_8200C6B8
    static const Vector3 KVF_BOUNCE_NOBOOST_SCALE(VecFloat(1.5f).mV); // unk_82FB9E40 @82C5D480 <- flt_820945DC
    static const Vector3 KVF_BOUNCE_CLAMP_MIN(VecFloat(0.75f).mV); // unk_82FB7F70 @82C5D548 <- flt_82004018
    static const Vector3 KVF_BOUNCE_CLAMP_MAX(VecFloat(1.5f).mV); // unk_82FB8040 @82C5D570 <- flt_820945DC
    static const Vector3 KVF_DOUBLE_BOUNCE_DAMP(VecFloat(30.0f).mV); // unk_82FB82F0 @82C5D430 <- flt_82004F5C

    static const f32 KF_BOUNCE_MASS_FACTOR = 0.00066666666f; // flt_8209AF58 = 1/1500
    static const f32 KF_BOUNCE_LATERAL_SCALE = 0.1f; // unk_82FB9B90 @82C5D520 <- flt_82004014
    static const u8 KU_TRAFFIC_ENTITY_OWNER = 2; // mGlobalEntityId owner byte

    // ---------------------------------------------------------------------------------------------
    // ApplyCarCarImpulse
    // ---------------------------------------------------------------------------------------------
    bool DeformableObject::ApplyCarCarImpulse(const StoredImpulseContact& lContact, VecFloat lvfTimeStep,
                                              VecFloat lvfIteration, s32 liSensorIndex,
                                              const CgsNumeric::Random& lRandom)
    {
        // The contact must reference the other car + the sensor on it that owns the contact.
        CGS_ASSERT_AT(lContact.mpOtherSensor  != 0, "lContact.mpOtherSensor", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 1149);
        CGS_ASSERT_AT(lContact.mpOtherVehicle != 0, "lContact.mpOtherVehicle", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 1150);

        ExternalPhysicsBody&       lThisBody  = GetVehicleBody();
        DeformableObject&          lOtherCar  = *lContact.mpOtherVehicle;
        ExternalPhysicsBody&       lOtherBody = lOtherCar.GetVehicleBody();

        // The contact wakes THIS body (asm 0x82624CAC `stb r29(0), 0x70(vehiclePhysics)` == mbFrozen).
        // ⚠️ ONLY this one: the console never clears the OTHER car's frozen byte here, and the
        // banner that used to read "wakes both bodies" was wrong about the console, not about the
        // code. The other car is woken by its own UpdateFreezing once this impulse gives it speed.
        lThisBody.SetFrozen(false);

        // THE CONTACT COOL-DOWN RESET THIS BODY OWNS.
        // asm 0x82624CB4..0x82624CC8:
        //     lwz  r11, 0x194C(this)            ; the attached VehiclePhysics
        //     addi r11, r11, 0x1060             ; mvTimeStandingStill_CoolDown_...
        //     lvx128 v0 ; vrlimi128 v0, v126(0), 4, 0 ; stvx128 v0
        // mask 4 == insert lane 1 == the .y CoolDown lane. Same lane ReadPotentialContact zeroes
        // for both cars on acceptance; the console zeroes it AGAIN here, for the car being solved.
        {
            BrnPhysics::Vehicle::VehiclePhysics* const lpThisVehicle = mVehicleBody.GetVehiclePhysics();
            if (lpThisVehicle != 0)
            {
                lpThisVehicle->mvTimeStandingStill_CoolDown_TimeWithoutTraction_TimeWithTraction.mV.y = 0.0f;
            }
        }

        // -------- closing velocity at the contact --------
        // Velocity of each body at its contact point (linear + omega x r), in world space.
        const Vector3 lPointVel  = lThisBody.GetLocalVelocity(lContact.mPointOnA, rw::physics::WORLD_SPACE);
        const Vector3 lPoint2Vel = lOtherBody.GetLocalVelocity(lContact.mPointOnB, rw::physics::WORLD_SPACE);

        // THE NEGATED NORMAL. The closing-speed test is computed against -mNormal; against
        // +mNormal no car-on-car contact -- race car vs traffic or race car vs race car -- ever
        // transfers momentum.
        //   X360 0x82624CD8  lvx128  v10, r0, r23         ; r23 == &lContact.mNormal (contact+0x20)
        //        0x82624CD4  vslw128 v0, v127, v127       ; v0 == 0x80000000 splat (the sign bit)
        //        0x82624CEC  vxor    v9, v10, v0          ; v9  == -mNormal
        //        0x82624D4C  vsubfp128 v125, v0, v13      ; v125 == pointVelA - pointVelB
        //        0x82624D50  vmsum3fp128 v122, v125, v9   ; closing == dot3(relMotion, -mNormal)
        //        0x82624D54  vcmpgefp128. v0, v126(0), v122 ; `0 >= closing` -> return 0
        // The contact normal points from B to A, so a car CLOSING on the other has
        // dot(relMotion, +normal) < 0 and dot(relMotion, -normal) > 0. With the un-negated normal
        // the `<= 0` gate rejected exactly the contacts it is meant to accept.
        // ⚠️ The same -mNormal is handed to CalculateCollisionImpulseWithBody below
        // (asm 0x82624D8C `vxor v4, v10, v0` -> the v4 argument slot).
        const Vector3 lRelativeMotion = vpu::Subtract(lPointVel, lPoint2Vel);
        const Vector3 lNegatedNormal  = vpu::Negate(lContact.mNormal);          // 0x82624CEC / 0x82624D8C
        const f32     lfClosingSpeed  = vpu::Dot(lRelativeMotion, lNegatedNormal);

        // Separating (or at rest): nothing to do (asm: the `0 >= closingSpeed` early `_restvmx_122(0)`).
        if (lfClosingSpeed <= 0.0f)
            return false;

        // -------- solve the two-body collision impulse --------
        // THE RESTITUTION ARGUMENT IS A HARD ZERO, not
        // GetVehicleWorldRestitution. `vmr128 v5, v126` @0x82624D98 with v126 == vspltisw128 0
        // (@0x82624C94), and the function's xrefs_from carries NO call to
        // GetVehicleWorldRestitution at all (only CalculateCollisionImpulseWithBody,
        // SetJustBounced, IsBounceBoosting and ApplySensorImpulse). The GetVehicleWorldRestitution
        // call that stood here was imported from the WORLD sibling, where the PS3 body really does
        // consult it. A car-on-car shunt in Burnout is perfectly inelastic; cars do not bounce off
        // each other.
        const VecFloat lvfRestitution(0.0f);   // v5 == v126 == 0

        Vector3  lImpulse;        // j * n  (the impulse vector the solver writes)
        VecFloat lvfInvInertiaA;  // this car's inverse effective-mass term
        VecFloat lvfInvInertiaB;  // the other car's inverse effective-mass term
        const VecFloat lvfImpulseMagnitude = lThisBody.CalculateCollisionImpulseWithBody(
            lOtherBody, lContact.mPointOnA, lContact.mPointOnB, lRelativeMotion, lNegatedNormal,
            lvfRestitution, &lImpulse, &lvfInvInertiaA, &lvfInvInertiaB);


        // -------- Showtime / bounce-boost shaping (0x82624DB4..0x82625040) --------
        Vehicle::RaceCarPhysics* lpRaceCarPhysics = AsRaceCarPhysics();
        const bool lbThisInShowtime = lpRaceCarPhysics->IsPlayerVehicleInShowtime();
        if (lbThisInShowtime)
        {
            if ((static_cast<u32>(lOtherCar.GetGlobalEntityId()) >> 24) == KU_TRAFFIC_ENTITY_OWNER)
            {
                const bool lbOverMinStress = vpu::MagnitudeSquared(lImpulse) >= KF_MIN_BOUNCE_STRESS_SQ;
                // v1 = contact+0, r6 = OTHER object's global entity ID (0x82624E68/EA4).
                lpRaceCarPhysics->SetJustBounced(lContact.mPointOnA, true, lbOverMinStress,
                                                lOtherCar.GetGlobalEntityId());

                // Floor only the Y impulse using THIS car's mass and the bounce power.
                // 0x82624EC4 loads VehiclePhysics+0xE0 (mass), not accumulated impulse.
                const f32 lfMinBouncePower = lThisBody.GetMass().mV.x *
                    (lpRaceCarPhysics->IsBounceBoosting() ? KVF_BOUNCE_BOOST_SCALE.mV.x
                                                         : KVF_BOUNCE_NOBOOST_SCALE.mV.x);
                lImpulse.mV.y = (lImpulse.mV.y > lfMinBouncePower) ? lImpulse.mV.y : lfMinBouncePower;

                // 0x82624FB4..FCC: traffic mass / 1500 clamped to [.75,1.5] affects Y.
                // vperm mask 82CDA350 selects {lateral, massScale, lateral, lateral}.
                const f32 lfMassFactor = lOtherBody.GetMass().mV.x * KF_BOUNCE_MASS_FACTOR;
                const f32 lfMassScale = (lfMassFactor < KVF_BOUNCE_CLAMP_MIN.mV.x) ? KVF_BOUNCE_CLAMP_MIN.mV.x
                    : (lfMassFactor > KVF_BOUNCE_CLAMP_MAX.mV.x) ? KVF_BOUNCE_CLAMP_MAX.mV.x : lfMassFactor;
                const rw::math::vpu::VectorIntrinsic lBounceScale = {
                    KF_BOUNCE_LATERAL_SCALE, lfMassScale, KF_BOUNCE_LATERAL_SCALE, KF_BOUNCE_LATERAL_SCALE };
                const Vector3 lvBounceScale(lBounceScale);
                lImpulse = vpu::Mult(lImpulse, lvBounceScale);

                // 0x82624FD8..0x82625004 keeps all velocity lanes, flooring only Y to zero.
                Vector3 lLinearVelocity = lThisBody.GetLinearVelocity();
                lLinearVelocity.mV.y = lLinearVelocity.mV.y >= 0.0f ? lLinearVelocity.mV.y : 0.0f;
                lThisBody.SetLinearVelocity(lLinearVelocity);

                // 0x82625008..0x82625040: one LCG step, (old seed hi % 3 == 0), then
                // `lwz r8,0x30(contact) ; stb r11,0x672D(r8)` -- the TRAFFIC car's
                // mbForceWheelsToDetach, written 0 or 1 every time (an assignment, not an OR).
                // Its next crashing UpdateWheels twists all four wheels and sheds them on the pass
                // after. (Crash parity G19-D1, 2026-09-23: this stored into an invented trailing
                // byte nothing read, so a Showtime bounce never stripped a traffic car's wheels.)
                const u32 luDraw = const_cast<CgsNumeric::Random&>(lRandom).RandomUInt();
                lOtherCar.mbForceWheelsToDetach = ((luDraw % 3u) == 0u);
            }
        }
        else
        {
            const f32 lfBareShapeFactor = (lvfIteration.mV.x + 1.0f) * 0.5f;
            lImpulse = vpu::Mult(lImpulse, lfBareShapeFactor);
            if ((static_cast<u32>(GetGlobalEntityId()) >> 24) == KU_TRAFFIC_ENTITY_OWNER)
            {
                const Vehicle::RaceCarPhysics* lpOtherRaceCar = lOtherCar.AsRaceCarPhysics();
                if (lpOtherRaceCar->IsPlayerVehicleInShowtime() || lOtherCar.HasBouncedThisFrame())
                {
                    SetHasBouncedThisFrame(true);
                    lImpulse = vpu::Mult(lImpulse, KVF_DOUBLE_BOUNCE_DAMP);
                }
            }
        }

        // -------- apply the equal-and-opposite impulse to both cars --------
        // Opt-in integration witness; records the shaped impulse before decomposition.
        if (lbThisInShowtime && (static_cast<u32>(lOtherCar.GetGlobalEntityId()) >> 24) == KU_TRAFFIC_ENTITY_OWNER)
        {
            static u32 luWatchCount = 0;
        }
        // Build the impulse parameter block.
        //
        // THE DROPPED STORES. `ImpulseParams` is a 0xC0 == 192-byte
        // POD and `ImpulseParams lParams;` leaves every field this function does not assign as
        // UNINITIALISED STACK. Five fields the console writes here were never written in-tree, and
        // one of them (mpImpulsePasser) was the leg-8 access violation: the sensor's chain forward
        // does `if (params->mpImpulsePasser) params->mpImpulsePasser->PassOnImpulse(...)`, which on
        // stack garbage passes the test and then reads `mapCollidableBodies[i]` off a garbage `this`.
        // ⚠️⚠️ A NON-NULL GARBAGE POINTER DEFEATS A NULL TEST -- the carried rule, one level up.
        // Every store below is asm-attested at the address in its comment (X360 @0x82624C08).
        ImpulseParams lParams;
        lParams.mvfImpulseMagnitude    = lvfImpulseMagnitude;
        lParams.mWorldImpulseDirection = lContact.mNormal;
        lParams.mvfInverseInertia      = lvfInvInertiaA;
        lParams.mvfTimeStep            = lvfTimeStep;                          // 0x82625120 -> +0x70
        lParams.mePositionSpace        = rw::physics::WORLD_SPACE;             // 0x82625060 -> +0x50 (r29 == 0)
        lParams.mImpulsePosition       = lContact.mPointOnA;                   // 0x82625078 -> +0x20 (lvx r31 == &lContact)
        lParams.mbWorldContact         = false;                                // 0x82625124 -> +0xB8 (stb r29 == 0)
        // +0x80 mvfVelocityAlongNormal <- v122 == vmsum3fp128(relativeMotion, normal) @0x82624D50,
        // i.e. the CLOSING SPEED, stored at 0x8262510C. Positive by construction on this path (the
        // function has already early-returned when it is <= 0), which is exactly why the head's
        // `ASSERT(mvfVelocityAlongNormal >= 0)` (line 319) never fires on console.
        {
            const VecFloat lAggregateValue(lfClosingSpeed);
            lParams.mvfVelocityAlongNormal = lAggregateValue;
        }
        // +0xB0 mpImpulsePasser <- `addi r11, r30, 0x18E4 ; stw r11, var_D0(r1)` @0x82625118/28.
        // 0x18E4 is this object's mImpulsePasser map base (the same base ResetSensors' inlined
        // SetCollidableBodyMap stores through). THIS is the chain's handle -- without it the sensor
        // forwards into garbage.
        lParams.mpImpulsePasser        = &mImpulsePasser;                      // 0x82625118/0x82625128
        // (+0xB4 meAbsorptionSet is written by ApplySensorImpulse itself, `lwz r10,0x675C(this)`
        //  @0x8260793C -> `stw r10, var_1DC` @0x82607940; see that TU.)

        // THE NORMALIZE THE TREE HAD DROPPED. ApplySensorImpulse's
        // arg 5 is named `lImpulseDir` and arg 6 `lvfImpulseMagnitude`, and the console means both
        // names literally: it runs ONE rsqrt pipeline over the shaped impulse and hands the callee
        // the UNIT direction and the LENGTH separately. X360 @0x82625044..0x826250EC:
        //     lvx128 v9, var_200            ; the shaped impulse
        //     vmsum3fp128 v0, v9, v9        ; |imp|^2
        //     vrsqrtefp + two Newton refines
        //     vmulfp128 v0, v0, v11         ; |imp|^2 * rsqrt   == the LENGTH
        //     vmulfp128 v3, v9, v13         ; imp     * rsqrt   == the UNIT DIRECTION
        //     vsel128 v126, v0, v7, v126    ; zero-length guard on the length
        //     0x826250FC stvx128 v3 -> var_200   (the local impulse is REPLACED by the unit form)
        //     0x82625108 vmr128  v4, v126        ; arg 4 (v4) == the LENGTH
        //                          v3            ; arg 3 (v3) == the UNIT DIRECTION
        // (PS3 does the identical thing at 0x746FF8..0x74703C for the world twin; its ABI puts the
        //  vector args in v2..v5, which is what makes `vmr v2, v27` == the timeStep argument.)
        // ⛔ WHY IT MATTERS: `ApplySensorImpulse` forms the per-direction impulse as
        // `lImpulseDir * lvfImpulseMagnitude` (`vmulfp128 v126, v116, v120` @0x82607AB4). Feeding it
        // a magnitude-BEARING direction squares the impulse -- measured live before this landed:
        // the +Y floor contact handed the vehicle body 2.15e5 instead of ~7e2. A dimensionally
        // impossible number, which is exactly how it was caught.
        Vector3   lImpulseUnit;
        const f32 lfImpulseLength = vpu::NormalizeReturnMagnitude(lImpulse, lImpulseUnit);
        const VecFloat lvfShapedMagnitude(lfImpulseLength);


        // This car: apply the impulse as-is at the contact (sensor liSensorIndex), adding to the spy.
        DeformationSensor* lpSensor = GetDeformationSensor(liSensorIndex);
        ApplySensorImpulse(lvfTimeStep, lContact, lParams, lRelativeMotion, lImpulseUnit,
                           lvfShapedMagnitude, lpSensor, /*lbAddToSpy*/ true,
                           /*lbUseNormalScaledFriction*/ true);

        // The other car: apply the reversed contact (A<->B, normal negated) with the negated impulse
        // and its own inverse-inertia term -- the equal-and-opposite half of the shunt.
        StoredImpulseContact lReverseContact;
        lContact.GetInverse(lReverseContact);
        // ⭐⭐⭐ THE OWNERSHIP HALF OF THE INVERSE -- ASM-ATTESTED, AND IT WAS MISSING (2026-09-03).
        // GetInverse is an inline member of StoredImpulseContact whose only argument is the output
        // record (DWARF BrnDeformationSensor.h:68), so it structurally CANNOT name the attacker:
        // the contact record holds one vehicle pointer, "the other one". The console therefore
        // writes the attacker's identity HERE, at the call site, from the enclosing frame:
        //
        //     0x82624C24  mr   r30, r3                     ; r30 = this  (the attacking car)
        //     0x82625100  addi r11, r22, 0xF               ; r22 = liSensorIndex
        //     0x82625104  mulli r11, r11, 0x1B0            ; 432-byte DeformationSensor stride
        //     0x82625114  add  r28, r11, r30               ; r28 = &this->maDeformationSensors[idx]
        //     0x8262511C  mr   r6, r28                     ; ...which is ALSO arg 4 of call #1
        //     ---- the reversed record is built at var_1D0 (sp+0xE0) ----
        //     0x82625188  stw  r30, var_1A0(r1)  ; sp+0x110 == reverse +0x30 == mpOtherVehicle
        //     0x8262518C  stw  r28, var_19C(r1)  ; sp+0x114 == reverse +0x34 == mpOtherSensor
        //
        // ⛔ SO THE CARRY-OVER WAS THE DEFECT, AND IT WAS OBSERVABLE. With the fields copied
        // through, the victim's record named the VICTIM as its own attacker -- measured across
        // five runs and 12,891 traffic contact rows: gid 587 -> oGid 587 (462 rows), 239 -> 239,
        // 404 -> 404, 452 -> 452, and ZERO rows anywhere with owner 2 / oOwner 1. Both halves of
        // each collision are logged on the same present with mirrored sensor directions, so they
        // were provably one impact seen twice.
        // ⇒ Consequence: ApplySensorImpulse's showtime VICTIM arm -- @0x82607D78..0x82607DD0, i.e.
        //   `lwz r11,0x30(contact)` (mpOtherVehicle) -> `lwz r3,0x194C(r11)` -> vtbl+0x10
        //   IsPlayerVehicleInShowtime, `|| lbz r11,0x672E(r11)` HasBouncedThisFrame, then the x15
        //   `vmulfp128` -- read BOTH of those off the victim itself. Self-referential on both
        //   terms, so the arm could never fire on a car-car hit. This is the fix that arms it.
        // ⚠️ Note what the asm does NOT settle: whether GetInverse ITSELF copies or swaps these two
        // fields is invisible, because it is inlined and these two stores kill whatever it wrote.
        // The body in BrnDeformationSensor.cpp is left copying them -- dead either way -- and the
        // observable console behaviour is exactly the two lines below.
        lReverseContact.mpOtherVehicle = this;        // 0x82625188 (stw r30 == this)
        lReverseContact.mpOtherSensor  = lpSensor;    // 0x8262518C (stw r28 == the sensor arg of call #1)
        lParams.mImpulsePosition       = lReverseContact.mPointOnA; // 0x82625190: original point B
        lParams.mvfInverseInertia      = lvfInvInertiaB;
        lParams.mWorldImpulseDirection = lReverseContact.mNormal;
        // ⭐ The passer is RE-POINTED at the OTHER car for the reversed half -- the console repeats
        // the store verbatim with the other object's base: `addi r11, r3, 0x18E4 ; stw r11, var_D0`
        // @0x826251B0/B8. Each half of the shunt walks its OWN car's chain map.
        lParams.mpImpulsePasser        = &lOtherCar.mImpulsePasser;            // 0x826251B0/0x826251B8
        // The reversed half negates the (already unit) direction and keeps the same length -- the
        // console negates the stored unit vector in place (`vslw128 v0 ; vxor v3, v12, v0` at
        // 0x826251B4..0x826251C0, the sign-bit flip of the var_200 it just wrote the unit form to).
        lOtherCar.ApplySensorImpulse(lvfTimeStep, lReverseContact, lParams, vpu::Negate(lRelativeMotion),
                                     vpu::Negate(lImpulseUnit), lvfShapedMagnitude, lContact.mpOtherSensor,
                                     /*lbAddToSpy*/ false, /*lbUseNormalScaledFriction*/ true);

        static u32 luPairCount = 0;

        return true;
    }

    // =============================================================================================
    // ApplyCarWorldImpulse @0x82624898 -- the CAR-vs-WORLD impulse orchestrator.
    //
    // ⭐⭐⭐ THE EXPORT HOLE IS CLOSED (2026-09-05, momentum wave). This body used to say "X360
    // @0x82624898 is an EXPORT HOLE; the PS3 body @0x746D68 is the authority". It is a hole in the
    // .ida-exports SET, not in the image: IDA knows the name (it is the function between
    // ResetSensors @0x82623D60, whose `b __restgprlr` is at 0x82624894, and ApplyCarCarImpulse
    // @0x82624C08) and the exporter simply wrote no JSON. All 219 instructions,
    // 0x82624898..0x82624C04, were read straight out of the image and are the authority for
    // everything below. The PS3 twin is demoted to cross-reference; where the two differ THIS
    // file now follows ARTIST, and every such difference is called out on its own line.
    //
    // HOW (so the next hole costs minutes, not hours): tools/re/ppcdis.py now decodes VMX128 via
    // tools/re/vmx_table.json, an EMPIRICAL opcode->mnemonic table built by
    // tools/re/build_vmx_table.py from IDA's own printed text across all 29,640 exported ARTIST
    // functions. Before that, capstone printed `.long 0x...` for every VMX128 word -- i.e. for
    // most of the physics code -- and a hole in this subsystem was effectively unreadable.
    //
    // ⚠️ TWO DECODE RULES THIS FUNCTION DEPENDS ON, both already in the tree and both re-confirmed
    // here: (a) for `lvx128`/`stvx128` the rA/rB fields are PLAIN 5-bit GPR fields (b11..b15 /
    // b16..b20) -- the VMX128 high-bit extension does NOT apply, so vmx128.py's "vB=107" is r11;
    // (b) the vector ARGUMENT registers on this ABI start at v1 (`vmr128 v123,v1` @0x826248B8 and
    // `vmr128 v122,v2` @0x826248C0 park lvfTimeStep and lvfIteration), which is what makes v122
    // the iteration in the shaping below.
    //
    // ⭐ THE SIGNATURE IS CORROBORATED ON RUNG 2, not inferred from (b) alone. BOTH PS3 exports
    // carry the mangled name, and it decodes to exactly this parameter list:
    //     DecFIGS  @0x746D68 and Burnout_External_PS3 @0x3E57A0
    //     _ZN10BrnPhysics11Deformation16DeformableObject20ApplyCarWorldImpulseE
    //         RKNS0_20StoredImpulseContactE N2rw4math3vpu8VecFloatE S8_ i
    //   == (const StoredImpulseContact&, VecFloat, VecFloat, int) -- two VecFloats then an int,
    //   which is what makes v1/v2 the two vector args and r5 the sensor index.
    // ⛔ AND THE LITTLE-ENDIAN ORACLES DO NOT HAVE IT. A sweep of Burnout_External_Xbox_One.exe,
    // BurnoutPR.exe and TUB_Burnout_PC_External.exe for this symbol returns ZERO hits in all
    // three, so "read it off an LE build" was never an available route for this function --
    // recorded so the next wave does not spend the search.
    //
    // ARTIST FLOW, address by address:
    //   0x826248CC  B  = *(this+0x194C)            the attached VehiclePhysics; B+0x10 is its
    //                                              ExternalPhysicsBody base subobject
    //   0x826248EC  r        = lContact.mPointOnA - [B+0x40]           (body position)
    //   0x826248F4/FC/0x82624914
    //               relMotion= [B+0x50] + [B+0x60] x r                 (linVel + angVel x r)
    //   0x82624918  vmsum3fp128 dot(relMotion, mNormal)
    //   0x8262491C  vcmpgefp128. vs 0 -> `beq` @0x8262492C -> `li r3,0` : SEPARATING, return false
    //   0x82624950  GetVehicleWorldRestitution(this, lContact) -> r1+0xC0
    //   0x8262497C  ExternalPhysicsBody::CalculateCollisionImpulseWithInanimateObject(
    //                   sret=r1+0xB0, this=B+0x10, &impulse=r1+0xA0, &invInertia=r1+0xD0,
    //                   v1=mPointOnA, v2=relMotion, v3=mNormal, v4=restitution)
    //   0x82624990  the vtable+0x10 virtual on B  == IsPlayerVehicleInShowtime
    //                 (SetJustBounced @0x825B8D68 asserts on the string "mbPlayerCarInShowtime",
    //                  which is what settles the predicate's identity)
    //   0x826249A8  NOT showtime: impulse *= (lvfIteration + 1.0) * 0.5
    //                 `vcsxwfp128 v13, v124, 1` == 0.5 and `vcsxwfp128 v127, v124, 0` == 1.0, both
    //                 off `vspltisw128 v124, 1` @0x82624994 -- the 1.0/0.5 pair is IMAGE-READ, not
    //                 inherited from the sibling.  With UpdateContacts' hard-zero iteration
    //                 (9225f00e) this factor is exactly x0.5 on every world contact, always.
    //   0x826249C4  showtime: the landing gate, then the bounce boost -- see the block below
    //   0x82624AE8..0x82624BEC  build the WORLD ImpulseParams + normalise the shaped impulse
    //   0x82624BF0  ApplySensorImpulse(...); 0x82624BF4 `li r3, 1` -> return true
    //
    // ⭐ THE MAGNITUDE, WHICH IS WHAT THE OWNER'S "no momentum" QUESTION WAS ABOUT, IS THE
    // TEXTBOOK RIGID-BODY IMPULSE AND IT IS SOLVED IN AN EXPORTED FUNCTION, NOT HERE.
    // CalculateCollisionImpulseWithInanimateObject @0x8259C978 (91 instructions, exported) is:
    //     j = -(1 + e) (v_rel . n) / ( 1/m + n . ((I^-1 (r x n)) x r) )
    //     *sret = j ; *impulseOut = n * |j| ; *invInertiaOut = the DENOMINATOR (not an inertia)
    // read off its own asm: `vrefp v12,[this+0xD0]` + two Newton steps is 1/m from mfMass;
    // [this+0xA0/0xB0/0xC0] are the three mWorldInverseInertia rows; `vaddfp128 v0, v127, v4` then
    // `vxor` the sign bit is -(1+e); `vmsum3fp128 v8, normal, relMotion` is the closing speed.
    // Every one of those offsets is the seat ExternalPhysicsBody.h already committed, and the
    // reconstruction in ExternalPhysicsBody.cpp computes exactly that expression. So the
    // per-impulse magnitude in this build IS the console's arithmetic on the console's fields;
    // the only way it can diverge is through m / I^-1 / r / n / v_rel, not through the formula.
    // ⭐ AND THE RESTITUTION IS ZERO OUT OF SHOWTIME. GetVehicleWorldRestitution @0x825E0C78
    // returns `vspltisw v0, 0` on the whole non-showtime path (`bne` @0x825E0CB4 is the ONLY way
    // into the arm that loads a value). A wall hit is therefore perfectly inelastic by the
    // console's own rule -- there is no bounce term to be missing.
    // =============================================================================================
    namespace
    {
        // ⭐ RECOVERED FROM THE ARTIST IMAGE 2026-09-05, not from the PS3 initializer. Both are
        // dynamic-init splat slots (they read 0.0 out of the image BY DEFINITION); findinit.py
        // names the writer thunk and ppcdis.py reads the float it copies:
        //   unk_82FB81E0 <- 0x82C5D408..0x82C5D42C <- flt_82001D9C == 2.0   the bounce-boost SCALE
        //   unk_82FB9E80 <- 0x82C5D458..0x82C5D47C <- flt_82004C88 == 8.0   the minimum bounce POWER
        // The PS3-derived values were right; the SHAPE they were applied in was not (see below).
        const f32 KF_SHOWTIME_BOUNCE_BOOST_SCALE     = 2.0f;   // unk_82FB81E0
        const f32 KF_SHOWTIME_MIN_WORLD_BOUNCE_POWER = 8.0f;   // unk_82FB9E80
    }

    bool DeformableObject::ApplyCarWorldImpulse(const StoredImpulseContact& lContact,
                                                VecFloat lvfTimeStep, VecFloat lvfIteration,
                                                s32 liSensorIndex)
    {
        BrnPhysics::Vehicle::VehiclePhysics* lpVehicle = mVehicleBody.GetVehiclePhysics();

        // Relative motion of the body point at the contact.
        const Vector3 lvR = vpu::Subtract(lContact.mPointOnA, lpVehicle->GetPosition());
        const Vector3 lRelativeMotion =
            vpu::Add(lpVehicle->GetLinearVelocity(), vpu::Cross(lpVehicle->GetAngularVelocity(), lvR));

        // Separating contact: no impulse.
        if ( vpu::Dot(lRelativeMotion, lContact.mNormal) >= 0.0f )
        {
            return false;
        }

        const VecFloat lvfRestitution = GetVehicleWorldRestitution(lContact);

        Vector3 lImpulse(__vspltisw(0));
        VecFloat lvfInvInertia(0.0f);
        VecFloat lvfImpulseMagnitude = GetVehicleBody().CalculateCollisionImpulseWithInanimateObject(
            lContact.mPointOnA, lRelativeMotion, lContact.mNormal, lvfRestitution, &lImpulse, &lvfInvInertia);

        if ( lpVehicle->IsPlayerVehicleInShowtime() )   // 0x82624990, the vtable +0x10 virtual
        {
            // 0x826249C4..0x82624A40 -- the LANDING gate, decoded operand for operand. The console
            // builds sign(n.y) with a vcmpgtfp/vcmpgefp/vsel pair, multiplies it by n.y twice and
            // compares the product against n.x*n.x + n.z*n.z:
            //     |n.y| * n.y  >=  n.x^2 + n.z^2
            // which is true only for an UPWARD-dominant normal (a landing), n.y == 0 aside. The
            // form is transcribed rather than re-derived as `n.y > 0 && ...`, because those two
            // spellings differ on a degenerate all-zero normal.
            const Vector3& lrN = lContact.mNormal;
            const f32 lfSignY  = (lrN.mV.y > 0.0f) ? 1.0f : ((lrN.mV.y < 0.0f) ? -1.0f : 0.0f);
            if ( (lfSignY * lrN.mV.y) * lrN.mV.y >= (lrN.mV.x * lrN.mV.x + lrN.mV.z * lrN.mV.z) )
            {
                BrnPhysics::Vehicle::RaceCarPhysics* lpRaceCar = AsRaceCarPhysics();
                if ( lpRaceCar != 0 )
                {
                    // ⚠️ OPERAND CORRECTED 2026-09-05 against ARTIST: `lvx128 v1, r0, r29`
                    // @0x82624A50 loads the contact base (r29 == &lContact, i.e. +0x00 ==
                    // mPointOnA), NOT r30 (== contact+0x20 == mNormal), which is live in the same
                    // register window. The old body passed the normal. SetJustBounced stores that
                    // vector into the lbBounceBoosting record at 0x82FB8490 (`stvx128 v127, r11,
                    // 0x10` @0x825B8D9C), so it is a bounce POSITION.
                    const CgsSceneManager::EntityId lNoEntity = 0u;
                    lpRaceCar->SetJustBounced(lContact.mPointOnA, false, false, lNoEntity);
                    if ( lpRaceCar->ShouldBounceBoostNextImpact() )
                    {
                        // ⚠️⚠️ SHAPE CORRECTED 2026-09-05 against ARTIST -- the numbers were right
                        // and the arithmetic they were used in was not. The old body did
                        // `mag = max(mag * 2.0, 8.0)` on the SCALAR magnitude. The console
                        // (0x82624A78..0x82624AE4) scales the IMPULSE VECTOR and floors only its
                        // Y lane, against 8.0 times the body's MASS:
                        //     0x82624A98  vmulfp128 v0, v12, v0     ; impulse *= 2.0 (unk_82FB81E0)
                        //     0x82624AB0  lvx128 v12, r10, r9       ; r9 == 0xE0 -> B+0xE0, which is
                        //                                           ; ExternalPhysicsBody+0xD0 == mfMass
                        //     0x82624AB4  vmulfp128 v13, v13, v12   ; 8.0 (unk_82FB9E80) * mass
                        //     0x82624ACC/D0  fsubs + fsel           ; max(impulse.y, 8.0*mass)
                        //     0x82624AD4  stfs f0, 0xB4(r1)         ; only lane 1 is written back
                        // i.e. a showtime landing is guaranteed 8 m/s worth of UPWARD momentum. A
                        // bare 8.0 was not merely a different number, it was a different unit
                        // (~8 N.s instead of ~11,200 N.s on a 1400 kg car).
                        lImpulse = vpu::Mult(lImpulse, KF_SHOWTIME_BOUNCE_BOOST_SCALE);
                        const f32 lfMinBounce =
                            KF_SHOWTIME_MIN_WORLD_BOUNCE_POWER * GetVehicleBody().GetMass().mV.x;
                        if ( lImpulse.mV.y < lfMinBounce )
                        {
                            lImpulse.mV.y = lfMinBounce;   // the fsel
                        }
                    }
                }
            }
            // ⭐ NOTE THE ASYMMETRY, and it is the console's: the showtime arm does NOT apply the
            // (iteration+1)*0.5 shaping. 0x826249A8..0x826249C0 (the `bne`-not-taken arm) is the
            // only place the factor exists; the showtime arm branches straight to 0x82624AE8.
        }
        else
        {
            // 0x826249A8..0x826249BC, image-read immediates: impulse *= (iteration + 1.0) * 0.5.
            //     vcsxwfp128 v127, v124, 0  == float(1) / 2^0 == 1.0
            //     vcsxwfp128 v13,  v124, 1  == float(1) / 2^1 == 0.5
            //     vaddfp128  v12, v122(iteration), v127 ; vmulfp128 v13, v12, v13
            //     vmulfp128  v10, v0(impulse), v13
            // UpdateContacts feeds iteration == 0 unconditionally (9225f00e: `vspltisw128 v126,0`
            // hoisted out of the apply loop), so this is exactly x0.5 on every world contact.
            const f32 lfShape = (lvfIteration.mV.x + 1.0f) * 0.5f;
            lImpulse = vpu::Mult(lImpulse, lfShape);
        }

        // The WORLD-contact params block. ⭐ RE-READ OFF ARTIST 2026-09-05: the console's params
        // base is r1+0xE0 (`addi r5, r1, 0xE0` @0x82624B30) and ApplySensorImpulse memcpys 0xC0
        // bytes from it (`li r5, 0xC0` @0x826078F8), which pins sizeof(ImpulseParams) == 192 and
        // makes every store below checkable by displacement. ARTIST writes EXACTLY SEVEN fields:
        //     0x82624B10  stvx128 -> r1+0x100  (+0x20)  mImpulsePosition   = lContact.mPointOnA
        //     0x82624B4C  stw   0 -> r1+0x130  (+0x50)  mePositionSpace    = WORLD_SPACE
        //     0x82624B44  stvx128 -> r1+0x140  (+0x60)  mvfInverseInertia
        //     0x82624B6C  stvx128 -> r1+0x150  (+0x70)  mvfTimeStep        (v123 == the v1 arg)
        //     0x82624B84  stvx128 -> r1+0x160  (+0x80)  mvfVelocityAlongNormal
        //     0x82624B64  stw     -> r1+0x190  (+0xB0)  mpImpulsePasser    = this+0x18E4
        //     0x82624B80  stb   1 -> r1+0x198  (+0xB8)  mbWorldContact     = true
        //
        // ⛔ AND THREE STORES THIS BODY USED TO MAKE THAT THE CONSOLE DOES NOT -- removed, with the
        // reason, because "the caller sets it" was a load-bearing claim elsewhere in the tree:
        //   * mvfImpulseMagnitude (+0x00) and mWorldImpulseDirection (+0x10). ARTIST leaves both as
        //     stack garbage here; ApplySensorImpulse overwrites them from its OWN arguments the
        //     moment it starts (`vmr128 v120,v4` / `vmr128 v116,v3` in its prologue, then the two
        //     assignments at the head of its params seed), and further uses its local copy of both
        //     slots as scratch (`stw r30, var_290` @0x82607C8C is +0x00 holding a sensor pointer).
        //     Keeping the caller store was therefore harmless but WRONG -- and specifically it
        //     wrote the UNSHAPED solved magnitude into a field the shaped one owns, which is the
        //     exact shape a 2x momentum bug would have taken if anything downstream had read it.
        //   * meAbsorptionSet (+0xB4). ApplySensorImpulse reads it from `this+0x675C` itself
        //     (`lwz r10, 0x675C(r17)` @0x8260793C). The note in BrnDeformableObject_Update.cpp
        //     saying "the world path set it in the caller, so this is the console's own single
        //     point of truth for both paths" is REFUTED by the asm: neither caller sets it, and
        //     ApplySensorImpulse is the single point of truth for both.
        ImpulseParams lParams;
        lParams.mvfInverseInertia      = lvfInvInertia;                        // 0x82624B44 -> +0x60
        lParams.mvfTimeStep            = lvfTimeStep;                          // 0x82624B6C -> +0x70
        lParams.mePositionSpace        = rw::physics::WORLD_SPACE;             // 0x82624B4C -> +0x50
        lParams.mImpulsePosition       = lContact.mPointOnA;                   // 0x82624B10 -> +0x20
        lParams.mbWorldContact         = true;                                 // 0x82624B80 -> +0xB8
        // +0x80 mvfVelocityAlongNormal @0x82624B84. The value is `vmsum3fp128 v11, v125, v11`
        // @0x82624AF8 (dot3(relMotion, mNormal)) passed through `vandc v12, v11, v12` @0x82624B3C
        // where v12 == vslw(vspltisw -1) == 0x80000000, i.e. the SIGN BIT IS CLEARED. So the field
        // is |closing speed|. The function has already returned false for a separating contact, so
        // the dot is negative here and the abs is what makes ApplySensorImpulse's line-319 `>= 0`
        // assert hold. (The PS3 twin spells the same thing with vsldoi/vaddfp.)
        {
            const f32 lfClosing    = vpu::Dot(lRelativeMotion, lContact.mNormal);
            const f32 lfAbsClosing = (lfClosing < 0.0f) ? -lfClosing : lfClosing;
            {
                const VecFloat lAggregateValue(lfAbsClosing);
                lParams.mvfVelocityAlongNormal = lAggregateValue;
            }
        }
        // +0xB0 mpImpulsePasser -- `addi r10, r31, 0x18E4` @0x82624B48 then `stw r10, 0x190(r1)`
        // @0x82624B64 (the PS3 twin spells the identical pair at 0x746F6C/0x746F98).
        // ⭐⭐ THE CHAIN'S HANDLE: this is the ONLY route by which an ordinary world contact reaches
        // the momentum bank (sensor absorbs -> PassOnImpulse -> slot 0 == &mVehicleBody ->
        // VehicleRigidBody::RecievePassedOnImpulse -> VehiclePhysics::ApplyWallContactImpulse ->
        // ExternalPhysicsBody::AddWorldSpaceImpulse).
        lParams.mpImpulsePasser        = &mImpulsePasser;                      // 0x82624B48/B64

        // ⭐⭐⭐ THE NORMALIZE, now read off ARTIST rather than the PS3 twin. 0x82624AF4 takes
        // `vmsum3fp128 v0, v10, v10` == |shaped impulse|^2, 0x82624B40/0x82624B88 open TWO
        // independent `vrsqrtefp` pipelines over it, each refined twice (the vnmsubfp128/vmaddfp
        // pairs at 0x82624B98..0x82624BE4), and the two results publish the pair the callee wants:
        //     0x82624BD0  vmulfp128 v3, v10, v12   ; impulse * rsqrt  == THE UNIT DIRECTION (arg v3)
        //     0x82624BE8  vmulfp128 v0, v0,  v13   ; |imp|^2  * rsqrt == THE LENGTH          (arg v4)
        //     0x82624BEC  vsel v4, v0, v9, v5      ; v5 == vcmpeqfp128(0, |imp|^2) -> zero guard
        // vpu::NormalizeReturnMagnitude is the house model of exactly that double publish, zero
        // guard included. ⭐ Note the LENGTH is taken from the SHAPED impulse, so the x0.5 above
        // reaches the sensor through this magnitude and not only through the direction.
        Vector3   lImpulseUnit;
        const f32 lfImpulseLength = vpu::NormalizeReturnMagnitude(lImpulse, lImpulseUnit);
        const VecFloat lvfShapedMagnitude(lfImpulseLength);




        // 0x82624BF0. The GPR argument list is pinned by the asm and by the sibling: r7 and r8 are
        // `li r7, 1` @0x82624B2C and `li r8, 0` @0x82624B0C here, while ApplyCarCarImpulse's
        // reversed half sets the pair the other way round (`li r7, 0` @0x82625160 / `li r8, 1`
        // @0x82625150) -- which is exactly the (lbAddToSpy=false, lbUseNormalScaledFriction=true)
        // this TU already committed for that call, so the mapping is corroborated, not assumed.
        // ⚠️ CORRECTED 2026-09-05: lbUseNormalScaledFriction is FALSE on the world path; this body
        // passed true. It cannot change behaviour on ARTIST either -- r8 is never read anywhere in
        // ApplySensorImpulse @0x826078B0 (the register does not appear once in its 699-instruction
        // listing), so the parameter is DEAD in this build of the console too. Corrected because it
        // is now proved, and flagged here so nobody re-derives the flag as a momentum suspect.
        // The sensor argument is `(liSensorIndex + 15) * 0x1B0 + this` (`addi r11, r26, 0xF` /
        // `mulli r11, r11, 0x1B0` / `add r6, r11, r31` @0x82624B00..0x82624B28) == the
        // GetDeformationSensor(liSensorIndex) this call already used: maDeformationSensors is at
        // this + 15*432 and the record stride is 432.
        ApplySensorImpulse(lvfTimeStep, lContact, lParams, lRelativeMotion, lImpulseUnit,
                           lvfShapedMagnitude, GetDeformationSensor(liSensorIndex),
                           /*lbAddToSpy*/ true, /*lbUseNormalScaledFriction*/ false);
        return true;
    }

}
}

// FOLDED FROM BrnDeformableObject_Accessors.cpp
// ============================================================================
// GameSource/Physics/DeformationManager/DeformationPhysics/BrnDeformableObject_Accessors.cpp
//
// BrnPhysics::Deformation::DeformableObject -- the five tiny vehicle-body
// accessors the contact fix-up family resolves BY NAME. All five are declared
// in the frozen BrnDeformableObject.h (DWARF :361/:365/:370/:387/:394) with no
// body anywhere in the tree; every reconstruction that needed the values so
// far read the console pointer chain (`*(model + 6476)` == the attached
// VehiclePhysics) inline. SLICE TU (home BrnDeformableObject.cpp, still
// unmounted); fold back when the home TU mounts.
//
// Byte grounding (X360): rig+6476 == mVehicleBody.GetVehiclePhysics() (the
// frozen header's own member note); the attached body's transform is at
// vehPhys+0x10 (VehiclePhysics.h pins mTransform there), the linear velocity
// at vehPhys+0x50 (base mLinearVelocity), the half extents at vehPhys+0x6A0
// (SimpleVehiclePhysics::mHalfExtent) -- exactly the rows the FixUp* asm
// reads (`lvx [r11+0x10..0x40]`, `lvx [r11+0x50]`, `lvx [r11+0x6A0]`).
// ============================================================================

#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnDeformableObject.h"

#include "GameSource/Physics/VehicleManager/VehiclePhysics/VehiclePhysics.h"   // VehiclePhysics (GetTransform/GetLinearVelocity/mHalfExtent)
#include "rw/math/vpu/matrix44affine_operation.h"   // InverseOfMatrixWithOrthonormal3x3 (GetInverseTransform)

namespace BrnPhysics
{
namespace Deformation
{
    // :361 / :365 -- the attached vehicle physics body, through the embedded VehicleRigidBody.
    Vehicle::VehiclePhysics* DeformableObject::GetVehiclePhysics()
    {
        return mVehicleBody.GetVehiclePhysics();
    }

    const Vehicle::VehiclePhysics* DeformableObject::GetVehiclePhysics() const
    {
        return mVehicleBody.GetVehiclePhysics();
    }

    // :370 -- the attached body's world transform (vehPhys+0x10), copied out.
    void DeformableObject::GetTransform(Matrix44Affine& lrOut) const
    {
        lrOut = mVehicleBody.GetVehiclePhysics()->GetTransform();
    }

    // :383 -- the world -> model affine inverse of the attached body's transform.
    // NO out-of-line symbol on either console: every caller inlines it.
    // The X360 inlining that forced it is DeformationSensor::ValidateAndAddContact @0x825E1788's
    // vehicle arm -- 0x825E1970..0x825E198C is the vmrglw/vmrghw 3x3 transpose and
    // 0x825E199C..0x825E19A4 the negated-Pos cascade, i.e. exactly
    // rw::math::vpu::InverseOfMatrixWithOrthonormal3x3 over vehPhys+0x10 (mTransform). The DWARF
    // names the pair explicitly in that function's inline list (BrnPhysicsUnity2.cpp:10334:
    // GetInverseTransform -> InverseOfMatrixWithOrthonormal3x3), so this body is that call, not a
    // guess. The 3x3 is a pure rotation on a vehicle body, which is why the cheap orthonormal
    // inverse (transpose + -R^T*Pos) is the one the console uses rather than the general adjugate.
    void DeformableObject::GetInverseTransform(Matrix44Affine& lrOut)
    {
        lrOut = rw::math::vpu::InverseOfMatrixWithOrthonormal3x3(
            mVehicleBody.GetVehiclePhysics()->GetTransform());
    }

    // :387 -- the attached body's world-space linear velocity (vehPhys+0x50), copied out.
    void DeformableObject::GetLinearVelocity(Vector3& lrOut) const
    {
        lrOut = mVehicleBody.GetVehiclePhysics()->GetLinearVelocity();
    }

    // :394 -- the attached body's body-space box half extents (vehPhys+0x6A0,
    // SimpleVehiclePhysics::mHalfExtent). Named in the shipped WithBoxes assert stream
    // ("lpTrafficModel->GetHalfExtents(): ", BrnDeformationManager.cpp:1580).
    Vector3 DeformableObject::GetHalfExtents()
    {
        return mVehicleBody.GetVehiclePhysics()->GetHalfExtent();
    }
}
}
