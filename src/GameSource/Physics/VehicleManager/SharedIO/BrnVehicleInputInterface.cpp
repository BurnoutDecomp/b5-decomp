// ARTIST compiled this unit through the nested CgsBitArray.h include (its BitArray asserts name
// containers\./CgsBitArray.h, e.g. VehicleInputInterface::SetRaceCarAddedForCollision 0x822B4770): see CgsBitArray.h.
#define CGS_ARTIST_CGSBITARRAY_NESTED_INCLUDE
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleInputInterface.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT
#define KAC_BRNVEHICLEINPUTINTERFACE_H "..\\..\\..\\GameSource\\Physics/VehicleManager/SharedIO/BrnVehicleInputInterface.h"  // ARTIST header asserts
#include "rw/math/vpu/vector3_operation.h"          // rw::math::vpu::IsValid(Vector3)
#include "rw/math/vpu/matrix44affine_operation.h"   // rw::math::vpu::IsValid(Matrix44Affine)
#include "GameSource/World/BrnEntityTypes.h"
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"

// BrnPhysics::Vehicle::VehicleInputInterface -- the bodied ledger functions homed by this group.
// Reconstructed from BURNOUT_X360_ARTIST.XEX. Each enqueue builds its event inline in declaration
// order (matching the DWARF field/param order) then AddEvent()s it into the owning queue.

namespace BrnPhysics
{
namespace Vehicle
{
    static const char KAC_ARTIST_INPUT_FILE[] = "..\\..\\..\\GameSource\\Physics/VehicleManager/SharedIO/BrnVehicleInputInterface.h";

    // ========================================================================
    // @0x822E66A0  VehicleInputInterface::Construct
    //   Point every embedded EventQueue's mpEvents at its own inline storage and clear the
    //   two non-queue members. The console's call order (asm 0x822E66A0..) is the member
    //   order with the four late-added queues appended; order is irrelevant (each Construct
    //   only touches its own sub-object) so the members are walked in DECLARATION order
    //   here, which is what the DWARF gives and what operator= above already assumes.
    //   The two scalars: the triangle-cache manager pointer (a1+128016, 0x822E6754) and the
    //   added-for-collision BitArray (a1+142160, 0x822E6770/74) are both zeroed.
    // ========================================================================
    void VehicleInputInterface::Construct()
    {
        mLineTestResultsQueue.Construct();
        mCreateRaceCarEventQueue.Construct();
        mRemoveRaceCarEventQueue.Construct();
        mResetRaceCarEventQueue.Construct();
        mValidateRaceCarEventQueue.Construct();
        mSetRaceCarCollisionEventQueue.Construct();
        mSetRaceCarCullingGroupEventQueue.Construct();
        mNetworkCarsAddedRemovedForCollisionQueue.Construct();
        mCreateTrafficEventQueue.Construct();
        mCreateArticulatedTrafficEventQueue.Construct();
        mSetTrafficCrashingEventQueue.Construct();
        mRemoveCrashedTrafficEventQueue.Construct();
        mUpdateNetworkTrafficEventQueue.Construct();
        mImpactEventQueue.Construct();

        // 0x822E6740 lis r11,1 / 0x822E6748 ori r11,r11,0xF410 / 0x822E6754 stwx r30(=0),r31,r11:
        // this+128016 == mTriangleCacheInterface.mpTriangleCacheManager -- the inlined
        // TriangleCacheInterface::Construct (DWARF CgsSceneManagerModuleIO.h:572; no out-of-line
        // X360 symbol). Crash parity G27-D1: the comment was here, the store was not, and PC IO
        // buffers are not zero-filled, so the pointer kept whatever the IO stack held.
        mTriangleCacheInterface.mpTriangleCacheManager = 0;
        // asm `*(a1 + 142160) = 0` -- mRaceCarsAddedForCollision (BitArray<8>).
        mRaceCarsAddedForCollision.UnSetAll();
    }

