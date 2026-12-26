#pragma once

#include <cstddef>                                       // offsetof -- the StoredContact layout pins
#include "types.hpp"
#include "GameShared/GameClasses/Physics/CgsPhysicsSimulationIO_Events.h"
#include "BrnCommonTypes.h"                              // Vector3, Vector3Plus, Matrix44Affine, VecFloat
#include "GameShared/GameClasses/SceneManager/CgsVolumeInstanceId.h"  // CgsSceneManager::VolumeInstanceId (mVolInstId, DWARF :269)
#include "GameSource/Physics/ContactSpies/BrnContactId.h"  // BrnPhysics::ContactId
#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnCollidableBody.h"          // CollidableBody (canonical base) + ImpulseParams
#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnSharedDeformationEnums.h"  // ENextSensorDirection
#include "GameSource/Physics/DeformationManager/SharedIO/BrnDeformationState.h"                 // CarSensorState (OutputState)
#include "SharedClasses/Physics/Deformation/BrnSensorSpec.h"                                     // SensorSpec (OutputState)
#include "GameShared/GameClasses/Geometric/Primitives/CgsSphere.h"   // CgsGeometric::Sphere (the inline position accessors)
#include "rw/math/vpu/matrix44affine_operation.h"   // TransformPoint (UpdateWorldPosition)
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"   // CgsSceneManager::EntityId

// BrnPhysics::Deformation::DeformationSensor, homed at its mirrored DWARF path. The sensor IS a
// CollidableBody (it derives the canonical base, BrnCollidableBody.h) and carries the streamed spec
// pointer, this-frame point-displacement / biggest-impulse vector, the stored-contacts array, the
// car-on-car impulse contact, a contact spy, a scene volume-instance id, the live contact count, the
// local/world collision spheres and the accumulated scratch amount.
//
// DWARF MEMBER ORDER (BrnDeformationSensor.h:262-273): mpSpec, mPointDisplacement_BiggestImpulseThisFrame,
// maStoredContacts[3], mImpulseContact, mContactSpy, mVolInstId, miNumStoredContacts, mpLocalSpaceSphere,
// mpWorldSpaceSphere, mfScratchAmount.
//
// RECONCILIATION -- one Wave-2 consumer still constrains this header:
//   * BrnIKBodyPart.cpp (Wave-2) :: GetBiggestImpulseThisFrame() -- bodied against the real DWARF member
//     mPointDisplacement_BiggestImpulseThisFrame (the +0x10 16-byte vector the detach test splats its
//     w lane from), replacing the previous declared-only stub over the opaque leading run.
//
// StoredContact carries its seven real DWARF members host-natively; there is no opaque POD and no
// `StoredContactView` (an 80-byte view over a 64-byte record ran past the end -- see the layout pin
// in BrnDeformationSensor.cpp). Console +0x34 IS mpOtherVehicle (a 4-byte console pointer), so the
// old mu32NonWorldFlag alias is gone. Proven twice --
//   ClearNonWorldContacts        @0x825C1064 `addi r6,r3,0x54` + `lwz r10,0(r6)`  (sensor+0x54 ==
//                                contact[0]+0x34) then `addi r6,r6,0x40` per contact;
//   AddContactsToPenetrationSolver @0x825E1EAC `addi r30,r29,0x24` (r29 == contact+0x10, so r30 ==
//                                contact+0x34) + `lwz r11,0(r30)` -> non-zero picks the VEHICLE list.
// Same word, same meaning: "non-world" == "has an other vehicle". ClearNonWorldContacts therefore
// now reads `maStoredContacts[i].mpOtherVehicle != nullptr` by name.
//
// X360 pointers are 32-bit; on the 64-bit host every embedded pointer widens, so absolute byte
// offsets do NOT hold on the host and are never hard-coded. Members are pinned BY NAME; sensor-array
// indexing uses sizeof(DeformationSensor) for stride, so the exact host byte size is not
// load-bearing (console 432 == 0x1B0; the host figure is larger and is nobody's constant). GROW the
// reconstructed scratch overlay into the real DWARF members as further sensor TUs land -- do not fork.

namespace CgsSceneManager { namespace SceneManagerIO { class PotentialContact; } }

