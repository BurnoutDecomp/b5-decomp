#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnDeformationSensor.h"
#include "GameShared/GameClasses/Physics/CgsPhysicsSimulationModuleIO.h"
#include "GameSource/Physics/BrnPhysicsModuleIO_PotentialContactInterface.h"
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"   // CgsSceneManager::EntityId
#define CGS_ARTIST_BRNDEFORMATIONSENSOR_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Physics/DeformationManager/DeformationPhysics/BrnDeformationSensor.cpp"
#include "GameShared/GameClasses/Geometric/Primitives/CgsSphere.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT
#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnAbsorptionTable.h"     // AbsorptionTable
#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnPenetrationSolver.h"   // PenetrationSolver
#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnCollidableBody.h"      // ImpulseParams
#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnImpulsePasser.h"       // ImpulsePasser::PassOnImpulse
#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnDeformableObject.h"    // DeformableObject
#include "GameSource/Physics/VehicleManager/VehiclePhysics/VehiclePhysics.h"                 // VehiclePhysics::GetTransform / GetAllWheelsHaveTraction (the vehicle arm's normal flattening)
#include "SharedClasses/Physics/Deformation/BrnSensorSpec.h"
#include "GameSource/World/BrnEntityTypes.h"   // BrnWorld::E_ENTITYTYPE_*  // SensorSpec (mInitialOffset, maDirectionParams, GetAbsorptionLevel)
#include "rw/math/vpu/vector3_operation.h"                    // rw::math::vpu::Magnitude (Prepare's guarded |d|)

#include <cmath>   // std::pow -- ApplyLocalImpulse's vlogefp/vexptefp + minimax refinement IS powf

// Out-of-line bodies for BrnPhysics::Deformation::DeformationSensor.
//
// This TU GROWS the existing file (which already owns ClearNonWorldContacts -- kept verbatim
// below) with the five Wave-3 sensor functions, each reconstructed store-for-store from the
// X360 ARTIST asm:
//
//   DeformationSensor()             ctor (zero-init via the ClearVariables idiom)
//   Prepare                      @ 0x8260A2E8  bind spec + spheres, place sphere in world frame
//   RecievePassedOnImpulse       @ 0x825E11F8  CollidableBody override: scale a passed-on impulse
//                                              through the AbsorptionTable into stored displacement
//   ValidateAndAddContact        @ 0x825E1788  validate a candidate contact, keep the 3 deepest,
//                                              latch the biggest-impulse displacement record
//   AddContactsToPenetrationSolver @ 0x825E1D20 split stored contacts into world/vehicle penetration
//                                              contacts and feed the PenetrationSolver
//
// ============================ MODELLED-vs-ASM (read before editing) ============================
// The two core physics functions (RecievePassedOnImpulse / ValidateAndAddContact) are dense VMX128
// register code. The reconstruction is FAITHFUL to the OBSERVABLE behaviour -- same control flow,
// same branch structure, same early-outs, same call order, same named-member stores, same strides --
// and models the per-lane SIMD arithmetic as explicit scalar lane math, the established house idiom
// (cf. BrnStreamedDeformationSpec.cpp's GetBoundingBox / TransformToNewCOMSpace).
//
// OPAQUE TYPES accessed by console byte offset (NOT renamed -- ODR-stable with the committed model):
//   * Sphere is forward-declared; its leading 16 bytes are centre.xyz + radius.w (header note). The
//     world-placement math reads/writes that leading Vector4 through a typed view.
//   * StoredContact is NOT one of them -- it is a real host-native struct in the header and every
//     field here is reached BY NAME. Its console offsets (+0/+16/+32 points, +48 mfProjectedDist,
//     +52 mpOtherVehicle, +56 mpOtherSensor, +60 mbValid, stride 0x40) are documented on the struct
//     as asm-reading aids only. See the layout pin below.
//   * PotentialContact (CgsSceneManager) is forward-declared; ValidateAndAddContact reads its two
//     contact points + normal from its leading Vector4 lanes (offsets +0 / +16 / +32) through a view.
//
// RODATA STATUS (updated 2026-08-24, deform-land wave): the impulse-direction table reads
// KA_IMPULSE_DIRECTIONS (BrnCollidableBody.cpp, recovered walls leg 4); the compression-limit
// factor table (&unk_82FB9560) and the two Prepare hit-direction rows (KV_POS_X/NEG_X) carry
// their recovered static-init values below; KVF_60_HTZ is real (60.0). The old
// KsaHitDirection / KVF_VELOCITY_FACTOR placeholders are DELETED (the latter was an invention
// of the pre-2026-08-24 RecievePassedOnImpulse paraphrase).
//
// ASSERTS are non-gating tripwires (BeginAssert/FireAssert/EndAssert == one CGS_ASSERT): in the asm
// execution continues past a failed assert, so the C++ falls through identically.

namespace BrnPhysics
{
namespace Deformation
{
	CGS_STATIC_ASSERT((sizeof(DeformationSensor) == 0x1B0), "ARTIST deformation sensor stride");
	CGS_STATIC_ASSERT((offsetof(DeformationSensor, mContactSpy) == 0x120), "ARTIST contact spy placement");
	CGS_STATIC_ASSERT((offsetof(DeformationSensor, mVolInstId) == 0x190), "ARTIST sensor volume ID placement");

	// ARTIST 0x8260A508..0x8260A930, called by UpdateOutputContactSpies.
	// The stored spy uses physical body ids. Traffic's body index can differ from
	// its scene index, so orientation uses the caller's global entity id for traffic.
	void DeformationSensor::OutputContactSpy(CgsPhysics::PhysicsSimulationIO::OutputBuffer* lpOutput,
	                                         PhysicsModuleIO::PotentialContactInterface* lpPotentialContacts,
	                                         CgsSceneManager::EntityId lGlobalEntityID)
	{
		if ( rw::math::vpu::MagnitudeSquared(mContactSpy.mNormalStress) > 0.00001f )   // 0x82004884
		{
			ContactId lContactId;
			const CgsSceneManager::SceneManagerIO::PotentialContact* lpInContact;

			CGS_ASSERT_AT(mContactSpy.mIDA.GetEntityIDOwner() != BrnWorld::E_ENTITYTYPE_WORLD,
			              "mContactSpy.mIDA.GetEntityIDOwner() != BrnWorld::E_ENTITYTYPE_WORLD", CGS_ARTIST_BRNDEFORMATIONSENSOR_FILE, 634);

			lContactId = ContactId(mContactSpy.muTag);
			lpInContact = &lpPotentialContacts->GetEvent(lContactId);

			if ( mContactSpy.mIDA.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_RACECAR
			     && mContactSpy.mIDB.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_WORLD )
			{
				CGS_ASSERT_AT(lpInContact->muVolumeInstanceIdA.GetEntityId() == mContactSpy.mIDA.GetEntityId(),
				              "lpInContact->muVolumeInstanceIdA.GetEntityId() == mContactSpy.mIDA.GetEntityId()", CGS_ARTIST_BRNDEFORMATIONSENSOR_FILE, 648);
				CGS_ASSERT_AT(lpInContact->muVolumeInstanceIdB.GetEntityId() == mContactSpy.mIDB.GetEntityId(),
				              "lpInContact->muVolumeInstanceIdB.GetEntityId() == mContactSpy.mIDB.GetEntityId()", CGS_ARTIST_BRNDEFORMATIONSENSOR_FILE, 649);
			}
			else if ( mContactSpy.mIDA.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_RACECAR
			          && mContactSpy.mIDB.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_RACECAR )
			{
				CGS_ASSERT_AT(lpInContact->muVolumeInstanceIdA.GetEntityId() == mContactSpy.mIDA.GetEntityId(),
				              "lpInContact->muVolumeInstanceIdA.GetEntityId() == mContactSpy.mIDA.GetEntityId()", CGS_ARTIST_BRNDEFORMATIONSENSOR_FILE, 654);
				CGS_ASSERT_AT(lpInContact->muVolumeInstanceIdB.GetEntityId() == mContactSpy.mIDB.GetEntityId(),
				              "lpInContact->muVolumeInstanceIdB.GetEntityId() == mContactSpy.mIDB.GetEntityId()", CGS_ARTIST_BRNDEFORMATIONSENSOR_FILE, 655);
			}
			else if ( mContactSpy.mIDA.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE
			          && mContactSpy.mIDB.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_WORLD )
			{
				CGS_ASSERT_AT(lpInContact->muVolumeInstanceIdA.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE,
				              "lpInContact->muVolumeInstanceIdA.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE", CGS_ARTIST_BRNDEFORMATIONSENSOR_FILE, 660);
				CGS_ASSERT_AT(lpInContact->muVolumeInstanceIdB.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_WORLD,
				              "lpInContact->muVolumeInstanceIdB.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_WORLD", CGS_ARTIST_BRNDEFORMATIONSENSOR_FILE, 661);
			}
			else if ( mContactSpy.mIDA.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_RACECAR
			          && mContactSpy.mIDB.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE )
			{
				CGS_ASSERT_AT(lpInContact->muVolumeInstanceIdA.GetEntityIDOwner() == mContactSpy.mIDA.GetEntityIDOwner(),
				              "lpInContact->muVolumeInstanceIdA.GetEntityIDOwner() == mContactSpy.mIDA.GetEntityIDOwner()", CGS_ARTIST_BRNDEFORMATIONSENSOR_FILE, 666);
				CGS_ASSERT_AT(lpInContact->muVolumeInstanceIdB.GetEntityIDOwner() == mContactSpy.mIDB.GetEntityIDOwner(),
				              "lpInContact->muVolumeInstanceIdB.GetEntityIDOwner() == mContactSpy.mIDB.GetEntityIDOwner()", CGS_ARTIST_BRNDEFORMATIONSENSOR_FILE, 667);
			}

			if ( mContactSpy.mIDA.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE )
			{
				if ( lpInContact->muVolumeInstanceIdA.GetEntityId() != lGlobalEntityID )
				{
					CGS_ASSERT_STREAM_AT(lpInContact->muVolumeInstanceIdB.GetEntityId() == lGlobalEntityID,
					                     "GlobalID: " << lGlobalEntityID << " VolA: " << lpInContact->muVolumeInstanceIdA.GetEntityId()
					                         << " VolB: " << lpInContact->muVolumeInstanceIdB.GetEntityId(),
					                     CGS_ARTIST_BRNDEFORMATIONSENSOR_FILE, 684);
					mContactSpy.SwapEntityOrder();
				}
			}
			else
			{
				if ( lpInContact->muVolumeInstanceIdA.GetEntityId() != mContactSpy.mIDA.GetEntityId() )
				{
					CGS_ASSERT_AT(lpInContact->muVolumeInstanceIdB.GetEntityId() == mContactSpy.mIDA.GetEntityId(),
					              "Contact spy mismatch\n", CGS_ARTIST_BRNDEFORMATIONSENSOR_FILE, 693);
					mContactSpy.SwapEntityOrder();
				}
			}

			lpOutput->GetContactSpyQueue()->AddEvent(mContactSpy);
		}
	}
	namespace
	{
		// LAYOUT PIN -- StoredContact is HOST-NATIVE (80 B, static_assert-pinned in the header) and
		// every reader/writer reaches its members BY NAME. Do NOT reintroduce the old
		// `StoredContactView` reinterpret_cast over a 64-byte X360 POD: the console fits
		// f32 +48 / ptr +52 / ptr +56 / bool +60 into 64 bytes only because its pointers are 4 bytes;
		// on x64 those members land at 48 / 56 / 64 / 72, so mpOtherSensor and mbValid sat PAST THE END
		// of the record and aliased maStoredContacts[i+1]'s leading points -- garbage pointer, float
		// bit-pattern in mbValid, and an access violation in the vehicle arm of the contact walk.