    // @0x822CC1E8  VehicleInputInterface::CreateRaceCar
    //   Enqueues a spawn-race-car request and returns the index of the freshly-appended slot
    //   (queue.miLength - 1). The event's field order is identical to this method's parameter
    //   order (DWARF BrnVehicleInputInterface.h:73).
    s32 VehicleInputInterface::CreateRaceCar(
            VolumeInstanceId lVolumeInstanceId,
            Matrix44Affine   lInitialTransform,
            Vector3          lInitialVelocity,
            Vector3          lAngularVelocity,
            u64              lCarAssetAttribKey,
            ResourceHandle   lModelHandle,
            ResourceHandle   lGraphicsHandle,
            BrnWorld::ERaceCarType leRaceCarType,
            f32              lfDeformAmount,
            BrnPhysics::Deformation::DeformationResetType leBaseDeformationType,
            bool             lbDisablePhysicsStateReset,
            s32              liCarStrengthStat)
    {
        CreateRaceCarEvent lEvent;
        lEvent.mVolumeInstanceID          = lVolumeInstanceId;
        lEvent.mInitialTransform          = lInitialTransform;
        lEvent.mInitialVelocity           = lInitialVelocity;
        lEvent.mAngularVelocity           = lAngularVelocity;
        lEvent.mCarAssetAttribKey         = lCarAssetAttribKey;
        lEvent.mModelHandle               = lModelHandle;
        lEvent.mGraphicsHandle            = lGraphicsHandle;
        lEvent.meRaceCarType              = leRaceCarType;
        lEvent.mfDeformAmount             = lfDeformAmount;
        lEvent.meBaseDeformationType      = leBaseDeformationType;
        lEvent.mbDisablePhysicsStateReset = lbDisablePhysicsStateReset;
        lEvent.miCarStrengthStat          = liCarStrengthStat;

        mCreateRaceCarEventQueue.AddEvent(lEvent);
        return mCreateRaceCarEventQueue.GetLength() - 1;
    }


    // @0x8271C600  VehicleInputInterface::CreatePhysicalTraffic
    //   Fill the spawn event and append it to mCreateTrafficEventQueue. Field order is the
    //   parameter order (DWARF BrnVehicleInputInterface.h:141); the event layout is
    //   BrnVehicleEvents.h:223 (sizeof 144, key @0x70, handle @0x78, type @0x80, cab @0x84,
    //   CgsID @0x88), and the asm stores land on exactly those seats.
    //   PPC: r4/r5/r6(ptr)/r7/r8/r9/r10 + v1/v2 + one 8-byte stack slot (arg_70 = lCgsID);
    //   the floats ride VMX, so they cost no GPR.
    void VehicleInputInterface::CreatePhysicalTraffic(
            VolumeInstanceId lVolumeInstanceId,
            CgsSceneManager::EntityId         lCrasherId,
            Matrix44Affine   lInitialTransform,
            Vector3          lInitialVelocity,
            Vector3          lAngularVelocity,
            u64              lCarAssetAttribKey,
            ResourceHandle   lModelHandle,
            ETrafficType     leTrafficType,
            bool             lbIsCab,
            CgsID            lCgsID)
    {
        // Header-inline on the original: ARTIST asserts on BrnVehicleInputInterface.h:483..486.
        CGS_ASSERT_AT(leTrafficType < E_TRAFFIC_TYPE_COUNT,
                   "leTrafficType < BrnPhysics::Vehicle::E_TRAFFIC_TYPE_COUNT", KAC_BRNVEHICLEINPUTINTERFACE_H, 483);
        CGS_ASSERT_AT(rw::math::vpu::IsValid(lInitialTransform),
                   "rw::math::IsValid( lInitialTransform )", KAC_BRNVEHICLEINPUTINTERFACE_H, 484);
        CGS_ASSERT_AT(rw::math::vpu::IsValid(lInitialVelocity),
                   "rw::math::IsValid( lInitialVelocity )", KAC_BRNVEHICLEINPUTINTERFACE_H, 485);
        CGS_ASSERT_AT(rw::math::vpu::IsValid(lAngularVelocity),
                   "rw::math::IsValid( lAngularVelocity )", KAC_BRNVEHICLEINPUTINTERFACE_H, 486);
        CreatePhysicalTrafficEvent lEvent;
        lEvent.mVolumeInstanceID  = lVolumeInstanceId;
        lEvent.mCrasherID         = lCrasherId;
        lEvent.mInitialTransform  = lInitialTransform;
        lEvent.mInitialVelocity   = lInitialVelocity;
        lEvent.mAngularVelocity   = lAngularVelocity;
        lEvent.mCarAssetAttribKey = lCarAssetAttribKey;
        lEvent.mModelHandle       = lModelHandle;
        lEvent.meTrafficType      = leTrafficType;
        lEvent.mbIsCab            = lbIsCab;
        lEvent.mCgsID             = lCgsID;

        mCreateTrafficEventQueue.AddEvent(lEvent);
    }