// Collision sphere; its leading 16 bytes are centre.xyz + radius.w. Its canonical home is
// CgsGeometric (GameShared/GameClasses/Geometric/Primitives/CgsSphere.h); referenced only by
// pointer here, so a forward declaration suffices.

namespace CgsPhysics { namespace PhysicsSimulationIO { struct OutputBuffer; } }

namespace BrnPhysics
{
namespace PhysicsModuleIO { struct PotentialContactInterface; }
namespace Deformation
{
	// The full streamed sensor spec lives in SharedClasses/Physics/Deformation/BrnSensorSpec.h; the
	// sensor holds it only by const pointer (mpSpec), so a forward declaration suffices and avoids an
	// include cycle (the streamed spec embeds sensor specs, not sensors).
	struct SensorSpec;

	// The penetration solver the sensor feeds its contacts into (AddContactsToPenetrationSolver param);
	// referenced only by pointer, so forward-declared (home: BrnPenetrationSolver.h).
	struct PenetrationSolver;

	// The two-vehicle deformation system passes contacts between cars by pointer, so the
	// contact record references the *other* car and its sensor only by pointer -- forward
	// declarations suffice and avoid a header cycle (DeformableObject embeds DeformationSensor
	// by value, and DeformableObject itself is reconstructed in BrnDeformableObject.h which
	// includes THIS header).
	struct DeformableObject;
	struct DeformationSensor;

	// ADDITIVE GROW (car-car-impulse group): one stored CAR-ON-CAR impulse contact record --
	// distinct from StoredContact above (which is the post-physics scratch contact). This is the
	// record DeformableObject::ApplyCarCarImpulse consumes: the two contact points (one on each
	// body), the shared surface normal, the other vehicle + its sensor, the sub-frame impact time
	// and the packed contact id. The member SEQUENCE + names + types are DWARF-authoritative
	// (references/DecFIGS/dwarfdump/.../BrnDeformationSensor.h:57, struct StoredImpulseContact,
	// offsets mPointOnA/mPointOnB/mNormal/mpOtherVehicle/mpOtherSensor/mfImpactTimeInFrame/
	// mContactId). GetInverse swaps the A/B roles (point-on-A<->point-on-B, negated normal) so the
	// SAME impulse can be applied to the other car with the contact reversed.
	struct StoredImpulseContact
	{
		Vector3               mPointOnA;            // contact point on this body
		Vector3               mPointOnB;            // contact point on the other body
		Vector3               mNormal;              // shared surface normal
		DeformableObject*     mpOtherVehicle;       // the other car
		DeformationSensor*    mpOtherSensor;        // the other car's sensor that owns the contact
		f32                   mfImpactTimeInFrame;  // sub-frame time of impact (0..1)
		BrnPhysics::ContactId mContactId;           // packed contact identity

		// DWARF :68. Produce the role-swapped contact (A<->B, normal reversed) used to apply the
		// equal-and-opposite impulse to the other vehicle. Owned by the StoredImpulseContact TU --
		// declared-only (ApplyCarCarImpulse calls it BY NAME; the per-TU gate needs only the decl).
		void GetInverse(StoredImpulseContact& lrInverse) const;
	};