		// Leading Vector4 view of an opaque Sphere (centre.xyz + radius.w).
		inline Vector3Plus& SphereVec(CgsGeometric::Sphere* lpSphere)
		{
			return lpSphere->mData;
		}

		// FLAGGED-0 PLACEHOLDER for the per-direction hit-direction table (&unk_82FB9680). Indexed
		// 16*direction => one 16-byte vec4 per ENextSensorDirection (the DWARF KV_*_HIT_DIRECTION
		// pair). Six signed body axes. Honest zeros (NEVER fabricated); the indexing shape is exact.
		// ⚠️⚠️ 2026-08-15 (walls leg 8): THIS TABLE IS ALREADY REAL IN THE TREE UNDER ANOTHER NAME.
		// ⭐ RETIRED 2026-08-24 (deform-land wave, P3): the zeroed KsaHitDirection duplicate is
		// GONE -- RecievePassedOnImpulse reads the recovered KA_IMPULSE_DIRECTIONS table
		// (unk_82FB9680, BrnCollidableBody.cpp) directly, exactly as the X360 does. The "other
		// factor KVF_VELOCITY_FACTOR" that the old note said must land with it turned out to be
		// an INVENTION of the previous paraphrase: the asm's factors are the params' own
		// mvfInverseInertia (+0x60) and mvfTimeStep (+0x70). Both placeholders are deleted.

		// FLAGGED-0 PLACEHOLDERS for the two rows DeformationSensor::Prepare selects between on the
		// sign of lDamagePoint.x (X360 &unk_82FB82C0 / &unk_82FB9F20; the PS3 relocations NAME them
		// KV_POS_X_HIT_DIRECTION / KV_NEG_X_HIT_DIRECTION). Same family as KsaHitDirection above and
		// zero for the same reason: all three are DYNAMIC-INIT globals, so the image bytes are zero
		// (x360rd.py reads 0.0 across +/-0x20 of both addresses) and only their initialisers carry
		// the values. Prepare multiplies them into the DAMAGE displacement, whose other factor
		// (lDamageScale) is itself the initial-damage scalar -- zero at a fresh spawn -- so a zero
		// here is inert on the live path AND matches what the shipped console computes there. It is
		// NOT inert after a crash reset with damage; retire it together with KsaHitDirection.
		// ⚠️ 0 is safe here only because the term is a MULTIPLICAND inside a clamp that straddles
		// zero (GetInitialCompressionScalesAndLimits emits lPosLimits >= 0 >= lNegLimits). The BASE
		// this displacement is added to is spec->mInitialOffset and is NOT flagged -- dropping that
		// was walls leg 11's bug.
		// ⭐ RECOVERED 2026-08-24 (deform-land wave, headless idat static-init decode):
		//   unk_82FB82C0 <- writer 0x82C5DAD0: { flt_8200D5FC = -0.7, flt_82001CC0 = 0,
		//                                        flt_820037C8 = -1.0, 0 }
		//   unk_82FB9F20 <- writer 0x82C5DB10: { flt_82004C68 = +0.7, 0, -1.0, 0 }
		// i.e. the preset-damage "hit" comes from ahead-and-inward on the struck side, angled
		// down (-1 z lane in the sensor's damage frame). The old zeros muted the whole preset
		// (junkyard 0.85) damage displacement -- the term multiplies lDamageScale, which is
		// NON-zero on the unlock/junkyard spawn path landed this wave.
	}
}
}

// DWARF BrnDeformationSensor.cpp:78 / :79 `const Vector3` at global scope (the dump's `namespace ::`; w stored as integer 0,
// ARTIST _cinit 0x82CD1940 / 0x82CD1944).
const Vector3 KV_POS_X_HIT_DIRECTION(-0.7f, 0.0f, -1.0f);   // &unk_82FB82C0 (init 0x82C5DAC8: flt_8200D5FC, flt_82001CC0, flt_820037C8)
const Vector3 KV_NEG_X_HIT_DIRECTION(+0.7f, 0.0f, -1.0f);   // &unk_82FB9F20 (init 0x82C5DB10: flt_82004C68, flt_82001CC0, flt_820037C8)

// DWARF BrnDeformationSensor.cpp:198/264 -- the two file-static VecFloats.
// ⭐ KVF_60_HTZ REAL 2026-08-15 (walls leg 8): &unk_82FB7F60, likewise dynamic-init. Its
// initialiser @0x82C5DB58..0x82C5DB7C loads flt_82092BC4 (== 60.0), splats it (vspltw v0,v0,0)
// and stores it -- so the constant is exactly the 60 Hz console frame rate its name claims.
// ApplyLocalImpulse uses it as powf's EXPONENT scale (60 * mvfTimeStep), which is what makes
// the absorption frame-rate independent: at 60 Hz the exponent is 1 and the absorption factor
// is exactly the table value. ⭐ That matters here specifically because this build is
// deliberately DECOUPLED from the console's 60 fps lock.
const VecFloat KVF_60_HTZ(60.0f);
// DWARF BrnDeformationSensor.cpp:264 `const VecFloat KVF_VELOCITY_FACTOR`: ARTIST _cinit 0x82CD194C, thunk 0x82C5DB80
// (lfs flt_82004018 == 0.75f, vspltw, stvx128 -> 0x82FB8360), read by no ARTIST function: its place is DWARF's order
// (:198 KVF_60_HTZ, :264 this, then PhysicalBodyPart's). RecievePassedOnImpulse's factors at that site are the params'
// own mvfInverseInertia and mvfTimeStep (the old paraphrase's use of it was wrong; the constant itself exists).
const VecFloat KVF_VELOCITY_FACTOR(0.75f);

namespace BrnPhysics
{
namespace Deformation
{
	namespace
	{
		// The 0.01f tolerance the normal-magnitude assert + the final accept gates compare against
		// (v21 / v89 == 0.0099999998 in the asm).
		static const f32 KF_NORMAL_TOLERANCE = 0.0099999998f;

		// vmsum3fp128 == xyz dot product (the SIMD horizontal sum over the first three lanes).
		inline f32 Dot3(const Vector3& lA, const Vector3& lB)
		{
			return __vmsum3fp(lA.mV, lB.mV).v[0];
		}
		inline Vector3 Sub3(const Vector3& lA, const Vector3& lB)
		{
			return Vector3(__vsubfp(lA.mV, lB.mV));
		}

		// RwMathVPU::IsValid(vec) -- the asm spells this as a per-lane self-compare (vspltw +
		// vcmpeqfp. v,v,v over lanes x/y/z): a lane is "valid" iff it equals itself, i.e. it is
		// not NaN. AddContactsToPenetrationSolver tripwires the three contact vectors with it.
		inline bool IsValid3_BRNDEFORMATIONSENSOR(const Vector3& lV)
		{
			return lV.mV.v[0] == lV.mV.v[0] && lV.mV.v[1] == lV.mV.v[1] && lV.mV.v[2] == lV.mV.v[2];
		}

		// The other-car stride: AddContactsToPenetrationSolver derives the other vehicle's solver
		// body index as (mpOtherVehicle - lpObject) / sizeof(DeformableObject). The console figure
		// is 26496 (asm line ~904: (*(v133+52) - a3) / 26496).
		// ⛔ DO NOT USE IT IN HOST POINTER ARITHMETIC. It is the X360 sizeof(DeformableObject);
		// the host array is allocated with the HOST sizeof (BrnDeformationManager.cpp:113), so
		// dividing a host byte difference by this yields a bogus index. The derive at :~940 is a
		// typed pointer difference. Kept only as the documented
		// console figure, e.g. for reading the asm's `mulli 26496` seats.
		static const s32 KI_DEFORMABLE_OBJECT_STRIDE = 26496;   // reference only -- see above

		// rw::physics::ImpulsePasser the chain forwards onto. Referenced only by the X360 symbol
		// PassOnImpulse (external/unknown callee); declared here by its observed call shape so the
		// per-TU gate links against the decl. (mpImpulsePasser is an ImpulseParams member.)
	}

	void DeformationSensor::Construct()   // :44
	{
		ClearVariables();
	}

	// GetImpulse (PS3 @0x6B4ED4, 25 insns) is defined in BrnDeformationSensor.h: X360 inlines it into
	// DeformableObject::UpdateContacts and keeps no out-of-line copy.

