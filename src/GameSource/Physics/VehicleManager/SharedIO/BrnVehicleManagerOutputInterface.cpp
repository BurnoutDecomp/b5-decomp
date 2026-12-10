#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleOutputInterface.h" // VehicleManagerOutputInterface + TrafficCrashedEvent (via BrnVehicleEvents.h)
#include "GameShared/GameClasses/Core/CgsAssert.h"                                // CgsDev::Assert Begin/Fire/End + KI_MESSAGEBUFFERSIZE
#include "GameShared/GameClasses/Development/CgsStrStream.h"                       // CgsDev::StrStream (dynamic assert message)
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"   // CgsSceneManager::EntityId
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\physics\\vehiclemanager\\SharedIO/BrnVehicleOutputInterface.h"
namespace BrnPhysics
{
namespace Vehicle
{
    // @0x825C0658  VehicleManagerOutputInterface::AddCrashedTrafficEvent
    //   Queue a "physical-traffic vehicle crashed" event and return its slot index. The
    //   VolumeInstanceId's embedded entity word (high 32 bits) is the crashing vehicle's own entity
    //   id; lCrasherEntityID is the "other" party. If they are equal the vehicle crashed into
    //   itself -- a diagnostic-only dev-assert (non-gating: the event is queued either way). The
    //   event is always appended to the FIRST member, mCrashedTrafficEventQueue (offset 0), and the
    //   freshly-added slot index (miLength - 1) is returned.
    //
    //   The X360 builds the diagnostic with a CgsDev::StrStream and passes it to FireAssert --
    //   reproduced here per the committed streamed-assert precedent (CgsID.cpp), which keeps the
    //   file/line args for dynamically-built messages rather than collapsing to CGS_ASSERT.
    s32 VehicleManagerOutputInterface::AddCrashedTrafficEvent(VolumeInstanceId lVolumeInstanceID,
                                                              CgsSceneManager::EntityId         lCrasherEntityID)
    {
        // srdi/cmplw: compare hi32(volumeInstanceId) against crasherEntityID.
        const u32 luTrafficEntityWord = static_cast<u32>(lVolumeInstanceID.muId >> 32);
        if (luTrafficEntityWord == static_cast<u32>(lCrasherEntityID))
        {
            char lacMessageBuffer[CgsDev::Assert::KI_MESSAGEBUFFERSIZE];
            CgsDev::StrStream lStream(lacMessageBuffer, CgsDev::Assert::KI_MESSAGEBUFFERSIZE);
            lStream << "Traffic entity " << static_cast<s32>(lVolumeInstanceID.muId)
                    << " crashed into itself. Other=" << static_cast<s32>(static_cast<u32>(lCrasherEntityID));
            CgsDev::Assert::BeginAssert();
            CgsDev::Assert::FireAssert(lacMessageBuffer,
                                       CGS_ASSERT_LOCATION(CGS_ARTIST_FILE,
                                       445));
            CgsDev::Assert::EndAssert();
        }

        // Always append the event.
        TrafficCrashedEvent lEvent;
        lEvent.mTrafficVolumeInstanceID = lVolumeInstanceID;
        lEvent.mCrasherEntityID         = lCrasherEntityID;
        mCrashedTrafficEventQueue.AddEvent(lEvent);

        // return miLength - 1 (index of the just-added event).
        return mCrashedTrafficEventQueue.GetLength() - 1;
    }