	// One stored contact record -- the post-physics penetration contact ValidateAndAddContact keeps
	// (3 deepest per sensor) and AddContactsToPenetrationSolver drains. The member SEQUENCE + names +
	// types are DWARF-authoritative (references/DecFIGS/dwarfdump/.../BrnDeformationSensor.h:42).
	//
	// HOST-NATIVE. The console packs mfProjectedDist +0x30 / mpOtherVehicle +0x34 / mpOtherSensor +0x38 /
	// mbValid +0x3C into 64 bytes only because its pointers are 4 bytes. On the host the two pointers
	// widen, so the record is 80 bytes -- and that is the CORRECT host layout, exactly as every other
	// reconstructed record in this tree. Nothing indexes it by byte offset; the console offsets below
	// are documentation for reading the asm, never arithmetic.
	//   ASM WITNESS (AddContactsToPenetrationSolver @0x825E1D20, r29 == contact+0x10, stride 0x40):
	//     0x825E1DA4 lvx128 v0,r29,-0x10          -> mLocalPointOnA  (contact +0x00)
	//     0x825E1E28 lvx128 v0,r0,r29             -> mLocalPointOnB  (contact +0x10)
	//     0x825E1EB4 lvx128 v0,r30,-0x14 (r30==r29+0x24) -> mNormal   (contact +0x20)
	//     0x825E1FCC lfs    f0,0x30(r3)           -> mfProjectedDist (contact +0x30)
	//     0x825E2270 lwz    r11,0x34(r31)         -> mpOtherVehicle  (contact +0x34)
	//     0x825E224C lwz    r11,0x38(r31)         -> mpOtherSensor   (contact +0x38)
	//     0x825E2224 lbz    r11,0x3C(r31)         -> mbValid  (a BYTE load: it is a bool, not a u32)
	struct StoredContact
	{
		Vector3            mLocalPointOnA;   // console +0x00 -- sphere-relative point on THIS body
		// ⚠️ THE FIELD HAS TWO SPACES, BY DESIGN; mixing them is the +-1667 m launch. For a VEHICLE
		// contact (mpOtherVehicle != 0) this is
		// sphere-relative in the OTHER CAR's body space, exactly like mLocalPointOnA is in this
		// one's -- ValidateAndAddContact @0x825E1940..0x825E19B8 builds it, and Solve()'s vehicle
		// loop transforms it by body B. For a WORLD contact it is a RAW WORLD point, because the
		// world has no transform and Solve()'s world loop deliberately does not transform it.
		Vector3            mLocalPointOnB;   // console +0x10 -- see above: other-body local, or world
		Vector3            mNormal;          // console +0x20 -- shared surface normal
		f32                mfProjectedDist;  // console +0x30 -- swept depth along the normal (sort key)
		DeformableObject*  mpOtherVehicle;   // console +0x34 -- null => WORLD contact, else vehicle
		DeformationSensor* mpOtherSensor;    // console +0x38 -- the other car's sensor
		bool               mbValid;          // console +0x3C

		// DWARF :53. The world-vs-vehicle discriminator both console consumers spell as the +0x34
		// word being non-zero (see the header banner's two asm witnesses).
		bool IsVehicleContact() const { return mpOtherVehicle != 0; }
	};

	// HOST layout pin. Not the console's 64 -- three 16-byte Vector3 + f32 + 4 pad + two 8-byte
	// pointers + bool, 16-aligned == 80. It exists to make the record's size a CHECKED fact rather
	// than an assumption: the defect this replaced was an 80-byte view laid over a 64-byte record.
	CGS_STATIC_ASSERT((__alignof(StoredContact) == 16), "StoredContact is 16-aligned (its leading Vector3)");
	CGS_STATIC_ASSERT((offsetof(StoredContact, mLocalPointOnB) == 16), "mLocalPointOnB @ +16");
	CGS_STATIC_ASSERT((offsetof(StoredContact, mNormal) == 32), "mNormal @ +32");
	CGS_STATIC_ASSERT((offsetof(StoredContact, mfProjectedDist) == 48), "mfProjectedDist @ +48");

	// DWARF BrnDeformationSensor.h:97. DeformationSensor IS a CollidableBody (canonical base, vptr at
	// console +0x0). The vptr occupies the leading word; the named DWARF members begin at console +0x4.
	struct DeformationSensor : public CollidableBody
	{
		static const u32 KU_MAX_STORED_CONTACTS = 3;   // DWARF: maStoredContacts[3]

		// ---- DWARF leading members (console +0x04 onward) --------------------------------------
		// DWARF :262. The streamed sensor spec (rest offset, per-direction limits, radius, links). Held
		// by const pointer; console +0x4 (immediately after the vptr).
		const SensorSpec* mpSpec;

		// DWARF :265. This-frame point-displacement / biggest-impulse vector (Vector3Plus: xyz =
		// displacement, w = the biggest impulse magnitude this frame). Console +0x10 -- the 16-byte
		// vector IKBodyPart::CheckSensorForcesForJointDetachment @ 0x825C17F8 loads and broadcasts the
		// w lane of (vspltw v0,v0,3) into its peak-impulse max-fold. GetBiggestImpulseThisFrame() returns it.
		Vector3Plus mPointDisplacement_BiggestImpulseThisFrame;