	// =============================================================================================
	// Prepare @ 0x8260A2E8 -- bind the sensor to its spec + local/world spheres and place the sphere
	// in the body frame.
	//
	// Store-for-store (a1 == this):
	//   *(this+280)=100.0   mfMaxPointDisplacement = 100.0
	//   stvx128 0 -> +288/+304, *(this+384)=0   post-physics scratch zeroed
	//   *(this+408)=0       mi32NumStoredContacts = 0
	//   *(this+4)=lpSpec    *(this+412)=lpLocalSphere  *(this+416)=lpWorldSphere
	//   *(this+420)=<seed>  mfScratchAmount seeded from the trailing scalar arg (a27 reinterpreted)
	//
	// ⭐⭐⭐ 2026-08-16 (walls leg 11) -- THE SPHERE BLOCK WAS A NO-OP AND THE SPHERE IS THE SENSOR.
	// The old model read the local sphere's EXISTING centre, subtracted the spec offset, discarded
	// the result and wrote the centre back unchanged; it never wrote either RADIUS. Since
	// ResetSensors is the only writer of DeformableObject::maLocalSensorSpheres[24], every one of
	// the car's 20 body sensors kept the pool's zero: all 20 spheres sat at the car origin with
	// radius 0. Measured live before the fix (BRN_SPHERE_PROBE=1, one boot):
	//   [sphere] 0  local 0 0 0 r 0 | world 2987.006104 -3.256206 -2011.382202 r 0 | SPEC off 0.342648 -0.261114 0.015267 r 0.375660
	//   [sphere] 19 local 0 0 0 r 0 | world 2987.006104 -3.256206 -2011.382202 r 0 | SPEC off 0.602071 -0.571243 -1.324382 r 0.437122
	// -- twenty identical world spheres, twenty distinct specs sitting unread. That is why one wall
	// contact reached all twenty sensors with byte-identical points (walls leg 10's open defect):
	// twenty COINCIDENT spheres legitimately generate twenty identical contacts.
	//
	// THE CONSOLE BLOCK, byte-witnessed on both (the PS3 prototype NAMES every argument, so no
	// operand-order judgement is left: Prepare(spec, lpLocalSphere, lpWorldSphere,
	// lVehicleTransform, lDamageScale, lPosLimits, lNegLimits, lDamagePoint)):
	//   X360 0x8260A35C lvx128 v9, r0, r4   | PS3 0x6C1A68 lvx v5, 0, spec    -- spec->mInitialOffset (+0)
	//   X360 0x8260A360 vsubfp v13, v9, v4  | PS3 0x6C1A74 vsubfp v0, v5, v31 -- d = offset - lDamagePoint
	//        (rsqrt + 2 Newton refines + the vsel zero-guard == |d|)
	//   X360 0x8260A3A4..3B0                | PS3 0x6C1AE8..AF4               -- w = clamp(1 - |d|*0.5, 0, 1)
	//   X360 0x8260A3C8/3F4 sign test on lDamagePoint.x picks &unk_82FB82C0 / &unk_82FB9F20; the PS3
	//        relocations NAME them KV_POS_X_HIT_DIRECTION / KV_NEG_X_HIT_DIRECTION, and pick
	//        maDirectionParams[1] (spec+0x14) / [0] (spec+0x10) with it; both then read [5] (+0x24).
	//   X360 0x8260A420/438/44C vrlimi 8/4/2 | PS3 the three vperm passes -- limit = (xTerm, 0, zTerm)
	//   X360 0x8260A458 vmulfp v12,v12,v1(lDamageScale) ; 0x45C * w
	//   X360 0x8260A460 vmaxfp v13,v13,v3(lNegLimits) ; 0x464 vminfp v13,v13,v2(lPosLimits)
	//   X360 0x8260A468 vaddfp v13, v9, v13 | PS3 0x6C1BA4 vaddfp v0, v5, v0  -- CENTRE = offset + disp
	//   X360 0x8260A470 stvx128 -> lpLocalSphere (w kept, then overwritten below)
	//   X360 0x8260A478/0x8260A498 lfs f0, 0x28(spec) -> BOTH spheres' w == spec->mfRadius
	//   X360 0x8260A4B8..4F0 the row cascade -- world sphere centre = transform * local centre
	//   X360 0x8260A4F8 vrlimi128 v13, v0(zero), 1, 0 | PS3 0x6C1C5C vperm<0,1,2,7> -- (this+0x10).w = 0
	// `BrnSensorSpec.h` attests mInitialOffset @console+0 and mfRadius @console+40 (0x28), so both
	// loads land on those two members by NAME, not by offset arithmetic.
	// ⭐ The two hit-direction rows are RECOVERED as of 2026-08-24 (deform-land wave, P2):
	// KV_POS_X_HIT_DIRECTION = {-0.7, 0, -1, 0} / KV_NEG_X_HIT_DIRECTION = {+0.7, 0, -1, 0}
	// (static-init writers 0x82C5DAD0 / 0x82C5DB10). On a PRESET-damage spawn (junkyard 0.85)
	// the damage displacement is now real; at a fresh zero-damage spawn the initial-damage
	// scalar still zeroes it, exactly as the shipped console computes.
	// ⛔ The BASE is a different matter and was the bug: `existing + 0` is not `mInitialOffset + 0`.
	// =============================================================================================
	void DeformationSensor::ClearVariables()   // :176
	{
		mpSpec = 0;
		mpLocalSpaceSphere = 0;
		mpWorldSpaceSphere = 0;
		mImpulseContact.mfImpactTimeInFrame = 100.0f;
		mContactSpy.Clear();
		mi32NumStoredContacts = 0;
		mfScratchAmount = 0.0f;
	}

	bool DeformationSensor::Prepare(const SensorSpec* lpSensorSpec, CgsGeometric::Sphere* lpLocalSphere, CgsGeometric::Sphere* lpWorldSphere,
	                                Matrix44Affine::InParam lVehicleTransform, Vector3Plus lDamageScale,
	                                Vector3 lPosLimits, Vector3 lNegLimits, Vector3 lDamagePoint)
	{
		ClearVariables();

		mpSpec             = lpSensorSpec;
		mpLocalSpaceSphere = lpLocalSphere;
		mpWorldSpaceSphere = lpWorldSphere;

		Vector3 lLocalPosition = lpSensorSpec->GetInitialOffset();

		VecFloat lvfDistFromDamage = rw::math::vpu::Magnitude(lLocalPosition - lDamagePoint);
		VecFloat lvfMult = rw::math::vpu::Clamp(rw::math::vpu::GetVecFloat_One() - lvfDistFromDamage * rw::math::vpu::GetVecFloat_Half(),
		                                        rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_One());

		mfScratchAmount = lDamageScale.GetPlus();

		Vector3 lHitDir;
		Vector3 lCompressionVector;
		lCompressionVector.SetZero();

		if ( lDamagePoint.GetX() > rw::math::vpu::GetVecFloat_Zero() )
		{
			lHitDir = KV_POS_X_HIT_DIRECTION;
			lCompressionVector.SetX(lHitDir.GetX() * lpSensorSpec->GetCompressionLimit(E_NSD_NEG_XAXIS));
			lCompressionVector.SetY(rw::math::vpu::GetVecFloat_Zero());
			lCompressionVector.SetZ(lHitDir.GetZ() * lpSensorSpec->GetCompressionLimit(E_NSD_NEG_ZAXIS));
		}
		else
		{
			lHitDir = KV_NEG_X_HIT_DIRECTION;
			lCompressionVector.SetX(lHitDir.GetX() * lpSensorSpec->GetCompressionLimit(E_NSD_POS_XAXIS));
			lCompressionVector.SetY(rw::math::vpu::GetVecFloat_Zero());
			lCompressionVector.SetZ(lHitDir.GetZ() * lpSensorSpec->GetCompressionLimit(E_NSD_NEG_ZAXIS));
		}

		lCompressionVector = lCompressionVector * lDamageScale.GetVector3() * lvfMult;
		lLocalPosition += rw::math::vpu::Clamp(lCompressionVector, lNegLimits, lPosLimits);

		SetLocalPosition(lLocalPosition);
		mpLocalSpaceSphere->SetRadius(lpSensorSpec->GetRadius());
		mpWorldSpaceSphere->SetRadius(lpSensorSpec->GetRadius());
		UpdateWorldPosition(lVehicleTransform);
		SetBiggestImpulseThisFrame(rw::math::vpu::GetVecFloat_Zero());

		return true;
	}

	// =============================================================================================
	// RecievePassedOnImpulse @ 0x825E11F8 -- CollidableBody override.
	//
	// An impulse passed down the chain deposits displacement into this sensor -- clamped to the
	// sensor's REMAINING per-direction compression room -- then forwards the (unreduced) magnitude
	// to the next body via ImpulsePasser::PassOnImpulse. See the 1:1 note below for the field map;
	// the old observable-flow sketch here described the pre-2026-08-24 paraphrase and was wrong on
	// three factors (consumed-room dot, inverse-inertia/timestep, hit-direction table).
	// =============================================================================================
	// ⭐⭐ REWRITTEN 1:1 2026-08-24 (deform-land wave, P3) from the full asm
	// 0x825E11F8..0x825E131C (headless dump, scratchpad land_asm.txt). The previous body was a
	// paraphrase that (a) projected the hit direction against `sphereCentre - initialOffset` and
	// called it a SPEED -- the asm's dot is the compression CONSUMED SO FAR along this direction,
	// used SUBTRACTIVELY against the room limit; (b) multiplied by an invented KVF_VELOCITY_FACTOR
	// where the asm uses the params' own mvfInverseInertia (+0x60) and mvfTimeStep (+0x70);
	// (c) read the FLAGGED-zero KsaHitDirection duplicate where the asm reads the RECOVERED
	// KA_IMPULSE_DIRECTIONS table (unk_82FB9680). Every factor below is a homed ImpulseParams
	// field or a recovered table row; nothing is silently zero any more.
	//
	// ⭐⭐ RE-VERIFIED INSTRUCTION BY INSTRUCTION 2026-09-07 (deformation-SHAPE wave) against the
	// ARTIST export .ida-exports/BURNOUT_X360_ARTIST.XEX/0x825E11F8.json -- this function is NOT an
	// export hole, so the whole 50-instruction body reads straight off. Three things that look like
	// transcription slips are the console's own arithmetic and must not be "fixed":
	//   1. THERE IS NO ZERO FLOOR ON THE REMAINING ROOM. 0x825E12B0 is a bare `vsubfp128 v11,
	//      v125, v124` (room - consumed) and the only clamp on the deposit is `vminfp v0, v0, v11`
	//      @0x825E12E8. So when a sensor's already-consumed compression exceeds the room THIS
	//      impulse's budget allows, the amount goes NEGATIVE and the sphere is pulled back toward
	//      rest. That is reachable in ordinary play: a dent banked during a crash (allowed 1.0) and
	//      then passed a drive-time impulse (allowed 0.2) has consumed more than 0.2 of its limit.
	//   2. THE PASSED MAGNITUDE IS NOT ATTENUATED ALONG THE CHAIN. `vmr128 v1, v127` @0x825E12BC
	//      restores the INCOMING argument into the outgoing v1 before the PassOnImpulse at
	//      0x825E1308, so every hop after the first deposits from the same magnitude. The chain is
	//      a constant-amplitude spreader, not a decaying one -- see the [hop] banner below.
	//   3. THERE IS NO powf HERE. ApplyLocalImpulse frame-rate-corrects its absorption with
	//      pow(base, 60*dt); this arm's 0x825E12DC..0x825E12E4 is three plain multiplies. At the
	//      console's 1/60 the two agree exactly; at any other dt they do not.
	// The room itself is `max(specLim[dir], 0.01) * savfCompressionLimitFactor[set] *
	// mvfAllowedCompressionFactor` (vmaxfp @0x825E128C, vmulfp128 @0x825E1290/94) and the consumed
	// term is `max(dot3(axis, centre - mInitialOffset), 0)` (vmsum3fp128 @0x825E1298, vmaxfp128
	// @0x825E129C) -- both exactly as written below. The console also dereferences the passer
	// unconditionally (`lwz r3, 0xB0(r31)` @0x825E12FC then bl); the null test below is a PC
	// tripwire on a field that IS written by all three params builders.
	void DeformationSensor::RecievePassedOnImpulse(const ImpulseParams* lpImpulseParams, VecFloat lvfHierarchicalImpulse)
	{
		Vector3              lDisplacement;             // :204
		Vector3              lDirection;                // :205
		VecFloat             lvfCompressionLimit;       // :206
		VecFloat             lvfCurrentCompression;     // :207
		VecFloat             lvfRemainingCompression;   // :208
		VecFloat             lvfDesiredCompression;     // :209
		VecFloat             lvfTimeStep;               // :211
		ENextSensorDirection leDirection = lpImpulseParams->meImpulseDirection;          // :212
		u8                   luAbsorptionLevel = mpSpec->GetAbsorptionLevel();           // :213

		lDisplacement = GetLocalPosition() - mpSpec->GetInitialOffset();
		lDirection = GetDirectionVector(leDirection);
		lvfCompressionLimit = rw::math::vpu::Max(mpSpec->GetCompressionLimit(leDirection), VecFloat(0.01f));   // 0x82002138
		lvfCompressionLimit *= AbsorptionTable::GetCompressionLimitFactor(lpImpulseParams->meAbsorptionSet);
		lvfCompressionLimit *= lpImpulseParams->mvfAllowedCompressionFactor;
		lvfCurrentCompression = rw::math::vpu::Max(rw::math::vpu::Dot(lDirection, lDisplacement), rw::math::vpu::GetVecFloat_Zero());
		lvfRemainingCompression = lvfCompressionLimit - lvfCurrentCompression;

		VecFloat lvfBaseAbsorption = AbsorptionTable::GetAbsorption(lpImpulseParams->meAbsorptionSet, luAbsorptionLevel);   // :233
		VecFloat lvfAbsorption = rw::math::vpu::Min(lpImpulseParams->mvfMaximumAllowedAbsorption, lvfBaseAbsorption);       // :234

		lvfTimeStep = lpImpulseParams->mvfTimeStep;
		lvfDesiredCompression = lvfHierarchicalImpulse * lvfAbsorption * lpImpulseParams->mvfInverseInertia * lvfTimeStep;
		lvfDesiredCompression = rw::math::vpu::Min(lvfDesiredCompression, lvfRemainingCompression);

		Vector3 lNewPosition = GetLocalPosition();                                                                          // :240
		lNewPosition += lDirection * lvfDesiredCompression;
		SetLocalPosition(lNewPosition);

		lpImpulseParams->mpImpulsePasser->PassOnImpulse(mpSpec->GetNextSensor(leDirection), lpImpulseParams, lvfHierarchicalImpulse);
	}