    // @0x825C0758 (25 insns) VehicleManagerOutputInterface::AddTrafficRemovedEvent
    // This function was ABSENT from
    //   .ida-exports/BURNOUT_X360_ARTIST.XEX (no per-function JSON); the body below is a direct
    //   transcription of a headless-idat dump taken for this wave, not an inference. DWARF
    //   BrnVehicleOutputInterface.h:217.
    //
    //   Three asserts in order, then one append. The queue seat is the console's +0x7A0 == 1952
    //   (`addi r3, r29, 0x7A0` @0x825C08B4), reached BY NAME here; the length/max reads at +0x7A8
    //   and +0x7A4 are the same member's miLength/miMaxLength.
    // The FIRST assert is the console's own capacity tripwire and it is NOT gating -- the
    //   append happens either way, exactly as shipped (25 slots, one frame).
    s32 VehicleManagerOutputInterface::AddTrafficRemovedEvent(CgsSceneManager::EntityId     lRemovedVehicleEntityId,
                                                              ETrafficType leTrafficType)
    {
        if (mRemovedTrafficEventQueue.GetLength() >= mRemovedTrafficEventQueue.GetMaxLength())
        {
            char lacMessageBuffer[CgsDev::Assert::KI_MESSAGEBUFFERSIZE];
            CgsDev::StrStream lStream(lacMessageBuffer, CgsDev::Assert::KI_MESSAGEBUFFERSIZE);
            lStream << "Trying to recycle more than " << mRemovedTrafficEventQueue.GetMaxLength()
                    << " traffic vehicles in a single frame";
            CgsDev::Assert::BeginAssert();
            CgsDev::Assert::FireAssert(lacMessageBuffer,
                                       CGS_ASSERT_LOCATION(CGS_ARTIST_FILE,
                                       481));
            CgsDev::Assert::EndAssert();
        }

        // `srwi r11, r22, 24 ; cmplwi r11, 2` -- the owner byte of the 32-bit entity word.
        if ((static_cast<u32>(lRemovedVehicleEntityId) >> 24) != KU_ENTITYTYPE_TRAFFIC_VEHICLE)
        {
            char lacMessageBuffer[CgsDev::Assert::KI_MESSAGEBUFFERSIZE];
            CgsDev::StrStream lStream(lacMessageBuffer, CgsDev::Assert::KI_MESSAGEBUFFERSIZE);
            lStream << "Trying to remove non-traffic vehicle in AddTrafficRemovedEvent()";
            CgsDev::Assert::BeginAssert();
            CgsDev::Assert::FireAssert(lacMessageBuffer,
                                       CGS_ASSERT_LOCATION(CGS_ARTIST_FILE,
                                       482));
            CgsDev::Assert::EndAssert();
        }

        CGS_ASSERT_AT(leTrafficType < E_TRAFFIC_TYPE_COUNT, "leTrafficType < E_TRAFFIC_TYPE_COUNT", CGS_ARTIST_FILE, 484); // :484

        TrafficRemovedEvent lEvent;
        lEvent.mRemovedVehicleEntityId = lRemovedVehicleEntityId;
        lEvent.meTrafficType           = leTrafficType;
        mRemovedTrafficEventQueue.AddEvent(lEvent);

        return mRemovedTrafficEventQueue.GetLength() - 1;
    }

// ==============================================================================================
// AddRemappedEntityIdEvent -- the type-2 (traffic-owned id) sub-event SetRaceCarCrashing's
// remap path fires: push the remapped entity index onto mTrafficTypeRequestQueue @+0x750
// (the asm: EventQueue<u16,32>::AddEvent(sink+1872, &packed)). IN BOUNDS AND ON THIS CLASS
// (the header's 2026-08-03 audit). Bodied 2026-08-24 (physics mount wave B3b).
// ==============================================================================================
void VehicleManagerOutputInterface::AddRemappedEntityIdEvent(u32 luRemappedActiveRaceCarIndex)
{
    const u16 lu16Packed = static_cast<u16>(luRemappedActiveRaceCarIndex);
    mTrafficTypeRequestQueue.AddEvent(lu16Packed);
}

// ==============================================================================================
// AddRaceCarCrashEvent @0x825E6F60 -- DWARF BrnVehicleOutputInterface.h:115 (`int32_t AddRaceCarCrashEvent(VolumeInstanceId,
// EntityId, Vector3, Vector3, float32_t, bool, bool, bool, bool, ETakedownType)`), locals lEvent / leActiveRaceCarIndex
// (h:511 / :512) and lStrStream (:517). It range-checks the victim's entity index with two streamed asserts
// (h:516 / :517, "Invalid race car index in AddRaceCarCrashEvent, volume inst. ID = " << HEXONCE id << ", race car
// index = " << index), builds one RaceCarCrashEvent, appends it to mRaceCarCrashEventQueue at +0x3A0 and returns
// the slot (miLength - 1, `lwz 0x3A8 ; addi -1`). The 64-bit VolumeInstanceId arrives in r4, the float takes r6's slot,
// the four bools r7..r10 and the takedown type the stack (0x1EC).
// ==============================================================================================
s32 VehicleManagerOutputInterface::AddRaceCarCrashEvent(VolumeInstanceId lRaceCarID,
                                                        CgsSceneManager::EntityId lCrasherID,
                                                        Vector3 lCollisionNormal,
                                                        Vector3 lContactPoint,
                                                        f32 lfSpeedMPH,
                                                        bool lbIsPrimaryCrash,
                                                        bool lbRemoveHandlingVolumeFromScene,
                                                        bool lbCarIsAI,
                                                        bool lbCarIsNetwork,
                                                        BrnGameState::ETakedownType leInstantTakedownType)
{
    RaceCarCrashEvent lEvent;                                                                  // :511
    EActiveRaceCarIndex leActiveRaceCarIndex =
        static_cast<EActiveRaceCarIndex>(lRaceCarID.GetEntityIDEntityIndex());                // :512
    CGS_ASSERT_STREAM_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
                         "Invalid race car index in AddRaceCarCrashEvent, volume inst. ID = " << CgsDev::E_PRINTMODE_HEXONCE << lRaceCarID.muId << ", race car index = " << leActiveRaceCarIndex,
                         CGS_ARTIST_FILE, 516);                                                // :516
    CGS_ASSERT_STREAM_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                         "Invalid race car index in AddRaceCarCrashEvent, volume inst. ID = " << CgsDev::E_PRINTMODE_HEXONCE << lRaceCarID.muId << ", race car index = " << leActiveRaceCarIndex,
                         CGS_ARTIST_FILE, 517);                                                // :517

    lEvent.mRaceCarVolumeInstanceID      = lRaceCarID;
    lEvent.mCrasherEntityID              = lCrasherID;
    lEvent.mCollisionNormal              = lCollisionNormal;
    lEvent.mContactPoint                 = lContactPoint;
    lEvent.mfSpeedMPH                    = lfSpeedMPH;
    lEvent.mbIsPrimaryCrash              = lbIsPrimaryCrash;
    lEvent.mbRemoveHandlingVolumeFromScene = lbRemoveHandlingVolumeFromScene;
    lEvent.mbCarIsNetwork                = lbCarIsNetwork;
    lEvent.mbCarIsAI                     = lbCarIsAI;
    lEvent.meInstantTakedownType         = leInstantTakedownType;

    mRaceCarCrashEventQueue.AddEvent(lEvent);

    // return miLength - 1 (the just-added slot), as AddCrashedTrafficEvent does.
    return mRaceCarCrashEventQueue.GetLength() - 1;
}}
}

#undef CGS_ARTIST_FILE