		// console +0x20 -- stored-contacts array. DWARF :266. Console stride 0x40 (4-byte pointers);
		// HOST stride is sizeof(StoredContact) == 80 and is never spelled as a constant.
		StoredContact maStoredContacts[KU_MAX_STORED_CONTACTS];

		StoredImpulseContact mImpulseContact;                        // X360 +0xE0
		CgsPhysics::PhysicsSimulationIO::OutContactSpy mContactSpy;  // X360 +0x120

		// ⭐ PROMOTED out of the opaque span 2026-08-14 (deformation-mount wave): the DWARF
		// mVolInstId (:269), console +0x190. DeformableObject::ResetSensors @0x82623D60 writes it
		// per sensor: `ld r10,0x6710(this)` (the object's 8-byte mHandlingBodyID) -> keep the HIGH
		// dword (`clrrdi r10,r10,32` == the entity word) -> `or` in the sensor's collidable-body
		// index -> `std 0x1AE0(r7)` == sensor+0x190. The PS3 twin (@0x7446FC) names the member
		// verbatim: v34->mVolInstId.muId = (entityWord) | sceneIndex.
		CgsSceneManager::VolumeInstanceId mVolInstId;   // console +0x190 (DWARF :269)

		// ---- DWARF trailing members (console +0x198 onward) ------------------------------------
		// DWARF :270 miNumStoredContacts. KEPT under the committed name mi32NumStoredContacts (the
		// committed ClearNonWorldContacts spells it that way; the DWARF name miNumStoredContacts differs
		// only in the i32 width tag).
		s32 mi32NumStoredContacts;      // console +0x198 (408) -- live contact count  (DWARF :270 miNumStoredContacts)

		CgsGeometric::Sphere* mpLocalSpaceSphere;   // console +0x19C (412)  (DWARF :271)
		CgsGeometric::Sphere* mpWorldSpaceSphere;   // console +0x1A0 (416)  (DWARF :272)
		f32     mfScratchAmount;      // console +0x1A4 (420)  (DWARF :273) — accumulated scratch / damage

		// ---- trivial accessors (bodied) --------------------------------------------------------
		const CgsGeometric::Sphere* GetLocalSpaceSphere() const { return mpLocalSpaceSphere; }
		const CgsGeometric::Sphere* GetWorldSpaceSphere() const { return mpWorldSpaceSphere; }
		f32           GetScratchAmount()   const { return mfScratchAmount; }
		// DWARF h:189 `VecFloat OutputState(SensorState *)`: fills the sensor's record and returns its squared deformation. Expanded in
		// DeformableObject::OutputState (0x825C1EF0..0x825C1F64).
		VecFloat OutputState(CarSensorState* lpState)
		{
		    lpState->mfSpecScalar = mpSpec->GetRadius();
		    lpState->mDisplacementDelta = GetLocalPosition() - mpSpec->GetInitialOffset() - lpState->mDisplacement;
		    lpState->mRestPosition = mpSpec->GetInitialOffset();
		    lpState->mDisplacement = GetLocalPosition() - mpSpec->GetInitialOffset();
		    lpState->mWorldScalarVector = GetWorldPosition();
		    return rw::math::vpu::MagnitudeSquared(lpState->mDisplacement);
		}