	// =============================================================================================
	// ValidateAndAddContact @ 0x825E1788 -- MOVED to the MOUNTED
	// slice TU BrnDeformationSensor_ValidateAndAddContact.cpp: it is the storage callee of the
	// mounted DeformationManager contact-bridge slice (ReadPotentialContact /
	// ReadPotentialVehicleWorldContact) and this TU's other bodies carry link demands of their
	// own (AbsorptionTable / ImpulsePasser / PenetrationSolver). Body verbatim there, with the
	// needed file-scope helpers duplicated (internal linkage; no ODR exposure). Fold back when
	// this TU mounts.
	// =============================================================================================
	// =============================================================================================
	// AddContactsToPenetrationSolver @ 0x825E1D20 -- push this sensor's stored contacts into the
	// shared PenetrationSolver, split into world contacts and vehicle contacts. const.
	//
	// Flow (this == result/v7, a2 == lpSolver, a3 == lpDefObjBase, a4 == liWorldObjectIndex,
	//       a5 == liParentObjectIndex, a6 == lbVehicleWheelsAllHaveTraction -- DWARF names, see the
	//       header's note on the argument names):
	//   1) Partition the stored contacts (count == this[102] == mi32NumStoredContacts) into two index
	//      lists by the contact's mpOtherVehicle field (contact +52, the asm's *_R30 discriminator):
	//        - mpOtherVehicle != 0  -> VEHICLE list (v136[], count v10)
	//        - mpOtherVehicle == 0  -> WORLD list   (v124[], count v9); points cached in v153 scratch
	//      Each contact's three vectors are IsValid-asserted (lines 733/734/735), non-gating.
	//   2) De-duplicate the WORLD list: near-coincident contacts are merged (the vmsum3fp128 squared
	//      distance test against the per-contact weight).
	//   3) Feed the WORLD contacts into the solver's WORLD region (a2 + 131616 / running count
	//      *(a2+260900) == miNumWorldContacts). The asm INLINES the writes; reproduced through
	//      PenetrationSolver::AddWorldContact BY NAME. Asserts the RUNNING world count
	//      liNumWorldContacts < KI_MAX_PENETRATION_CONTACTS (line 816, *(a2+260900) >= 2016). The
	//      contact indices are (indexA = liParentObjectIndex == a5, indexB = liWorldObjectIndex == a4).
	//   4) Feed the VEHICLE contacts into the solver's VEHICLE region (a2 + 2336 / running count
	//      *(a2+260896) == miNumVehicleContacts), via PenetrationSolver::AddVehicleContact BY NAME.
	//      For each: assert mbValid / mpOtherSensor / mpOtherVehicle (lines 842/843/844), then the
	//      other-car solver index is derived (mpOtherVehicle - lpDefObjBase) / sizeof(DeformableObject)
	//      (asm line ~904, /26496). The contact indices are (indexA = liParentObjectIndex == a5,
	//      indexB = liOtherCarIndex). The vehicle arm ALSO flattens the normal against the other
	//      car's up axis when both cars have all wheels on the ground (0x825E22C4..0x825E231C) --
	//      see the flattening block at that code.
	// The X360 does NOT call AddObject; it writes the solver's contact arrays + running counts inline.
	// Modelled through the matching PenetrationSolver methods (AddWorldContact / AddVehicleContact);
	// the partition + dedupe control flow is reproduced; the dense VMX point math is modelled per-lane.
	// =============================================================================================