    // @0x8271C9C0 (478) VehicleInputInterface::CreateArticulatedTraffic.
    // Validate and enqueue the cab/trailer spawn payload in the original field order.
    void VehicleInputInterface::CreateArticulatedTraffic(
            VolumeInstanceId lVolumeInstanceId_Cab,
            Matrix44Affine lInitialTransform_Cab,
            Vector3 lInitialVelocity_Cab,
            Vector3 lAngularVelocity_Cab,
            u64 lAssetAttribKey_Cab,
            ResourceHandle lModelHandle_Cab,
            CgsID lCgsId_Cab,
            VolumeInstanceId lVolumeInstanceId_Trailer,
            Matrix44Affine lInitialTransform_Trailer,
            Vector3 lInitialVelocity_Trailer,
            Vector3 lAngularVelocity_Trailer,
            u64 lAssetAttribKey_Trailer,
            ResourceHandle lModelHandle_Trailer,
            CgsID lCgsId_Trailer,
            ETrafficType leTrafficType)
    {
        CGS_ASSERT_AT(lVolumeInstanceId_Cab != CgsSceneManager::K_INVALID_VOLUME_INSTANCE_ID,
                   "lVolumeInstanceID_Cab != CgsSceneManager::K_INVALID_VOLUME_INSTANCE_ID", KAC_BRNVEHICLEINPUTINTERFACE_H, 525);
        CGS_ASSERT_AT(rw::math::vpu::IsValid(lInitialTransform_Cab),
                   "RwMathVPU::IsValid( lInitialTransform_Cab )", KAC_BRNVEHICLEINPUTINTERFACE_H, 526);
        CGS_ASSERT_AT(rw::math::vpu::IsValid(lInitialVelocity_Cab),
                   "RwMathVPU::IsValid( lInitialVelocity_Cab )", KAC_BRNVEHICLEINPUTINTERFACE_H, 527);
        CGS_ASSERT_AT(rw::math::vpu::IsValid(lAngularVelocity_Cab),
                   "RwMathVPU::IsValid( lAngularVelocity_Cab )", KAC_BRNVEHICLEINPUTINTERFACE_H, 528);
        CGS_ASSERT_AT(lCgsId_Cab != 0, "lCgsId_Cab != kCGSID_NULL", KAC_BRNVEHICLEINPUTINTERFACE_H, 529);

        CGS_ASSERT_AT(lVolumeInstanceId_Trailer != CgsSceneManager::K_INVALID_VOLUME_INSTANCE_ID,
                   "lVolumeInstanceID_Trailer != CgsSceneManager::K_INVALID_VOLUME_INSTANCE_ID", KAC_BRNVEHICLEINPUTINTERFACE_H, 530);
        CGS_ASSERT_AT(rw::math::vpu::IsValid(lInitialTransform_Trailer),
                   "RwMathVPU::IsValid( lInitialTransform_Trailer )", KAC_BRNVEHICLEINPUTINTERFACE_H, 531);
        CGS_ASSERT_AT(rw::math::vpu::IsValid(lInitialVelocity_Trailer),
                   "RwMathVPU::IsValid( lInitialVelocity_Trailer )", KAC_BRNVEHICLEINPUTINTERFACE_H, 532);
        CGS_ASSERT_AT(rw::math::vpu::IsValid(lAngularVelocity_Trailer),
                   "RwMathVPU::IsValid( lAngularVelocity_Trailer )", KAC_BRNVEHICLEINPUTINTERFACE_H, 533);
        CGS_ASSERT_AT(lCgsId_Trailer != 0, "lCgsId_Trailer != kCGSID_NULL", KAC_BRNVEHICLEINPUTINTERFACE_H, 534);
        CGS_ASSERT_AT(leTrafficType >= E_TRAFFIC_TYPE_POTENTIAL
                       && leTrafficType < E_TRAFFIC_TYPE_COUNT,
                   "leTrafficType >= E_TRAFFIC_TYPE_POTENTIAL && leTrafficType < E_TRAFFIC_TYPE_COUNT", KAC_BRNVEHICLEINPUTINTERFACE_H, 535);

        CreateArticulatedTrafficEvent lEvent;
        lEvent.mVolumeInstanceID_Cab = lVolumeInstanceId_Cab;
        lEvent.mInitialTransform_Cab = lInitialTransform_Cab;
        lEvent.mInitialVelocity_Cab = lInitialVelocity_Cab;
        lEvent.mAngularVelocity_Cab = lAngularVelocity_Cab;
        lEvent.mAssetAttribKey_Cab = lAssetAttribKey_Cab;
        lEvent.mModelHandle_Cab = lModelHandle_Cab;
        lEvent.mCgsId_Cab = lCgsId_Cab;
        lEvent.mVolumeInstanceID_Trailer = lVolumeInstanceId_Trailer;
        lEvent.mInitialTransform_Trailer = lInitialTransform_Trailer;
        lEvent.mInitialVelocity_Trailer = lInitialVelocity_Trailer;
        lEvent.mAngularVelocity_Trailer = lAngularVelocity_Trailer;
        lEvent.mAssetAttribKey_Trailer = lAssetAttribKey_Trailer;
        lEvent.mModelHandle_Trailer = lModelHandle_Trailer;
        lEvent.mCgsId_Trailer = lCgsId_Trailer;
        lEvent.meTrafficType = leTrafficType;

        mCreateArticulatedTrafficEventQueue.AddEvent(lEvent);
    }