		void SetLocalPosition(Vector3 lPosition) { mpLocalSpaceSphere->SetPosition(lPosition); }   // :124
		Vector3 GetLocalPosition() const { return mpLocalSpaceSphere->GetPosition(); }            // :128
		Vector3 GetWorldPosition() const { return mpWorldSpaceSphere->GetPosition(); }            // :132
		void UpdateWorldPosition(Matrix44Affine::InParam lBodyTransform)                                   // :294
		{
			Vector3 lNewPos = rw::math::vpu::TransformPoint(mpLocalSpaceSphere->GetPosition(), lBodyTransform);
			mpWorldSpaceSphere->SetPosition(lNewPos);
		}
		u8 GetNextSensor(ENextSensorDirection leDirection) const { return mpSpec->GetNextSensor(leDirection); }
		void SetPointDisplacement(Vector3 lPointDisp) { mPointDisplacement_BiggestImpulseThisFrame.SetVector3(lPointDisp); }   // :145
		void SetScratchAmount(f32 lfAmount) { mfScratchAmount = lfAmount; }
		VecFloat GetRadius() const { return mpLocalSpaceSphere->GetRadius(); }
		void AddScratch(f32 lfScratchAmount)   // :221
		{
			f32 lfScratchLimit = rw::math::fpu::Max(0.75f /* 0x82004018 */, mfScratchAmount);   // :223
			mfScratchAmount = rw::math::fpu::Min(lfScratchLimit, rw::math::fpu::Max(0.0f, mfScratchAmount + lfScratchAmount));
		}
		void AddToContactSpy(Vector3 lNormalStress, Vector3 lFrictionStress)
		{
			mContactSpy.mFrictionStress += lFrictionStress;
			mContactSpy.mNormalStress += lNormalStress;
		}

		// DWARF BrnDeformationSensor.h:257. This frame's biggest impulse magnitude: the w lane of the packed
		// vector. Header-inline: IKBodyPart::CheckSensorForcesForJointDetachment reads it as lvx128 + vspltw 3
		// (0x825C18EC / 0x825C18F0).
		void SetBiggestImpulseThisFrame(VecFloat lvfImpulse) { mPointDisplacement_BiggestImpulseThisFrame.SetPlus(lvfImpulse); }   // :249
		void ClearBiggestImpulseThisFrame() { mPointDisplacement_BiggestImpulseThisFrame.SetPlus(rw::math::vpu::GetVecFloat_Zero()); }   // :253
		VecFloat GetBiggestImpulseThisFrame() const
		{
			return mPointDisplacement_BiggestImpulseThisFrame.GetPlus();
		}

		// ---- Wave-3 sensor methods (DECLARED-ONLY; bodies in the sensor TUs) --------------------
		// DWARF :97. Default constructor (zero-init via ClearVariables).
		DeformationSensor() {}

		void Construct();   // BrnDeformationSensor.cpp:44

		// ARTIST 0x8260A508; DWARF BrnDeformationSensor.h:162.
		void OutputContactSpy(CgsPhysics::PhysicsSimulationIO::OutputBuffer* lpOutput,
		                      PhysicsModuleIO::PotentialContactInterface* lpContacts,
		                      CgsSceneManager::EntityId lGlobalCarId);

		// DWARF BrnDeformationSensor.cpp:90. Bind the sensor to its spec + local/world spheres and place
		// it in the body frame. (Matrix44Affine + the four trailing Vector3Plus/Vector3 args are the
		// world transform + the seeded displacement/offset vectors.)
		bool Prepare(const SensorSpec* lpSpec, CgsGeometric::Sphere* lpLocalSphere, CgsGeometric::Sphere* lpWorldSphere,
		             Matrix44Affine::InParam lWorldTransform, Vector3Plus lDisplacement,
		             Vector3 lOffsetA, Vector3 lOffsetB, Vector3 lOffsetC);

		// DWARF BrnDeformationSensor.cpp:268 -- CollidableBody override. Apply one impulse to this sensor.
		virtual void ApplyLocalImpulse(ImpulseParams* lpImpulseParams);

		// DWARF BrnDeformationSensor.cpp:202 -- CollidableBody override. Receive a passed-on impulse from
		// a neighbouring body (the trailing VecFloat is the chain's remaining magnitude).
		virtual void RecievePassedOnImpulse(const ImpulseParams* lpImpulseParams, VecFloat lvfPassedMagnitude);

		// DWARF BrnDeformationSensor.cpp:465. Validate a candidate contact (cull / clamp) and, if kept,
		// store it in maStoredContacts. Returns true if a contact was added.
		// ⭐ 2026-08-23 (traffic wave 4, SOLVER wave): parameter names taken from the DWARF
		// (BrnPhysicsUnity2.cpp:10334). The transform is the INVERSE (world -> this car), which the
		// old name `lWorldTransform` said the opposite of; `lpOtherCar` is the DWARF's spelling.
		bool ValidateAndAddContact(Matrix44Affine::InParam lInverseVehicleTransform,
		                           const CgsSceneManager::SceneManagerIO::PotentialContact& lrPotential,
		                           ContactId lContactId,
		                           DeformableObject* lpOtherCar,
		                           DeformationSensor* lpOtherSensor);