	// =============================================================================================
	// ApplyLocalImpulse -- X360 **sub_825E1320** (0x825E1320..0x825E1787, 1128 bytes == 282
	// instructions). This is the CollidableBody override the sensor vtable needs (slot 0) and the
	// HEAD of the ordinary wall-contact momentum path.
	//
	// ⭐ THE CHAIN THIS FUNCTION HEADS (verified by address, walls leg 7):
	//   DeformableObject::ApplySensorImpulse's six-direction loop -> (vtable slot 0, @0x82607F5C)
	//   -> THIS -> ImpulsePasser::PassOnImpulse -> impulse-passer slot 0 == the car's own
	//   &mVehicleBody (bound in ResetDeformation @0x8263A598) -> VehicleRigidBody::
	//   RecievePassedOnImpulse @0x8260DFA0 -> (not crashing + mbWorldContact) -> VehiclePhysics::
	//   ApplyWallContactImpulse @0x825FEA18 -> ExternalPhysicsBody::AddWorldSpace{,Angular}Impulse.
	// ⚠️ ApplySensorImpulse's OTHER impulse arm (step 5, post-loop) is gated behind IsCrashing()
	// (+0x710): that is the CRASH response, not this one. Do not confuse the two.
	//
	// ================================ HOW THE BODY WAS SETTLED ===================================
	// The X360 symbol is a genuine export hole (no 0x825E1320.json; the census neighbours
	// 0x825E11F8 / 0x825E1788 both exist), so it was decoded FROM THE IMAGE, and cross-read against
	// the PS3 twin @0x74D3A0, which IS exported with full mnemonics and NAMED globals.
	// ⚠️ EARLIER WAVES DISMISSED THE PS3 TWIN FOR THE WRONG REASON: its Hex-Rays output opens
	// "local variable allocation has failed", but that is the PSEUDOCODE only -- its ### ASSEMBLY ###
	// is complete and names saaAbsorptionSets / savfCompressionLimitFactor / saDirectionSpeedModifier
	// / KVF_60_HTZ and the assert strings. Both witnesses were used; they agree step for step.
	// The 282-vs-569 instruction gap is fully explained: X360 calls the three AbsorptionTable
	// accessors out-of-line and has hardware vlogefp / vexptefp / vmsum3fp128, where the PS3 inlines
	// the accessors and spells the dot product as vsldoi/vaddfp/vspltw.
	//
	// ⭐ IDENTITY -- FOUR INDEPENDENT WITNESSES, not position:
	//   1. the .pdata function census lists it unnamed between RecievePassedOnImpulse (0x825E11F8)
	//      and ValidateAndAddContact (0x825E1788);
	//   2. it is the only function in the image calling all three AbsorptionTable accessors
	//      (GetAbsorption @0x825E1350, GetSpeedForMaxAbsorbtion @0x825E14D0,
	//      GetProportionToSpeed @0x825E14E0);
	//   3. ⭐ its own assert arms name the file: the string at 0x820928D8 is
	//      ".../Physics/DeformationManager/DeformationPhysics/BrnDeformationSensor.cpp";
	//   4. its two assert LINE numbers (319 @0x825E14B0 and 348 @0x825E16F8) match the PS3 twin's
	//      (0x13F == 319, 0x15C == 348) exactly.
	//
	// ⭐⭐ TWO IDA PRINTING TRAPS THAT INVERT THE MATHS -- settled before anything was believed:
	//   * `vmaddfp vD, vX, vY, vZ` as IDA prints it means **vD = vX*vZ + vY** (position 2 is the
	//     ADDEND -- encoding order, not the spec's vD,vA,vC,vB syntax). Altivec has NO vmulfp, so
	//     the compiler spells a plain vector multiply as vmaddfp against a zero vector held in a
	//     stack slot; on the PS3 twin the zero sits in print position 2 in 10 of 10 occurrences,
	//     and the Newton-Raphson reciprocal (vrefp; vnmsubfp; vmaddfp) only reads correctly this
	//     way. Under the other reading the whole function is multiply-by-zero. ⭐ The X360 has a
	//     real `vmulfp128`, which independently confirms it.
	//   * an `rA == 0` field prints as `r0` but means the ISA's LITERAL ZERO, not r0's contents
	//     (which here hold set*16). Proven on the X360 raw word 0x825E1390 == 7DA03C0E.
	//
	// ⭐ THE POWER LAW IS PROVEN NUMERICALLY, NOT ASSERTED. vlogefp @0x825E1598 / vexptefp
	// @0x825E15FC are estimate instructions refined by minimax rows read off the image:
	//   0x82014AD0 = { 1, -0.693147182, 0.240226462, -0.055503644 }  ==  the 2^-x series
	//                { 1, -ln2, ln^2(2)/2, -ln^3(2)/6 } to six significant figures;
	//   0x82014AC0 carries that same series' next four terms;
	//   0x82014AF0 opens 1.44268966 == 1/ln2, the log2 series' leading coefficient.
	// ⇒ the block is exp2(y*log2(x)) == powf(x, y), and is reconstructed as ONE std::pow call --
	// which is what the source said before the compiler inlined it.
	// ⭐⭐ THE EXPONENT IS `60.0f * mvfTimeStep`. At the console's 60 Hz it is exactly 1 and the
	// absorption factor is exactly the table value: the pow is PURELY the frame-rate correction.
	// That is why KVF_60_HTZ exists, and it is load-bearing for THIS build specifically, which is
	// deliberately decoupled from the 60 fps lock.
	//
	// ⭐ EVERY OFFSET THE ASM TOUCHES LANDS ON A NAME THIS TREE'S HEADERS ALREADY GAVE IT (and the
	// names came from DWARF independently of this body) -- params +0x00/+0x10/+0x40/+0x60/+0x70/
	// +0x80/+0x90/+0xA0/+0xB0/+0xB4, spec +0x00/+0x10+4*dir/+0x2C+dir/+0x33, this +0x19C.
	// ⭐ And the physics comes out DIMENSIONALLY COHERENT without being made so: `absorbed *
	// mvfInverseInertia` is a velocity and `* mvfTimeStep` is a displacement -- which is exactly
	// what is then added to a position. A wrong operand order does not produce that.
	//
	// ⭐ THE CHAIN FORWARD IS CONFIRMED BY BEHAVIOUR (it was flagged UNVERIFIED by walls leg 7,
	// being merely positional). `bl 0x825BA400` @0x825E1770 is ImpulsePasser::PassOnImpulse: that
	// callee (itself an export hole, so its body was decoded too) truncates arg1 to u8, asserts
	// index < 25 (line 156), loads mapCollidableBodies[index], asserts it non-null (line 157), and
	// calls VTABLE SLOT 1 on it -- exactly PassOnImpulse's shape, and the call site fills the same
	// three slots the PS3 twin fills before its NAMED PassOnImpulse call.
	//
	// ⭐ ARGUMENT/RETURN REGISTER, MEASURED: GetAbsorption @0x825C0E70 ends `vspltw v1,v0,0; return`
	// and PassOnImpulse reads its VecFloat argument out of v1 ⇒ on X360 v1 is both the vector
	// return and the first vector argument. That is what makes `vmulfp128 v1, v0, v11` @0x825E173C
	// the third argument -- and v11 there is `vcsxwfp128 v11, v126, 1` == 0.5f (the same instruction
	// with immediate 0 earlier yields 1.0f; the PS3 spells the pair `vcfsx ..,1` / `vcfsx ..,0`).
	// ⚠️⚠️ SO THE PASSED-ON MAGNITUDE IS **HALF THE ABSORBED IMPULSE**, not the remainder. Walls
	// leg 7 recorded "the remainder is what passes on" from the params write-back alone; the actual
	// argument is `absorbed * 0.5f`, and BOTH platforms agree on it.
	//
	// MODELLING (the established house idiom, cf. RecievePassedOnImpulse above): every scalar here
	// is a splatted VecFloat, so the per-lane SIMD is modelled as explicit scalar lane math; only
	// the hit direction and the sphere centre are genuine vectors. The null guards and the
	// direction-range early-out are PC-side tripwires, not console behaviour -- the console
	// dereferences unconditionally, and the direction cannot be out of range on the live path
	// (ApplySensorImpulse's loop is `cmpwi r11,6`), so the guard is unreachable and documents the
	// invariant. Asserts are non-gating tripwires: execution continues past a failure, as in the asm.
	// =============================================================================================
	void DeformationSensor::ApplyLocalImpulse(ImpulseParams* lpImpulseParams)
	{
		// ---- (A) the three AbsorptionTable consults, in the asm's call order -------------------
		const EAbsorptionSets leSet = lpImpulseParams->meAbsorptionSet;             // params +0xB4
		const u8 lu8AbsorptionLevel = mpSpec ? mpSpec->GetAbsorptionLevel() : 0;    // spec   +0x33

		// bl GetAbsorption @0x825E1350 -> v1, parked in v124 (vmr128 v124,v1 @0x825E13AC).
		const VecFloat lvfAbsorption = AbsorptionTable::GetAbsorption(leSet, lu8AbsorptionLevel);

		const ENextSensorDirection leDirection = lpImpulseParams->meImpulseDirection;   // params +0x00
		const s32 liDir = static_cast<s32>(leDirection);
		if ( liDir < 0 || liDir >= static_cast<s32>(E_NSD_NUM) )
			return;   // PC-side tripwire only; ApplySensorImpulse's loop is 0..5.

		// lvx128 v122, [&unk_82FB9680 + 16*dir] -- CollidableBody::GetDirectionVector INLINED by the
		// X360 compiler (the PS3 twin calls it out of line @0x74D4AC). Same table either way.
		const Vector3 lHitDir = KA_IMPULSE_DIRECTIONS[liDir];

		// ---- (B) how much compression room is left along this axis -----------------------------
		Vector3 lFromRest(__vspltisw(0));
		Vector3 lToLimit(__vspltisw(0));
		if ( mpLocalSpaceSphere && mpSpec )
		{
			const Vector3Plus& lCentre = SphereVec(mpLocalSpaceSphere);
			const Vector3 lCentre3(lCentre.mV.v[0], lCentre.mV.v[1], lCentre.mV.v[2]);
			lFromRest = Sub3(lCentre3, mpSpec->mInitialOffset);                       // vsubfp v9,v0,v9
			lToLimit  = Sub3(lpImpulseParams->mLimitVector, lCentre3);                // vsubfp v0,v11,v0
		}

		// max(spec per-direction compression limit, 0.01) * savfCompressionLimitFactor[set]
		//                                               * mvfAllowedCompressionFactor
		// (lvlx + vspltw @0x825E13E0/E4; vmaxfp @0x825E13F0; vmulfp128 @0x825E13F8 / @0x825E1400)
		const f32 lfSpecLimit = mpSpec ? mpSpec->maDirectionParams[liDir].mCompressionLimits : 0.0f;
		f32 lfCompressionLimit = lfSpecLimit > KF_NORMAL_TOLERANCE ? lfSpecLimit : KF_NORMAL_TOLERANCE;
		lfCompressionLimit *= AbsorptionTable::GetCompressionLimitFactor(leSet).mV.v[0];
		lfCompressionLimit *= lpImpulseParams->mvfAllowedCompressionFactor.mV.v[0];

		// vmsum3fp128 v12 (@0x825E13FC) then vmaxfp128 v12,v12,v127 (@0x825E1404): how far the
		// sphere has ALREADY travelled along this axis, floored at zero.
		const f32 lfUsed = Dot3(lHitDir, lFromRest);
		const f32 lfClampedUsed = lfUsed > 0.0f ? lfUsed : 0.0f;

		// vmsum3fp128 v0 (@0x825E13F4): how far it may still travel before hitting mLimitVector.
		const f32 lfToLimit = Dot3(lToLimit, lHitDir);

		// vsubfp v13 (@0x825E1408); vminfp v0 (@0x825E140C); vmaxfp128 v121,v0,v127 (@0x825E1410).
		// ⭐ RE-DECODED FROM THE IMAGE 2026-09-07 (deformation-SHAPE wave, tools/re/ppcdis.py over
		// 0x825E1320..0x825E1410) because "how much of the budget does one impact consume" is the
		// crash-time half of the shape question. Every operand of the room ladder lands where this
		// body puts it: 0x825E13F4 vmsum3fp128 v0 = dot3(mLimitVector - centre, axis); 0x825E13FC
		// vmsum3fp128 v12 = dot3(axis, centre - mInitialOffset); 0x825E1404 vmaxfp128 floors that at
		// zero; 0x825E1408 subtracts it from the compression limit; 0x825E140C takes the min against
		// the box term; 0x825E1410 floors the result at zero. UNLIKE the pass-on arm above, THIS one
		// does floor at zero -- so lfMove is never negative here -- and the difference between the two
		// is real, not a slip. The absorption row that scales lfAbsorbed was re-verified in the same
		// pass: GetAbsorption/GetSpeedForMaxAbsorbtion/GetProportionToSpeed all index
		// unk_82FB9780 as 160*set + 16*value and splat word 0 / 1 / 2 respectively (0x825C0EF8/FC,
		// 0x825C0FA4/A8, 0x825C1040/44), and the per-direction speed modifier is applied INSIDE
		// GetSpeedForMaxAbsorbtion (vmulfp128 v1,v13,v0 @0x825C0FAC), never twice.
		const f32 lfHeadroom = lfCompressionLimit - lfClampedUsed;
		f32 lfRoom = lfHeadroom < lfToLimit ? lfHeadroom : lfToLimit;
		if ( lfRoom < 0.0f )
			lfRoom = 0.0f;

		// vcmpgefp128. v11,v7,v127 @0x825E13D8 -> the assert arm @0x825E142C, source line 319. The
		// console builds the message with the offending float appended; the static text is verbatim.
		CGS_ASSERT(lpImpulseParams->mvfVelocityAlongNormal.mV.v[0] >= 0.0f,
		           "Applying impulse with -ve velocity: ");

		// ---- (C) the absorption fraction, made frame-rate independent --------------------------
		// bl GetSpeedForMaxAbsorbtion(set, level, dir) @0x825E14D0 -- the accessor ITSELF applies
		// saDirectionSpeedModifier[dir] (vmulfp128 v1,v13,v0 @0x825C0FAC), so it is not applied again
		// here. bl GetProportionToSpeed(set, level) @0x825E14E0.
		const VecFloat lvfSpeedForMax = AbsorptionTable::GetSpeedForMaxAbsorbtion(leSet, lu8AbsorptionLevel, leDirection);
		const VecFloat lvfProportion  = AbsorptionTable::GetProportionToSpeed(leSet, lu8AbsorptionLevel);

		// vrefp128 + two Newton-Raphson steps (@0x825E14EC..0x825E1544) converge to the reciprocal;
		// vmulfp128 @0x825E1548 then vminfp @0x825E155C clamps the ratio at 1.
		f32 lfSpeedRatio = lpImpulseParams->mvfVelocityAlongNormal.mV.v[0] / lvfSpeedForMax.mV.v[0];
		if ( lfSpeedRatio > 1.0f )
			lfSpeedRatio = 1.0f;

		// vmulfp128 v13,v13,v124 / v13,v13,v1 then vmaddfp128 v13,v124,v3,v13 (@0x825E1560..0x825E156C),
		// where v3 == 1 - proportion (vsubfp v3,v11,v1 @0x825E1538):
		//     absorption*(1 - proportion)  +  absorption*proportion*speedRatio
		const f32 lfFraction = lvfAbsorption.mV.v[0] * (1.0f - lvfProportion.mV.v[0])
		                     + lvfAbsorption.mV.v[0] * lvfProportion.mV.v[0] * lfSpeedRatio;

		// vminfp v9,v7,v13 @0x825E1570 -- v7 is params +0xA0.
		const f32 lfMaxAllowed = lpImpulseParams->mvfMaximumAllowedAbsorption.mV.v[0];
		const f32 lfBase = lfMaxAllowed < lfFraction ? lfMaxAllowed : lfFraction;

		// the inlined powf (@0x825E14E4..0x825E16C0): base == lfBase, exponent == 60 * timeStep.
		const f32 lfExponent = KVF_60_HTZ.mV.v[0] * lpImpulseParams->mvfTimeStep.mV.v[0];
		const f32 lfAbsorbFactor = std::pow(lfBase, lfExponent);

		// vcmpgtfp128. @0x825E16C4 and vcmpgefp128. @0x825E16DC -> the assert arm @0x825E16F0,
		// source line 348. String verbatim from 0x82096020.
		CGS_ASSERT(lfAbsorbFactor < 1.0f && lfAbsorbFactor >= 0.0f,
		           "lvfAbsorption < RwMathVPU::GetVecFloat_One() && lvfAbsorption >= RwMathVPU::GetVecFloat_Zero()");

		// ---- (D) absorb, deform, and hand the rest down the chain -------------------------------
		// vmulfp128 v0,v0,v125 @0x825E1728 -- the part of the impulse this sensor takes.
		const f32 lfAbsorbed = lpImpulseParams->mvfImpulseMagnitude.mV.v[0] * lfAbsorbFactor;

		// vmulfp128 v12,v0,v12 (* mvfInverseInertia) then v13,v12,v13 (* mvfTimeStep)
		// (@0x825E1738 / @0x825E1740): impulse -> velocity -> displacement this step.
		// vminfp128 v13,v13,v121 @0x825E1744 clamps it to the room computed in (B).
		f32 lfMove = lfAbsorbed * lpImpulseParams->mvfInverseInertia.mV.v[0] * lpImpulseParams->mvfTimeStep.mV.v[0];
		if ( lfMove > lfRoom )
			lfMove = lfRoom;

		// vmaddfp128 v10,v122,v13,v10 @0x825E1748 then vrlimi128 v10,v9,1,1 @0x825E174C: move the
		// local sphere centre along the hit direction, KEEPING the w lane (the radius) untouched.
		if ( mpLocalSpaceSphere )
		{
			Vector3Plus& lCentre = SphereVec(mpLocalSpaceSphere);
			lCentre.mV.v[0] += lHitDir.mV.v[0] * lfMove;
			lCentre.mV.v[1] += lHitDir.mV.v[1] * lfMove;
			lCentre.mV.v[2] += lHitDir.mV.v[2] * lfMove;
			// w (radius) preserved -- vrlimi128 re-inserts it from the pre-update copy.
		}

		// vsubfp v0,v13,v0 then stvx128 @0x825E175C/0x825E1760 -- what this sensor took is removed
		// from the magnitude the rest of the chain will see.
		// ⭐⭐⭐ THIS LINE IS THE CAR'S CRUMPLE ZONE, AND IT IS THE ONLY WAY ABSORPTION REACHES THE
		// RIGID BODY. VehicleRigidBody::RecievePassedOnImpulse DISCARDS the `absorbed * 0.5f`
		// argument this function passes below -- `vmulfp128 v1, v13, v0` @0x8260E008 overwrites v1
		// before any read -- and rebuilds its impulse from params->mvfImpulseMagnitude (+0x10), i.e.
		// from the value THIS store leaves behind. Consequences, both measured (fdfda858):
		//   * absorption set INVINCIBLE => the whole AbsorptionTable row is 0.0 => lfAbsorbed == 0
		//     => this store is a no-op => the FULL shaped impulse arrives at the body (max|J| 45,248
		//     in that window, against 1,202 with the same car absorbing normally).
		//   * so "the car has no momentum after a crash" is, mechanically, "nothing was subtracted
		//     here". The dial is the absorption SET, and the level is a per-sensor spec constant.
		// ⛔⛔ BUT THE CONVERSE IS **NOT** MEASURED, and the next wave must not assume it. "Absorption
		// preserves momentum" is true of ONE CONTACT and does NOT survive as a rule over a whole
		// crash. Measured 2026-09-05 on the deterministic sweep, same wall, same angles:
		//     just-reset car (invincible for the first ~0.7 s)   keep10 median 53.3 %, n=8
		//     timer expired (the owner's situation, set 0 only)  keep10 median 20.9 %, n=4
		// i.e. the absorbing car keeps LESS of its speed overall, not more. What absorption
		// demonstrably changes is the SHAPE: a just-reset car dumps 41 % of its speed in a SINGLE
		// frame (100 % -> 59.2 % between crash frames 0 and 1, run mwA_h220_s50_r1) where the
		// absorbing car spreads the same loss over three frames and then holds a quarter more of it
		// (keep60 40.3 % vs 30.9 % on the identical impact). Across the grid the ANGLE OF INCIDENCE
		// dominates the total. So: no "absorption gives the body more/less momentum" claim in either
		// direction -- exactly the instruction fdfda858 left, upheld for a different reason.
		// ⚠️ NOTE WHICH VALUE IS SUBTRACTED: lfAbsorbed (v0), NOT the room-clamped lfMove (v13).
		// The asm subtracts v0 -- the operand produced by `vmulfp128 v0,v0,v125` @0x825E1728 --
		// while v13 is what moved the sphere. A sensor with NO ROOM LEFT therefore still removes its
		// full share from the chain magnitude even though it cannot dent any further, which is why a
		// fully-crushed panel does not suddenly start dumping momentum into the body.
		lpImpulseParams->mvfImpulseMagnitude.mV.v[0] -= lfAbsorbed;
		lpImpulseParams->mvfImpulseMagnitude.mV.v[1] -= lfAbsorbed;
		lpImpulseParams->mvfImpulseMagnitude.mV.v[2] -= lfAbsorbed;
		lpImpulseParams->mvfImpulseMagnitude.mV.v[3] -= lfAbsorbed;

		// bl 0x825BA400 @0x825E1770 == ImpulsePasser::PassOnImpulse(spec.maNextSensor[dir], params,
		// absorbed * 0.5f). ⭐ Slot 0 of the passer's body map is the car's own VehicleRigidBody,
		// which is how an ordinary world contact reaches the momentum bank.
		const u8 lu8NextSlot = mpSpec->maNextSensor[liDir];

		const f32 lfPassedOn = lfAbsorbed * 0.5f;

		// ARTIST 0x825E1754..0x825E1770 loads the passer and calls unconditionally.
		const VecFloat lvPassedOn(lfPassedOn);
		lpImpulseParams->mpImpulsePasser->PassOnImpulse(lu8NextSlot, lpImpulseParams, lvPassedOn);

	}