    // @0x822CC2A0  VehicleInputInterface::ResetRaceCar
    //   Enqueues a reset-vehicle request (transform/velocity/deformation reset after a wreck).
    //
    // [teleport] PARAMETER MAPPING CORRECTED 2026-08-21 (gateui r9), AND IT WAS AN
    //   OFF-BY-ONE. The old body said "the DWARF signature carries a u8 + THREE bool params but
    //   ResetVehicleEvent has only three bool fields ... the trailing bool is accepted for
    //   signature fidelity but not stored", and filled the three struct bools from params 5/6/7.
    //   Read against the asm that is wrong by one slot: it is the LEADING u8 that is unused, not
    //   the trailing bool. This function had ZERO callers until this wave, which is the only
    //   reason nothing caught it -- the very first caller would have posted an event whose
    //   mbResetTransform came from a vehicle-list INDEX and whose mbResettingAfterWreck came from
    //   the wrong flag.
    //
    //   THE ASM, store for store (0x822CC2B0..0x822CC324; var_90 is the 128-byte event base):
    //       r4  -> var_90      == event +0x00   miRaceCarIndex
    //       r5  -> the four `lvx128 v*, r5, {0,0x10,0x20,0x30}` rows copied to var_80..var_50
    //                          == event +0x10   mInitialTransform         (aggregate by ref)
    //       v1  -> var_40      == event +0x50   mInitialVelocity
    //       v2  -> var_30      == event +0x60   mAngularVelocity
    //       r7  -> var_20      == event +0x70   mbResetTransform
    //       r8  -> var_1F      == event +0x71   mbResetDeformation
    //       r10 -> var_1E      == event +0x72   mbResettingAfterWreck
    //       f1  -> var_1C      == event +0x74   mfRoadRageHowCloseToWrecked
    //       arg_7C(stack)      == event +0x78   meDeformationResetType
    //   r6 is READ BY NOTHING -- it is the unused parameter. And the register run closes exactly
    //   on the declaration below once the PPC float rule is applied: r6 = p5 (the u8), r7 = p6,
    //   r8 = p7, f1 = p8 AND IT SKIPS ITS GPR SLOT r9, r10 = p9, stack = p10. (That skip is this
    //   project's standing PPC float-ABI hazard; it is what makes p9 land in r10 and hides the
    //   off-by-one from a naive left-to-right read.)
    //   The one caller confirms it: RaceCarEntityModule::ResetActiveRaceCar @0x822F4B18 passes
    //   `clrlwi r6, r21, 24` where r21 is VehicleList::GetVehicleIndex's return -- a MODEL INDEX,
    //   which is meaningless as "reset the transform" and is exactly the discarded slot.
    //
    // The parameter NAMES below are re-ordered to match; the declaration in the header moves
    //   with them, and no other caller exists to update.
    void VehicleInputInterface::ResetRaceCar(
            u32              luRaceCarIndex,
            Matrix44Affine   lInitialTransform,
            Vector3          lInitialVelocity,
            Vector3          lAngularVelocity,
            u8               lu8VehicleListIndexUnused,
            bool             lbResetTransform,
            bool             lbResetDeformation,
            f32              lfRoadRageHowCloseToWrecked,
            bool             lbResettingAfterWreck,
            BrnPhysics::Deformation::DeformationResetType leDeformationResetType)
    {
        ResetVehicleEvent lEvent;
        lEvent.miRaceCarIndex              = luRaceCarIndex;
        lEvent.mInitialTransform           = lInitialTransform;
        lEvent.mInitialVelocity            = lInitialVelocity;
        lEvent.mAngularVelocity            = lAngularVelocity;
        lEvent.mbResetTransform            = lbResetTransform;
        lEvent.mbResetDeformation          = lbResetDeformation;
        lEvent.mbResettingAfterWreck       = lbResettingAfterWreck;
        lEvent.mfRoadRageHowCloseToWrecked = lfRoadRageHowCloseToWrecked;
        lEvent.meDeformationResetType      = leDeformationResetType;
        (void)lu8VehicleListIndexUnused;   // r6 -- read by nothing; see the banner

        mResetRaceCarEventQueue.AddEvent(lEvent);
    }