		// ⭐ 2026-08-14 (walls leg 4). Read this frame's earliest-impact record: false when disarmed
		// (mImpulseContact.mfImpactTimeInFrame > 1.0, the 100.0 sentinel), else copy the record out
		// and return true. PS3 @0x6B4ED4 (25 insns) is the whole body; X360 inlines it into
		// UpdateContacts (both sensor reads, 0x826479C8 and 0x82647D14) and keeps no out-of-line copy,
		// so it is defined here (DWARF h:149 declares it in the class).
		bool GetImpulse(StoredImpulseContact& lrOutContact)
		{
			if ( mImpulseContact.mfImpactTimeInFrame <= 1.0f )
			{
				lrOutContact = mImpulseContact;
				return true;
			}
			return false;
		}

		// DWARF BrnDeformationSensor.cpp:718. Push this sensor's stored contacts into the shared
		// penetration solver (as vehicle or world contacts per the body indices). const.
		//
		// ⭐ 2026-08-23 (traffic wave 4, SOLVER wave) -- PARAMETER NAMES WERE SWAPPED/WRONG, now the
		// DWARF's (BrnPhysicsUnity2.cpp:6563: lpSolver, lpDefObjBase, liWorldObjectIndex,
		// liParentObjectIndex, lbVehicleWheelsAllHaveTraction). a4 carries the WORLD pseudo-body
		// index (the caller passes KI_MAX_DEFORMATION_MODELS == 28), a5 carries THIS car's model
		// index -- the old `liBodyIndex`/`liWorldIndex` said the reverse. And a6 is not a "world"
		// flag at all: it is the CALLING car's all-wheels-have-traction bit, one half of the
		// normal-flattening gate in the vehicle arm (asm 0x825E21A4 lbz arg_3F + 0x825E22E4 lbz
		// +0x135B). Values always reached the solver in the right slots; only the names lied.
		void AddContactsToPenetrationSolver(PenetrationSolver* lpSolver, DeformableObject* lpDefObjBase,
		                                    s32 liWorldObjectIndex, s32 liParentObjectIndex,
		                                    bool lbVehicleWheelsAllHaveTraction) const;

		// DeformationSensor::ClearNonWorldContacts @ 0x825C1050 (COMMITTED body in BrnDeformationSensor.cpp).
		void ClearStoredContacts()   // :309
		{
			mi32NumStoredContacts = 0;
			mImpulseContact.mfImpactTimeInFrame = 100.0f;
			mContactSpy.Clear();
		}

		// Compact the stored-contacts array (remove contacts whose mpOtherVehicle is set) and reset the
		// post-physics scratch state. Caller (X360 xref): DeformableObject::UpdatePostPhysics.
		void ClearNonWorldContacts();

	private:
		void ClearVariables();   // BrnDeformationSensor.cpp:176
		void StoreContact(Matrix44Affine::InParam lInverseVehicleTransform, const CgsSceneManager::SceneManagerIO::PotentialContact& lPotentialContact,
		                  DeformableObject* lpOtherVehicle, DeformationSensor* lpOtherSensor);   // BrnDeformationSensor.cpp:394
	};
}
}

namespace BrnPhysics
{
namespace Deformation
{
	// 0x825C1050; its local liIndex is DWARF BrnDeformationSensor.h:320.
	inline void DeformationSensor::ClearNonWorldContacts()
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





		// Post-physics scratch reset.
		mImpulseContact.mfImpactTimeInFrame = 100.0f;   // disarm (walls leg 4 rename)
		CgsPhysics::PhysicsSimulationIO::OutContactSpy& lrSpy = mContactSpy;
		lrSpy.mFrictionStress.SetZero();
		lrSpy.mNormalStress.SetZero();
		lrSpy.muTag = 0;   // spy reset (walls leg 4 rename)
	}
}
}