	void DeformationSensor::AddContactsToPenetrationSolver(PenetrationSolver* lpSolver,
	                                                       DeformableObject* lpDefObjBase,
	                                                       s32 liWorldObjectIndex, s32 liParentObjectIndex,
	                                                       bool lbVehicleWheelsAllHaveTraction) const
	{
		Vector3 laWorldContactPointOnB[3];       // :720
		u16     lau8StoredWorldContacts[3];      // :721
		u16     lau8StoredVehicleContacts[3];    // :722
		s32     liNumValidWorldContacts = 0;     // :723
		s32     liNumValidVehicleContacts = 0;   // :724

		for ( s32 liContact = 0; liContact < mi32NumStoredContacts; ++liContact )
		{
			const StoredContact& lContact = maStoredContacts[liContact];
			CGS_ASSERT_AT(rw::math::vpu::IsValid(lContact.mLocalPointOnA), "RwMathVPU::IsValid(lContact.mLocalPointOnA)", CGS_ARTIST_BRNDEFORMATIONSENSOR_FILE, 733);
			CGS_ASSERT_AT(rw::math::vpu::IsValid(lContact.mLocalPointOnB), "RwMathVPU::IsValid(lContact.mLocalPointOnB)", CGS_ARTIST_BRNDEFORMATIONSENSOR_FILE, 734);
			CGS_ASSERT_AT(rw::math::vpu::IsValid(lContact.mNormal), "RwMathVPU::IsValid(lContact.mNormal)", CGS_ARTIST_BRNDEFORMATIONSENSOR_FILE, 735);

			if ( lContact.IsVehicleContact() )
			{
				lau8StoredVehicleContacts[liNumValidVehicleContacts++] = static_cast<u16>(liContact);
			}
			else
			{
				lau8StoredWorldContacts[liNumValidWorldContacts] = static_cast<u16>(liContact);
				laWorldContactPointOnB[liNumValidWorldContacts++] = lContact.mLocalPointOnB;
			}
		}

		Vector3 lJoin;                 // :748
		Vector3 lContactPointOnB;      // :749
		u16     lu8ContactIndex;       // :750
		u16     lu8InnerContactIndex;  // :751

		for ( s32 liContact = 0; liContact < liNumValidWorldContacts; ++liContact )
		{
			lu8ContactIndex = lau8StoredWorldContacts[liContact];
			const StoredContact& lContact = maStoredContacts[lu8ContactIndex];
			lContactPointOnB = laWorldContactPointOnB[lu8ContactIndex];

			for ( s32 liInnerContact = liContact + 1; liInnerContact < liNumValidWorldContacts; ++liInnerContact )
			{
				lu8InnerContactIndex = lau8StoredWorldContacts[liInnerContact];
				const StoredContact& lInnerContact = maStoredContacts[lu8InnerContactIndex];
				lJoin = lContactPointOnB - laWorldContactPointOnB[lu8InnerContactIndex];

				if ( lInnerContact.mfProjectedDist < lContact.mfProjectedDist )
				{
					if ( rw::math::vpu::Dot(lJoin, lInnerContact.mNormal) < rw::math::vpu::GetVecFloat_Zero() )
					{
						lau8StoredWorldContacts[liContact] = lau8StoredWorldContacts[liNumValidWorldContacts - 1];
						laWorldContactPointOnB[liContact]  = laWorldContactPointOnB[liNumValidWorldContacts - 1];
						--liNumValidWorldContacts;
						--liContact;
						break;
					}
				}
				else
				{
					if ( rw::math::vpu::Dot(lJoin, lContact.mNormal) >= rw::math::vpu::GetVecFloat_Zero() )
					{
						lau8StoredWorldContacts[lu8InnerContactIndex] = lau8StoredWorldContacts[liNumValidWorldContacts - 1];
						laWorldContactPointOnB[lu8InnerContactIndex]  = laWorldContactPointOnB[liNumValidWorldContacts - 1];
						--liNumValidWorldContacts;
						--liInnerContact;
					}
				}
			}
		}

		Vector3 lLocalSpherePosition = GetLocalPosition();   // :794
		Vector3 lPointOnA;                                   // :795
		Vector3 lPointOnB;                                   // :796
		Vector3 lNormal;                                     // :797

		PenetrationContact* lpaWorldContacts = lpSolver->GetWorldContacts();   // :799
		s32 liNumWorldContacts = lpSolver->GetNumWorldContacts();              // :800

		for ( s32 liContact = 0; liContact < liNumValidWorldContacts; ++liContact )
		{
			const StoredContact& lContact = maStoredContacts[lau8StoredWorldContacts[liContact]];   // :811
			lPointOnA = lContact.mLocalPointOnA + lLocalSpherePosition;

			CGS_ASSERT_AT(liNumWorldContacts < KI_MAX_PENETRATION_CONTACTS,
			              "liNumWorldContacts < KI_MAX_PENETRATION_CONTACTS", CGS_ARTIST_BRNDEFORMATIONSENSOR_FILE, 816);

			uintptr_t luAddress = reinterpret_cast<uintptr_t>(&lpaWorldContacts[liNumWorldContacts]);   // :818
			__dcbz128(128, reinterpret_cast<void*>(luAddress));
			lpaWorldContacts[liNumWorldContacts].mPointOnA = lPointOnA;
			lpaWorldContacts[liNumWorldContacts].mPointOnB = lContact.mLocalPointOnB;
			lpaWorldContacts[liNumWorldContacts].mNormal   = lContact.mNormal;
			lpaWorldContacts[liNumWorldContacts].miIndexA  = liParentObjectIndex;
			lpaWorldContacts[liNumWorldContacts].miIndexB  = liWorldObjectIndex;
			++liNumWorldContacts;
		}

		PenetrationContact* lpaVehicleContacts = lpSolver->GetVehicleContacts();   // :828
		s32 liNumVehicleContacts = lpSolver->GetNumVehicleContacts();              // :829
		Vector3 lZeroYNormal;                                                      // :830
		rw::math::vpu::MaskScalar lbAllWheelsHaveTractionMask(lbVehicleWheelsAllHaveTraction);   // :831

		for ( s32 liContact = 0; liContact < liNumValidVehicleContacts; ++liContact )
		{
			const StoredContact& lContact = maStoredContacts[lau8StoredVehicleContacts[liContact]];   // :840
			CGS_ASSERT_AT(lContact.mbValid, "lContact.mbValid", CGS_ARTIST_BRNDEFORMATIONSENSOR_FILE, 842);
			CGS_ASSERT_AT(lContact.mpOtherSensor, "lContact.mpOtherSensor", CGS_ARTIST_BRNDEFORMATIONSENSOR_FILE, 843);
			CGS_ASSERT_AT(lContact.mpOtherVehicle, "lContact.mpOtherVehicle", CGS_ARTIST_BRNDEFORMATIONSENSOR_FILE, 844);

			lPointOnA = lContact.mLocalPointOnA + lLocalSpherePosition;
			lPointOnB = lContact.mLocalPointOnB + lContact.mpOtherSensor->GetLocalPosition();

			Vector3 lOtherCarYAxis = lContact.mpOtherVehicle->GetVehiclePhysics()->GetTransform().GetY();   // :850
			lZeroYNormal = lContact.mNormal - lOtherCarYAxis * rw::math::vpu::Dot(lContact.mNormal, lOtherCarYAxis);
			lNormal = rw::math::vpu::Select(rw::math::vpu::MaskScalar(lContact.mpOtherVehicle->GetVehiclePhysics()->GetAllWheelsHaveTraction()),
			                                rw::math::vpu::Select(lbAllWheelsHaveTractionMask, lZeroYNormal, lContact.mNormal), lContact.mNormal);

			uintptr_t luAddress = reinterpret_cast<uintptr_t>(&lpaVehicleContacts[liNumVehicleContacts]);   // :861
			__dcbz128(128, reinterpret_cast<void*>(luAddress));
			lpaVehicleContacts[liNumVehicleContacts].mPointOnA = lPointOnA;
			lpaVehicleContacts[liNumVehicleContacts].mPointOnB = lPointOnB;
			lpaVehicleContacts[liNumVehicleContacts].mNormal   = lNormal;
			lpaVehicleContacts[liNumVehicleContacts].miIndexA  = liParentObjectIndex;
			lpaVehicleContacts[liNumVehicleContacts].miIndexB  = static_cast<s32>(lContact.mpOtherVehicle - lpDefObjBase);
			++liNumVehicleContacts;
		}

		lpSolver->SetNumWorldContacts(liNumWorldContacts);
		lpSolver->SetNumVehicleContacts(liNumVehicleContacts);
	}