    // @0x822B4770  VehicleInputInterface::SetRaceCarAddedForCollision
    //   Marks the given active-race-car slot as added-for-collision by setting its bit in the
    //   mRaceCarsAddedForCollision BitArray<8>. The inlined bounds guard is reduced to the static
    //   expression per the committed convention. DWARF return type is void.
    void VehicleInputInterface::SetRaceCarAddedForCollision(EActiveRaceCarIndex leRaceCarIndex)
    {
        mRaceCarsAddedForCollision.SetBit(static_cast<u32>(leRaceCarIndex));
    }

    // @0x8271D138  VehicleInputInterface::SetTrafficCrashing
    //   Enqueues a 'traffic vehicle is now crashing' event. Asserts the entity is a traffic vehicle
    //   (owner byte == 2), then appends a SetTrafficCrashingEvent with mbCrashing = true.
    void VehicleInputInterface::SetTrafficCrashing(CgsSceneManager::EntityId lEntityId)
    {
        const CgsSceneManager::EntityId lSceneEntityId(static_cast<u32>(lEntityId));
        CGS_ASSERT_AT(lSceneEntityId.GetOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE,
                      "lEntityId.GetOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE",
                      KAC_ARTIST_INPUT_FILE, 565);

        SetTrafficCrashingEvent lEvent;
        lEvent.mEntityId  = lEntityId;
        lEvent.mbCrashing = true;
        mSetTrafficCrashingEventQueue.AddEvent(lEvent);
    }

    // @0x8271D1B8  VehicleInputInterface::SetTrafficNotCrashing
    //   As SetTrafficCrashing but with mbCrashing = false, routed through the SAME queue.
    void VehicleInputInterface::SetTrafficNotCrashing(CgsSceneManager::EntityId lEntityId)
    {
        const CgsSceneManager::EntityId lSceneEntityId(static_cast<u32>(lEntityId));
        CGS_ASSERT_AT(lSceneEntityId.GetOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE,
                      "lEntityId.GetOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE",
                      KAC_ARTIST_INPUT_FILE, 579);

        SetTrafficCrashingEvent lEvent;
        lEvent.mEntityId  = lEntityId;
        lEvent.mbCrashing = false;
        mSetTrafficCrashingEventQueue.AddEvent(lEvent);
    }