	// =============================================================================================
	// ClearNonWorldContacts @ 0x825C1050.
	//
	// Reconstructed store-for-store from the X360 ARTIST asm. It does two things, in order:
	//  1) Swap-remove compaction of the stored-contacts array: walk the live contacts by index;
	//     whenever a contact is a VEHICLE contact, overwrite it with the last live contact (the asm
	//     copies the whole 64-byte record as eight 64-bit words from (count<<6)+this-0x20, i.e.
	//     contact[count-1] -- on the host that is a struct assignment of the 80-byte record),
	//     decrement the live count, and re-test the slot just refilled before advancing.
	//     ⭐ 2026-08-23: the test used to be the reconstructed alias `mu32NonWorldFlag` on an opaque
	//     record. The asm reads it at sensor+0x54 (`addi r6,r3,0x54` @0x825C1064, then +0x40 per
	//     contact) == contact[i]+0x34 == mpOtherVehicle -- the SAME word
	//     AddContactsToPenetrationSolver uses to pick its vehicle list (`lwz r11,0(r30)`, r30 ==
	//     contact+0x34). So "non-world" IS "has an other vehicle", and the alias is retired onto the
	//     real member. Same instruction, same semantics, no behaviour change on either build.
	//  2) Reset the post-physics scratch state: mfMaxPointDisplacement = 100.0, zero the two 16-byte
	//     vectors, and zero mu32PostPhysicsReset.
	//
	// Caller (X360 xref): BrnPhysics::Deformation::DeformableObject::UpdatePostPhysics.
	void DeformationSensor::ClearNonWorldContacts()
	{
		// DWARF local liIndex (BrnDeformationSensor.h:320). Swap-remove: pull the last live
		// contact into this slot, drop the live count, step back so the refilled slot is re-tested.
		for ( s32 liIndex = 0; liIndex < mi32NumStoredContacts; ++liIndex )
		{
			if ( maStoredContacts[liIndex].IsVehicleContact() )
			{
				maStoredContacts[liIndex] = maStoredContacts[mi32NumStoredContacts - 1];
				--liIndex;
				--mi32NumStoredContacts;
			}
		}
		// (The PC tree's do/while form spanned the lines below; kept for the file's __LINE__ layout.)





		// Post-physics scratch reset.
		mImpulseContact.mfImpactTimeInFrame = 100.0f;   // disarm (walls leg 4 rename)
		CgsPhysics::PhysicsSimulationIO::OutContactSpy& lrSpy = mContactSpy;
		lrSpy.mFrictionStress.SetZero();
		lrSpy.mNormalStress.SetZero();
		lrSpy.muTag = 0;   // spy reset (walls leg 4 rename)
	}

	// =============================================================================================
	// StoredImpulseContact::GetInverse (DWARF :68) -- 2026-08-14 (walls leg 4). The role-swapped
	// record for the equal-and-opposite car-car apply, per its own declaration gloss: point-on-A
	// <-> point-on-B, normal negated; ownership/time/id fields carry over.
	//
	// ⚠️⚠️ TWO CLAIMS THAT USED TO STAND HERE ARE FALSIFIED BY MEASUREMENT (2026-09-03).
	//
	// (1) "Dead at runtime today (no car-car contacts on the junkyard path)" -- it is NOT dead.
	//     Five instrumented runs produced 741 race-car car-car sensor rows and 12,891 traffic
	//     ones; ApplyCarCarImpulse reaches this function on every one of them.
	//
	// (2) The carry-over of mpOtherVehicle makes the victim's record SELF-REFERENTIAL, and that
	//     is now observed rather than reasoned. ApplyCarCarImpulse applies `lContact` to this car
	//     (mpOtherVehicle == the other car, correct), then hands the other car this inverse --
	//     whose mpOtherVehicle is still the other car, i.e. the receiver itself. Measured with
	//     the [st-mag] gid/oGid fields, over runs tr_N1510b / tr_N1555b / tr_N1600b / tr_OGID:
	//     both halves of every race-car/traffic collision are logged on the SAME present with
	//     mirrored directions (74/74, 50/50 and 7/7 race-car presents), and while the race car
	//     (gid 0) names oGid 587/239/404/452 correctly, traffic gid 587 names oGid 587, gid 239
	//     names 239, gid 404 names 404 and gid 452 names 452 -- every traffic car names ITSELF.
	//     Zero rows anywhere carry owner 2 with oOwner 1.
	//     ⇒ The showtime x15 victim gain in ApplySensorImpulse therefore cannot fire on traffic:
	//       its first predicate asks the victim whether the VICTIM is in showtime, and its second
	//       (HasBouncedThisFrame on "the other") is self-referential for the same reason.
	//
	// ✅ SETTLED FROM THE IMAGE, 2026-09-03 -- AND THE ANSWER IS "NEITHER FIELD IS GetInverse's JOB".
	//    The X360 build inlines this function into ApplyCarCarImpulse @0x82624C08, so the whole
	//    reversed record is visible as stack stores at var_1D0 (sp+0xE0):
	//        +0x00 <- mPointOnB          (lvx r24 == &lContact+0x10, stored 0x8262516C)
	//        +0x10 <- mPointOnA          (lvx r31,                   stored 0x82625180)
	//        +0x20 <- -mNormal           (vxor v0,v13,0x80000000,    stored 0x826251C8)
	//        +0x30 <- r30 == `this`      (0x82625188)   <-- THE ATTACKING CAR
	//        +0x34 <- r28 == this->maDeformationSensors[liSensorIndex]  (0x8262518C)
	//        +0x38 <- lfs 0x38(r31)      mfImpactTimeInFrame (0x82625174)
	//        +0x3C <- lwz 0x3C(r31)      mContactId          (0x82625178)
	//    r30 and r28 are the ENCLOSING frame's values (`mr r30,r3` @0x82624C24;
	//    `add r28, 0x1B0*(idx+0xF), r30` @0x82625114, the same register handed to call #1 as its
	//    sensor argument). GetInverse's signature takes only the output record (DWARF :68), so it
	//    cannot produce either of them: the ownership half is written BY THE CALL SITE, and that
	//    is where the fix landed (BrnDeformableObject.cpp, ApplyCarCarImpulse).
	//    ⇒ Whether the inlined GetInverse copied or swapped these two fields is UNKNOWABLE from
	//      this image -- the call site's two stores kill whatever it wrote. The copy below is
	//      therefore left exactly as it was: it is dead either way, and changing it would be a
	//      cosmetic guess dressed as evidence. ⛔ Do not re-chase this; the behaviour question is
	//      closed at the call site.
	// =============================================================================================
	void StoredImpulseContact::GetInverse(StoredImpulseContact& lrInverse) const
	{
		lrInverse.mPointOnA = mPointOnB;
		lrInverse.mPointOnB = mPointOnA;
		// ARTIST ApplyCarCarImpulse 0x826251C4: flip the sign bit of every lane.
		lrInverse.mNormal = -mNormal;
		lrInverse.mpOtherVehicle      = mpOtherVehicle;
		lrInverse.mpOtherSensor       = mpOtherSensor;
		lrInverse.mfImpactTimeInFrame = mfImpactTimeInFrame;
		lrInverse.mContactId          = mContactId;
	}

}
}

// FOLDED FROM BrnDeformationSensor_ValidateAndAddContact.cpp
// ============================================================================
// GameSource/Physics/DeformationManager/DeformationPhysics/
// BrnDeformationSensor_ValidateAndAddContact.cpp
//
// ⭐ SLICE TU (big-five #2 wave, 2026-08-06): DeformationSensor::ValidateAndAddContact
// @0x825E1788, MOVED VERBATIM out of BrnDeformationSensor.cpp -- it is the storage callee of
// the mounted DeformationManager contact-bridge slice (ReadPotentialContact /
// ReadPotentialVehicleWorldContact). The file-scope helpers this body uses (the sphere view,
// Dot3/Sub3, the 0.01 tolerance) are duplicated from the home TU's anonymous namespace --
// internal linkage, no ODR exposure. BrnDeformationSensor.cpp is mounted too, so folding this
// body back is a plain move.
//
// The caller chain tops out at PhysicsModule::Update.
// ============================================================================

#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnDeformationSensor.h"

#include "GameShared/GameClasses/Geometric/Primitives/CgsSphere.h"
#include "GameShared/GameClasses/SceneManager/SharedIO/CgsPotentialContact.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT
#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnDeformableObject.h"    // DeformableObject
#include "rw/math/vpu/matrix44affine_operation.h"    // rw::math::vpu::TransformPoint (the localB rebase)
#include "rw/math/vpu/vector3_operation.h"           // rw::math::vpu::Magnitude (the normal-magnitude tripwire)


namespace BrnPhysics
{
namespace Deformation
{

	// =============================================================================================
	// ValidateAndAddContact @ 0x825E1788 -- validate a candidate contact, keep the 3 deepest, latch
	// the EARLIEST-IMPACT record. Returns true if the contact was kept.
	//
	// Flow (this == v0/r31, lrPotential == r5/r28, lpOtherSensor == r13/r26):
	//   1) Normalise lrPotential.mNormal; tripwire assert |mag(normal)-1| ~ 0 (line 473). Non-gating.
	//   2) Build a candidate StoredContact: mLocalPointOnA/B from the transformed contact points,
	//      mNormal, mfProjectedDist, mpOtherVehicle, mpOtherSensor, mbValid=1.
	//   3) Insert: if mi32NumStoredContacts < 3 append + increment; else (==3 full) replace the slot
	//      with the smallest mfProjectedDist (keep the 3 deepest contacts).
	//   4) Form the swept impact time t = penetrationDepth / closingDisplacement, both measured
	//      ALONG THE CONTACT NORMAL; if it is in [0,1] and earlier than the record's stored time,
	//      latch mImpulseContact + the contact spy. Then return on the basis/t gates.
	// The VMX projection/normalise math is modelled per-lane; the contact-array insertion + count
	// updates + named scratch writes are exact.
	//
	// ⭐⭐⭐ 2026-08-16 (walls leg 10). Step (4) is THE gate on the whole deformation impulse path:
	// mImpulseContact is the only thing DeformationSensor::GetImpulse reads, GetImpulse is the only
	// feed into DeformableObject::UpdateContacts, and UpdateContacts is the only caller of
	// ApplyCarWorldImpulse. Its arithmetic was wrong in three places (see the block notes below),
	// which is why a wall was detected by the penetration solver for nine legs and never produced
	// a single impulse. Measured before the fix, at 30.4 m/s into the junkyard wall:
	//   [latch] WALLFACE nrm 0.512652 0 0.858597 | pen 208.821777 basis 1.000000 t 208.821747
	//           latched 0        <- "t" was a WORLD COORDINATE, so the t <= 1.0 gate could not pass
	// =============================================================================================
	void DeformationSensor::StoreContact(Matrix44Affine::InParam lInverseVehicleTransform,
	                                     const CgsSceneManager::SceneManagerIO::PotentialContact& lPotentialContact,
	                                     DeformableObject* lpOtherVehicle,
	                                     DeformationSensor* lpOtherSensor)
	{
		Vector3 lProjectedPoint = lPotentialContact.mPointOnA + mPointDisplacement_BiggestImpulseThisFrame.GetVector3();   // :398
		f32     lfDist = rw::math::vpu::Dot(lPotentialContact.mNormal, lProjectedPoint - lPotentialContact.mPointOnB);    // :399

		StoredContact lNewContact;                                                                                         // :402
		lNewContact.mLocalPointOnA  = rw::math::vpu::TransformPoint(lPotentialContact.mPointOnA, lInverseVehicleTransform) - GetLocalPosition();
		lNewContact.mLocalPointOnB  = lPotentialContact.mPointOnB;
		lNewContact.mNormal         = lPotentialContact.mNormal;
		lNewContact.mfProjectedDist = lfDist;
		lNewContact.mpOtherVehicle  = lpOtherVehicle;
		lNewContact.mpOtherSensor   = lpOtherSensor;
		lNewContact.mbValid         = true;

		if ( lpOtherVehicle != 0 )
		{
			Matrix44Affine lInvTransform;                                                                                  // :417
			lpOtherVehicle->GetInverseTransform(lInvTransform);
			lNewContact.mLocalPointOnB = rw::math::vpu::TransformPoint(lPotentialContact.mPointOnB, lInvTransform) - lpOtherSensor->GetLocalPosition();
		}

		if ( mi32NumStoredContacts < static_cast<s32>(KU_MAX_STORED_CONTACTS) )
		{
			maStoredContacts[mi32NumStoredContacts] = lNewContact;
			++mi32NumStoredContacts;
		}
		else
		{
			StoredContact lFurthestSoFar = lNewContact;                                                                    // :432

			for ( s32 i = 0; i < mi32NumStoredContacts; ++i )
			{
				if ( lFurthestSoFar.mfProjectedDist < maStoredContacts[i].mfProjectedDist )
				{
					StoredContact lTemp = maStoredContacts[i];                                                             // :439
					maStoredContacts[i] = lFurthestSoFar;
					lFurthestSoFar = lTemp;
				}
			}
		}
	}

	bool DeformationSensor::ValidateAndAddContact(Matrix44Affine::InParam lInverseVehicleTransform,
	                                              const CgsSceneManager::SceneManagerIO::PotentialContact& lPotentialContact,
	                                              ContactId lContactId,
	                                              DeformableObject* lpOtherCar,
	                                              DeformationSensor* lpOtherSensor)
	{
		Vector3 lNormal = lPotentialContact.mNormal;                                                                       // :472
		CGS_ASSERT_AT(rw::math::vpu::IsZero(rw::math::vpu::Magnitude(lNormal) - rw::math::vpu::GetVecFloat_One(), 0.01f),
		              "RwMathVPU::IsZero( RwMath::Magnitude( lNormal ) - RwMathVPU::GetVecFloat_One(), 0.01f )", CGS_ARTIST_BRNDEFORMATIONSENSOR_FILE, 473);

		StoreContact(lInverseVehicleTransform, lPotentialContact, lpOtherCar, lpOtherSensor);

		VecFloat lvfSeperation = rw::math::vpu::Dot(lPotentialContact.mPointOnA - lPotentialContact.mPointOnB, lNormal);   // :478
		VecFloat lvfMotionTowards = rw::math::vpu::Dot(mPointDisplacement_BiggestImpulseThisFrame.GetVector3(), -lNormal);  // :479

		if ( lpOtherSensor != 0 )
		{
			lvfMotionTowards += rw::math::vpu::Dot(lpOtherSensor->mPointDisplacement_BiggestImpulseThisFrame.GetVector3(), lNormal);
		}

		VecFloat lvfImpactTime = rw::math::vpu::Max(rw::math::vpu::GetVecFloat_Zero(), lvfSeperation / lvfMotionTowards);   // :488

		if ( lvfMotionTowards > 0.0f
		     && lvfImpactTime <= rw::math::vpu::GetVecFloat_One()
		     && lvfImpactTime >= rw::math::vpu::GetVecFloat_Zero()
		     && lvfImpactTime < mImpulseContact.mfImpactTimeInFrame )
		{
			mImpulseContact.mPointOnA           = lPotentialContact.mPointOnA;
			mImpulseContact.mPointOnB           = lPotentialContact.mPointOnB;
			mImpulseContact.mNormal             = lNormal;
			mImpulseContact.mContactId          = lContactId;
			mImpulseContact.mpOtherVehicle      = lpOtherCar;
			mImpulseContact.mpOtherSensor       = lpOtherSensor;
			mImpulseContact.mfImpactTimeInFrame = lvfImpactTime;

			mContactSpy.mIDA.Set(lPotentialContact.muVolumeInstanceIdA.GetEntityId(), 0, 0);
			mContactSpy.mIDB.Set(lPotentialContact.muVolumeInstanceIdB.GetEntityId(), 0, 0);
			mContactSpy.mNormal   = lNormal;
			mContactSpy.mPointOnA = lPotentialContact.mPointOnA;
			mContactSpy.mPointOnB = lPotentialContact.mPointOnB;
			mContactSpy.muTag     = lContactId;
		}

		return ( lvfMotionTowards > 0.0f && lvfImpactTime <= rw::math::vpu::GetVecFloat_One() ) || lvfSeperation < 0.01f;
	}
}
}