    // @0x823C87C0  VehicleInputInterface::Append
    //
    // RECONSTRUCTED 2026-08-09 (feed wave). This was DECLARATION-ONLY -- no body existed
    // anywhere -- while two committed callers already named it
    // (UpdateInputBuffer::AppendVehicleInputInterface @0x823C8AD0 and
    // WorldModule::BridgeInputToPhysicsModule @0x827AB830).
    //
    // The 79-instruction X360 body is a flat fan-out: FOURTEEN per-queue Append merges and
    // nothing else. Unlike operator= it does NOT Clear first, and it does NOT touch the two
    // non-queue members (mTriangleCacheInterface, mRaceCarsAddedForCollision) -- the console
    // emits no store for either. Each `bl` names its element type, which pins the member
    // unambiguously; the member order below is the console's CALL order (which is not the
    // declaration order), with each console byte offset quoted for cross-reference.
    void VehicleInputInterface::Append(const VehicleInputInterface& lrOther)
    {
        mLineTestResultsQueue.Append(lrOther.mLineTestResultsQueue);                            // +0
        mCreateRaceCarEventQueue.Append(lrOther.mCreateRaceCarEventQueue);                      // +0x1F420
        mRemoveRaceCarEventQueue.Append(lrOther.mRemoveRaceCarEventQueue);                      // +0x1F930
        mResetRaceCarEventQueue.Append(lrOther.mResetRaceCarEventQueue);                        // +0x1F980
        mCreateTrafficEventQueue.Append(lrOther.mCreateTrafficEventQueue);                      // +0x20770
        mSetTrafficCrashingEventQueue.Append(lrOther.mSetTrafficCrashingEventQueue);            // +0x22040
        mRemoveCrashedTrafficEventQueue.Append(lrOther.mRemoveCrashedTrafficEventQueue);        // +0x22118
        mUpdateNetworkTrafficEventQueue.Append(lrOther.mUpdateNetworkTrafficEventQueue);        // +0x221F0
        mImpactEventQueue.Append(lrOther.mImpactEventQueue);                                    // +0x22840
        mValidateRaceCarEventQueue.Append(lrOther.mValidateRaceCarEventQueue);                  // +0x20190
        mSetRaceCarCollisionEventQueue.Append(lrOther.mSetRaceCarCollisionEventQueue);          // +0x202A0
        mSetRaceCarCullingGroupEventQueue.Append(lrOther.mSetRaceCarCullingGroupEventQueue);    // +0x202FC
        mCreateArticulatedTrafficEventQueue.Append(lrOther.mCreateArticulatedTrafficEventQueue);// +0x21590
        mNetworkCarsAddedRemovedForCollisionQueue.Append(
            lrOther.mNetworkCarsAddedRemovedForCollisionQueue);                                 // +0x20358
    }

    // ========================================================================
    // @0x8279B978  VehicleInputInterface::AppendTriangleCacheInterface   (25 insns)
    //
    // RECONSTRUCTED 2026-08-11 (triangle-cache wiring wave). It was MISSING ENTIRELY, and
    // that is exactly why the traction-line leg crashed the moment a race car existed: the
    // physics side read GetTriangleCacheInterface()->GetCache(...) on an interface whose
    // mpTriangleCacheManager had never been written by anything.
    //
    // Byte truth (X360 asm):
    //   0x8279B994  cmplwi cr6, r31, 0        -- lpTriangleCacheInterface != NULL
    //   0x8279B9A4  li r5, 0x273 == 627       -- ".. GameSource\Physics/VehicleManager/
    //                                            SharedIO/BrnVehicleInputInterface.h", 627
    //   0x8279B9BC  lwz r11, 0(r31)
    //   0x8279B9C4  bne -> skip               -- lpInterfaceToAppend->mpTriangleCacheManager != NULL
    //   0x8279B9D0  li r5, 0x4FD == 1277      -- ".. SceneManager/CgsSceneManagerModuleIO.h", 1277
    //   0x8279B9E8  ori r10, r10, 0xF410      -- this + 128016 == mTriangleCacheInterface
    //   0x8279B9F4  stwx r11, r30, r10        -- the single pointer store
    // The SECOND tripwire's text/line is the INLINED TriangleCacheInterface::Append (the same
    // pair the world buffer's twin @0x8279BAF8 bakes), so the outer null check is this
    // function's own and the inner one belongs to Append -- expressed that way below.
    // ========================================================================
    void VehicleInputInterface::AppendTriangleCacheInterface(
        const InTriangleCacheInterface* lpTriangleCacheInterface)
    {
        CGS_ASSERT_AT(lpTriangleCacheInterface != 0, "lpTriangleCacheInterface != NULL",
                      KAC_ARTIST_INPUT_FILE, 627);   // inline in the header on the original: li r5,0x273
        mTriangleCacheInterface.Append(lpTriangleCacheInterface);
    }

    // @0x82592FD0  VehicleInputInterface::operator=
    //   Hand-written copy-assignment (called from BrnNetworkModule::ProcessBeforeSimulation). For
    //   each embedded EventQueue member it Clear()s this side then Append()s the source's live
    //   events ('replace with a copy of the source's queue'). The two non-queue members (the
    //   TriangleCacheInterface manager pointer and the race-cars-added-for-collision BitArray) are
    //   copied directly. The X360 walks the members in layout order (TriangleCache between the
    //   line-test and CreateRaceCar queues, the BitArray last). Returns *this.
    VehicleInputInterface& VehicleInputInterface::operator=(const VehicleInputInterface& lrOther)
    {
        mLineTestResultsQueue.Clear();
        mLineTestResultsQueue.Append(lrOther.mLineTestResultsQueue);

        mTriangleCacheInterface = lrOther.mTriangleCacheInterface;   // single-pointer copy

        mCreateRaceCarEventQueue.Clear();
        mCreateRaceCarEventQueue.Append(lrOther.mCreateRaceCarEventQueue);

        mRemoveRaceCarEventQueue.Clear();
        mRemoveRaceCarEventQueue.Append(lrOther.mRemoveRaceCarEventQueue);

        mResetRaceCarEventQueue.Clear();
        mResetRaceCarEventQueue.Append(lrOther.mResetRaceCarEventQueue);

        mValidateRaceCarEventQueue.Clear();
        mValidateRaceCarEventQueue.Append(lrOther.mValidateRaceCarEventQueue);

        mSetRaceCarCollisionEventQueue.Clear();
        mSetRaceCarCollisionEventQueue.Append(lrOther.mSetRaceCarCollisionEventQueue);

        mSetRaceCarCullingGroupEventQueue.Clear();
        mSetRaceCarCullingGroupEventQueue.Append(lrOther.mSetRaceCarCullingGroupEventQueue);

        mNetworkCarsAddedRemovedForCollisionQueue.Clear();
        mNetworkCarsAddedRemovedForCollisionQueue.Append(lrOther.mNetworkCarsAddedRemovedForCollisionQueue);

        mCreateTrafficEventQueue.Clear();
        mCreateTrafficEventQueue.Append(lrOther.mCreateTrafficEventQueue);

        mCreateArticulatedTrafficEventQueue.Clear();
        mCreateArticulatedTrafficEventQueue.Append(lrOther.mCreateArticulatedTrafficEventQueue);

        mSetTrafficCrashingEventQueue.Clear();
        mSetTrafficCrashingEventQueue.Append(lrOther.mSetTrafficCrashingEventQueue);

        mRemoveCrashedTrafficEventQueue.Clear();
        mRemoveCrashedTrafficEventQueue.Append(lrOther.mRemoveCrashedTrafficEventQueue);

        mUpdateNetworkTrafficEventQueue.Clear();
        mUpdateNetworkTrafficEventQueue.Append(lrOther.mUpdateNetworkTrafficEventQueue);

        mImpactEventQueue.Clear();
        mImpactEventQueue.Append(lrOther.mImpactEventQueue);

        mRaceCarsAddedForCollision = lrOther.mRaceCarsAddedForCollision;   // BitArray<8> copy

        return *this;
    }
}
}
